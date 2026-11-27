"""Afericao do modelo preditivo (Etapa G): compara o que o firmware previu com o
que foi medido depois.
  1) Temperatura prevista para +H min (rampa linear x modelo de 1a ordem) x medida em t+H
  2) RUL prevista x tempo real ate a temperatura cruzar o limite
  3) Tempo para normalizar previsto x real (compressor resfriando acima do limite)

Uso:  python analise.py telemetria.csv [h1|h2] [--aquecendo] [--png saida.png]
  h1/h2        horizonte a analisar (padrao h1)
  --aquecendo  so avalia instantes com vel_c_min > 0.05 (compressor desligado)
  --png        salva o grafico em arquivo em vez de abrir a janela"""
import sys
import pandas as pd
import matplotlib
if "--png" in sys.argv:
    matplotlib.use("Agg")
import matplotlib.pyplot as plt

arq = sys.argv[1]
h = "h2" if "h2" in sys.argv else "h1"
so_aquec = "--aquecendo" in sys.argv
png = sys.argv[sys.argv.index("--png") + 1] if "--png" in sys.argv else None

df = pd.read_csv(arq)
usar_epoch = (df["epoch"] > 0).all()
df["t"] = (df["epoch"] if usar_epoch else df["up_s"]).astype(float)   # segundos
df = df.sort_values("t").drop_duplicates("t").reset_index(drop=True)
H = float(df[f"{h}_min"].iloc[0]) * 60.0
sensores = [s for s in (1, 2) if f"tf{s}" in df.columns]

# 1) previsao de temperatura: compara com o MESMO sensor que gerou a previsao
partes = []
for s in sensores:
    pred = df[df["sensor_ref"] == s][["t", "temp_f", f"t_lin_{h}", f"t_mod_{h}", "vel_c_min"]].copy()
    if pred.empty:
        continue
    pred["t_alvo"] = pred["t"] + H
    real = df[["t", f"tf{s}"]].dropna().rename(columns={"t": "t_real", f"tf{s}": "T_real"})
    partes.append(pd.merge_asof(pred.sort_values("t_alvo"), real, left_on="t_alvo", right_on="t_real",
                                direction="nearest", tolerance=20).dropna(subset=["T_real"]))
m = pd.concat(partes).sort_values("t_alvo") if partes else pd.DataFrame()
if so_aquec and len(m):
    m = m[m["vel_c_min"] > 0.05]

print(f"Previsao de temperatura para +{H/60:.0f} min")
for nome, col in [("Rampa linear", f"t_lin_{h}"), ("Modelo 1a ordem", f"t_mod_{h}")]:
    e = (m[col] - m["T_real"]).dropna() if len(m) else []
    if len(e):
        print(f"  {nome:16s} n={len(e):4d}  MAE={e.abs().mean():.3f} C  "
              f"RMSE={(e**2).mean()**.5:.3f} C  vies={e.mean():+.3f} C")
    else:
        print(f"  {nome:16s} sem dados")

# 2) RUL prevista x real
lim = float(df["t_limite"].iloc[0]) if "t_limite" in df.columns else None
if lim is not None and sensores:
    tmax = df[[f"tf{s}" for s in sensores]].max(axis=1)
    acima = (tmax >= lim).to_numpy()
    t = df["t"].to_numpy()
    cruz = [t[i] for i in range(len(t)) if acima[i] and (i == 0 or not acima[i - 1])]   # instantes de cruzamento
    linhas = []
    for i, r in df[df["rul_min"].notna() & (df["rul_min"] > 0)].iterrows():
        prox = [c for c in cruz if c > r["t"]]
        if prox and (prox[0] - r["t"]) <= 3 * 3600:
            linhas.append((r["rul_min"], (prox[0] - r["t"]) / 60.0, r["evento"]))
    rr = pd.DataFrame(linhas, columns=["prev", "real", "evento"])
    print(f"\nRUL prevista x tempo real ate {lim:.1f} C")
    for nome, sub in [("aquecendo, sem porta", rr[~rr["evento"].isin([1, 2])]),
                      ("so em alerta vermelho", rr[rr["evento"] == 3])]:
        if len(sub):
            e = sub["prev"] - sub["real"]
            print(f"  {nome:22s} n={len(sub):4d}  MAE={e.abs().mean():.1f} min  vies={e.mean():+.1f} min")
        else:
            print(f"  {nome:22s} sem dados (a temperatura precisa chegar ao limite no ensaio)")

# 3) tempo para normalizar previsto x real
if "t_norm_min" in df.columns and sensores:
    alvo = float(df["alvo_norm"].dropna().iloc[0]) if df["alvo_norm"].notna().any() else None
    if alvo is not None:
        tmax = df[[f"tf{s}" for s in sensores]].max(axis=1).to_numpy()
        t = df["t"].to_numpy()
        abaixo = tmax < alvo
        linhas = []
        for i, r in df[df["t_norm_min"].notna() & (df["t_norm_min"] >= 0)].iterrows():
            depois = [k for k in range(i + 1, len(t)) if abaixo[k]]
            if depois and t[depois[0]] - r["t"] <= 4 * 3600:
                linhas.append((r["t_norm_min"], (t[depois[0]] - r["t"]) / 60.0))
        nn = pd.DataFrame(linhas, columns=["prev", "real"])
        print(f"\nTempo para normalizar (voltar abaixo de {alvo:.1f} C) previsto x real")
        if len(nn):
            e = nn["prev"] - nn["real"]
            print(f"  n={len(nn):4d}  MAE={e.abs().mean():.1f} min  vies={e.mean():+.1f} min  "
                  f"(vies negativo = previu que normalizaria antes do que normalizou)")
        else:
            print("  sem dados (precisa de um trecho com o compressor resfriando acima do limite)")

if len(m):
    fig, ax = plt.subplots(figsize=(10, 5))
    x = (m["t_alvo"] - df["t"].iloc[0]) / 60
    ax.plot(x, m["T_real"], "k", label="Temperatura medida")
    ax.plot(x, m[f"t_lin_{h}"], "--", label=f"Prevista: rampa linear (+{H/60:.0f} min)")
    ax.plot(x, m[f"t_mod_{h}"], ":", label=f"Prevista: modelo 1ª ordem (+{H/60:.0f} min)")
    if lim is not None:
        ax.axhline(lim, color="r", lw=.8, label="Limite")
    ax.set_xlabel("Tempo (min)"); ax.set_ylabel("Temperatura (°C)")
    ax.grid(True); ax.legend(); plt.tight_layout()
    if png:
        plt.savefig(png, dpi=150); print("\nGrafico salvo em", png)
    else:
        plt.show()
