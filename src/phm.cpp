#include "phm.h"
#include <math.h>

// Modelo termico de 1a ordem (eq. 1) com o compressor desligado:
//     tau * dT/dt + T = Tamb   =>   T(h) = Tamb + (T0 - Tamb) * exp(-h / tau)
// tau e Tamb ficam em config.h (MODELO_TAU_MIN, MODELO_T_AMB_C).
// Para trocar o modelo, altere apenas estas duas funcoes.
static float modeloTermico(float tAtual, float h_min) {
  return MODELO_T_AMB_C + (tAtual - MODELO_T_AMB_C) * expf(-h_min / MODELO_TAU_MIN);
}

// Tempo (min) para o modelo atingir T_LIMITE a partir de tAtual
static float rulDoModelo(float tAtual) {
  if (tAtual >= T_LIMITE_C) return 0.0f;
  if (MODELO_T_AMB_C <= T_LIMITE_C) return -1.0f;   // nunca alcanca o limite
  float num = MODELO_T_AMB_C - T_LIMITE_C;
  float den = MODELO_T_AMB_C - tAtual;
  return -MODELO_TAU_MIN * logf(num / den);
}

// Estimador: EMA + inclinacao por minimos quadrados.
// Com N = 2 a regressao recai exatamente na eq. 2,
// (Tk - Tk-1)/(tk - tk-1); com janela maior e bem menos sensivel a ruido.
void Estimador::add(float x, uint32_t ms) {
  // Buraco maior que a janela (sensor ficou fora): recomeca do zero
  if (_init && (uint32_t)(ms - _ult) > SLOPE_JANELA_MIN * 60000UL) reset();
  if (!_init) { _ema = x; _init = true; }
  else        { _ema = EMA_ALPHA * x + (1.0f - EMA_ALPHA) * _ema; }
  _ult = ms;
  _ms[_idx] = ms;
  _y[_idx]  = _ema;
  _idx = (_idx + 1) % SLOPE_N;
  if (_n < SLOPE_N) _n++;
}

float Estimador::inclinacao() const {
  if (_n < SLOPE_N) return NAN;
  // Tempo relativo a amostra mais recente (imune ao estouro do millis())
  double x[SLOPE_N], sx = 0, sy = 0;
  for (uint8_t i = 0; i < SLOPE_N; i++) {
    x[i] = -(double)(uint32_t)(_ult - _ms[i]) / 60000.0;
    sx += x[i];
    sy += _y[i];
  }
  double mx = sx / SLOPE_N, my = sy / SLOPE_N, num = 0, den = 0;
  for (uint8_t i = 0; i < SLOPE_N; i++) {
    double dx = x[i] - mx;
    num += dx * (_y[i] - my);
    den += dx * dx;
  }
  return den > 0 ? (float)(num / den) : 0.0f;
}

// Salvar / restaurar (continuidade apos reinicio)
void Estimador::exportar(EstimadorDados &d, uint32_t msRef) const {
  d.init = _init; d.n = _n; d.idx = _idx; d.ema = _ema;
  d.idadeUlt = msRef - _ult;
  for (uint8_t i = 0; i < SLOPE_N; i++) { d.idade[i] = msRef - _ms[i]; d.y[i] = _y[i]; }
}

void Estimador::importar(const EstimadorDados &d, uint32_t msRef) {
  _init = d.init; _n = d.n > SLOPE_N ? SLOPE_N : d.n; _idx = d.idx % SLOPE_N; _ema = d.ema;
  _ult = msRef - d.idadeUlt;
  for (uint8_t i = 0; i < SLOPE_N; i++) { _ms[i] = msRef - d.idade[i]; _y[i] = d.y[i]; }
  if (isnan(_ema)) reset();
}

void PHM::exportar(EstadoPHM &e, uint32_t msRef) const {
  for (uint8_t i = 0; i < N_SENSORES; i++) _est[i].exportar(e.est[i], msRef);
  _estU.exportar(e.estU, msRef);
  e.nAnt = _nAnt; e.persist = _persist; e.grad = _grad;
  e.falha = _falha; e.limite = _limite; e.critico = _critico;
}

void PHM::importar(const EstadoPHM &e, uint32_t msRef, bool completo) {
  if (completo) {
    for (uint8_t i = 0; i < N_SENSORES; i++) _est[i].importar(e.est[i], msRef);
    _estU.importar(e.estU, msRef);
    _nAnt = e.nAnt; _persist = e.persist; _grad = e.grad;
  }
  _falha = e.falha; _limite = e.limite; _critico = e.critico;
}

// PHM: velocidade de aquecimento, RUL e fusao sensorial (2x SHT40 + LDR)
ResultadoPHM PHM::processar(const Amostra &a) {
  ResultadoPHM r = {};
  r.sensorRef = -1;
  r.tRef = r.tLin1 = r.tLin2 = r.tMod1 = r.tMod2 = r.umid = r.velUmid = r.dT = NAN;
  r.rul = r.rulModelo = -1.0f;

  // Filtro e inclinacao de cada sensor
  float somaU = 0;
  for (uint8_t i = 0; i < N_SENSORES; i++) {
    r.tf[i] = r.v[i] = NAN;
    if (!a.ok[i]) continue;
    _est[i].add(a.t[i], a.ms);
    r.tf[i] = _est[i].valor();
    r.v[i]  = _est[i].inclinacao();
    somaU += a.u[i];
    r.nValidos++;
  }

  if (r.nValidos == 0) {               // sem nenhum sensor: nao ha o que diagnosticar
    _nAnt = 0;
    r.evento = EV_FALHA_SENSOR;
    return r;
  }

  // Umidade (media) e sua taxa de variacao
  if (r.nValidos != _nAnt) { _estU.reset(); _nAnt = r.nValidos; }
  r.umid = somaU / r.nValidos;
  _estU.add(r.umid, a.ms);
  r.velUmid = _estU.inclinacao();

  // Pior caso entre os sensores
  float tMax = -INFINITY, tMin = INFINITY, vMax = -INFINITY, rulMin = INFINITY;
  int8_t iMax = -1, iRul = -1;
  uint8_t prontos = 0;
  bool algumAquece = false, todosAquecem = true;
  for (uint8_t i = 0; i < N_SENSORES; i++) {
    if (isnan(r.tf[i])) continue;
    if (r.tf[i] > tMax) { tMax = r.tf[i]; iMax = i; }
    if (r.tf[i] < tMin) tMin = r.tf[i];
    if (isnan(r.v[i])) { todosAquecem = false; continue; }
    prontos++;
    if (r.v[i] > vMax) vMax = r.v[i];
    if (r.v[i] > V_AQUEC_MIN_C_MIN) {
      algumAquece = true;
      float rul = (T_LIMITE_C - r.tf[i]) / r.v[i];      // eq. 3
      if (rul < 0) rul = 0;
      if (rul < rulMin) { rulMin = rul; iRul = i; }
    } else {
      todosAquecem = false;
    }
  }
  if (prontos == 0) todosAquecem = false;

  // Sensor de referencia: o que vai cruzar o limite primeiro; se nenhum aquece, o mais quente
  r.sensorRef = algumAquece ? iRul : iMax;
  r.tRef = r.tf[r.sensorRef];
  r.janelaCompleta = !isnan(r.v[r.sensorRef]);
  r.velocidade = r.janelaCompleta ? r.v[r.sensorRef] : 0.0f;
  if (algumAquece) r.rul = rulMin;

  // Previsoes publicadas para comparar com a medida (rampa linear x modelo)
  if (r.janelaCompleta) {
    r.tLin1 = r.tRef + r.velocidade * HORIZONTE_1_MIN;
    r.tLin2 = r.tRef + r.velocidade * HORIZONTE_2_MIN;
  }
  r.tMod1 = modeloTermico(r.tRef, HORIZONTE_1_MIN);
  r.tMod2 = modeloTermico(r.tRef, HORIZONTE_2_MIN);
  if (algumAquece) r.rulModelo = rulDoModelo(r.tRef);

  // Tempo para normalizar (compressor resfriando com T acima do limite)
  // tNorm = (T_quente - (T_limite - histerese)) / |v_quente|   (mesma rampa linear da eq. 3)
  r.tQuente = tMax;
  r.vQuente = r.v[iMax];
  r.tNorm = -1.0f;
  const float alvoNorm = T_LIMITE_C - T_HIST_C;
  if (tMax > alvoNorm && !isnan(r.vQuente) && r.vQuente < -V_RESFR_MIN_C_MIN)
    r.tNorm = (tMax - alvoNorm) / (-r.vQuente);

  // Gradiente entre sensores (zona quente)
  if (r.nValidos >= 2) {
    r.dT = tMax - tMin;
    if (r.dT > DIF_T_MAX_C) { if (_grad < 0xFFFF) _grad++; }
    else _grad = 0;
  } else {
    _grad = 0;
  }
  r.gradienteAlto = _grad >= DIF_PERSIST_N;

  // Persistencia: aquecimento continuo SEM luz recente (descarta porta)
  bool aquecFalha = FALHA_EXIGE_TODOS ? todosAquecem : algumAquece;
  if (aquecFalha && !a.luzRecente) { if (_persist < 0xFFFF) _persist++; }
  else _persist = 0;

  // Limite absoluto (backup reativo) com histerese, pelo sensor mais quente
  if (tMax >= T_LIMITE_C) _limite = true;
  else if (tMax < T_LIMITE_C - T_HIST_C) _limite = false;

  // ---- Falha de compressor: persistente + RUL dentro da janela de alerta.
  //      Fica travada ate todos os sensores voltarem a resfriar. ----
  //      T_ARME_FALHA_C (opcional) ignora o aquecimento do ciclo normal do termostato.
  if (!_falha) {
    bool armado = tMax >= T_ARME_FALHA_C;
    if (armado && _persist >= PERSIST_N && r.rul >= 0 && r.rul <= RUL_ALERTA_MIN) _falha = true;
  } else if (prontos > 0 && vMax < -V_RESFR_MIN_C_MIN) {
    _falha = false;
  }

  // Matriz de decisao (Etapa E)
  // aquecimento + luz            -> amarelo (operacao normal)
  // aquecimento no escuro + RUL  -> vermelho (falha de compressor)
  // T >= limite                  -> critico (reativo), salvo se for efeito de porta recem-aberta
  bool limitePorPorta = LIMITE_TOLERA_PORTA && a.luzRecente && !a.portaLonga && !_falha;
  if (!_limite) _critico = false;
  // So vira critico com a temperatura realmente acima do limite. Dentro da faixa de histerese
  // (ja abaixo do limite, voltando ao normal depois de uma porta) nao escala.
  else if (!limitePorPorta && tMax >= T_LIMITE_C) _critico = true;   // uma vez critico, so sai quando T voltar
  if (_critico)                                     r.evento = EV_LIMITE_EXCEDIDO;
  else if (_falha)                                  r.evento = EV_FALHA_COMPRESSOR;
  else if (a.portaLonga)                            r.evento = EV_PORTA_ABERTA_LONGA;
  else if ((algumAquece || _limite) && a.luzRecente) r.evento = EV_PORTA_ABERTA;
  else                                              r.evento = EV_NORMAL;
  return r;
}
