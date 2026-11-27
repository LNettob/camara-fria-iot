"""Validacao da matriz de decisao (Etapa G): taxa de acerto na classificacao de
alertas amarelos e vermelhos, reducao de alarmes falsos e antecedencia do alerta.

Uso:  python matriz_decisao.py telemetria.csv ensaios.csv

ensaios.csv e a sua anotacao de bancada, uma linha por ensaio (hora local):
    inicio,fim,esperado
    2026-10-06 14:05,2026-10-06 14:20,porta
    2026-10-06 15:00,2026-10-06 16:10,falha
    2026-10-06 16:30,2026-10-06 17:30,normal
esperado: porta  = abriu a porta com luz (deve dar amarelo, nunca vermelho)
          falha  = desligou o compressor no escuro (deve dar vermelho com RUL)
          normal = nao mexeu (nao deve dar alerta)
O relogio do ESP32 precisa estar sincronizado (coluna epoch > 0)."""
import sys
import pandas as pd

FUSO = "America/Sao_Paulo"
tel = pd.read_csv(sys.argv[1])
ens = pd.read_csv(sys.argv[2], skipinitialspace=True)
tel = tel[tel["epoch"] > 0].sort_values("epoch")
tel["hora"] = pd.to_datetime(tel["epoch"], unit="s", utc=True).dt.tz_convert(FUSO)
sens = [c for c in ("tf1", "tf2") if c in tel.columns]
tel["tmax"] = tel[sens].max(axis=1)
lim = float(tel["t_limite"].iloc[0])

linhas = []
for _, e in ens.iterrows():
    ini = pd.Timestamp(e["inicio"]).tz_localize(FUSO)
    fim = pd.Timestamp(e["fim"]).tz_localize(FUSO)
    j = tel[(tel["hora"] >= ini) & (tel["hora"] <= fim)]
    evs = set(j["evento"].astype(int))
    if 3 in evs:            obtido = "falha"       # vermelho preditivo
    elif 4 in evs:          obtido = "limite"      # so o alarme reativo (T >= limite)
    elif evs & {1, 2}:      obtido = "porta"       # amarelo
    elif 5 in evs:          obtido = "sensor"
    else:                   obtido = "normal"
    antec = rul = None
    verm = j[j["evento"] == 3]
    if len(verm):
        t_al = verm["epoch"].iloc[0]
        rul = verm["rul_min"].iloc[0]
        cruz = j[(j["epoch"] >= t_al) & (j["tmax"] >= lim)]
        if len(cruz):
            antec = (cruz["epoch"].iloc[0] - t_al) / 60.0
    linhas.append(dict(inicio=e["inicio"], esperado=e["esperado"].strip(), obtido=obtido, n=len(j),
                       aqueceu=bool(evs - {0, 5}), rul_no_alerta=rul, antecedencia_min=antec))
r = pd.DataFrame(linhas)
r["acerto"] = r["esperado"] == r["obtido"]

pd.set_option("display.width", 160)
print(r.to_string(index=False, na_rep="-"))
print("\nMatriz de confusao (linhas = esperado, colunas = obtido):")
print(pd.crosstab(r["esperado"], r["obtido"]).to_string())
print(f"\nTaxa de acerto: {r['acerto'].sum()}/{len(r)} = {100 * r['acerto'].mean():.1f} %")

# Alarmes falsos: ensaios SEM falha em que o sistema acusou vermelho/critico.
# Referencia (sem fusao sensorial): todo aquecimento detectado viraria alarme, porque
# sem o LDR nao ha como saber que foi a porta.
sem_falha = r[r["esperado"] != "falha"]
fa_ref = int(sem_falha["aqueceu"].sum())
fa_fusao = int(sem_falha["obtido"].isin(["falha", "limite"]).sum())
print(f"\nEnsaios sem falha: {len(sem_falha)}")
print(f"  alarmes falsos sem fusao (referencia): {fa_ref}")
print(f"  alarmes falsos com fusao SHT40 + LDR:  {fa_fusao}")
if fa_ref:
    print(f"  reducao de alarmes falsos: {100 * (1 - fa_fusao / fa_ref):.1f} %  (meta do TCC: >= 80 %)")

f = r[(r["esperado"] == "falha")]
det = f[f["obtido"] == "falha"]
print(f"\nFalhas de compressor: {len(det)}/{len(f)} detectadas com alerta preditivo")
a = det["antecedencia_min"].dropna()
if len(a):
    print(f"  antecedencia do alerta ate cruzar {lim:.1f} C: media {a.mean():.1f} min "
          f"(min {a.min():.1f}, max {a.max():.1f})  (meta do TCC: 15 a 30 min)")
    erro = (det["rul_no_alerta"] - det["antecedencia_min"]).dropna()
    print(f"  erro da RUL no instante do alerta: media {erro.mean():+.1f} min, MAE {erro.abs().mean():.1f} min")
else:
    print("  antecedencia: a temperatura nao chegou ao limite dentro das janelas anotadas")
