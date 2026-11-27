#pragma once
#include <Arduino.h>
#include "config.h"
#include "state.h"

// Copia do estado para salvar na flash. Os tempos ficam como "idade" (ms antes
// do instante de referencia), porque o millis() recomeca do zero apos reiniciar.
struct EstimadorDados {
  uint8_t  init, n, idx;
  float    ema;
  uint32_t idadeUlt;
  uint32_t idade[SLOPE_N];
  float    y[SLOPE_N];
};

struct EstadoPHM {
  EstimadorDados est[N_SENSORES];
  EstimadorDados estU;
  uint8_t  nAnt;
  uint16_t persist, grad;
  uint8_t  falha, limite, critico;
};

// Filtro EMA + regressao linear sobre as ultimas SLOPE_N amostras filtradas.
class Estimador {
public:
  void  exportar(EstimadorDados &d, uint32_t msRef) const;
  void  importar(const EstimadorDados &d, uint32_t msRef);
  void  reset() { _init = false; _n = 0; _idx = 0; }
  void  add(float x, uint32_t ms);
  bool  pronto() const { return _n >= SLOPE_N; }
  float valor() const { return _ema; }
  float inclinacao() const;        // unidades/min; NAN enquanto a janela nao enche

private:
  bool     _init = false;
  float    _ema = 0;
  uint32_t _ult = 0;
  uint32_t _ms[SLOPE_N] = {0};
  float    _y[SLOPE_N] = {0};
  uint8_t  _n = 0, _idx = 0;
};

struct ResultadoPHM {
  float   tf[N_SENSORES];   // temperatura filtrada (NAN = sensor sem leitura)
  float   v[N_SENSORES];    // C/min (NAN = janela incompleta)
  int8_t  sensorRef;        // sensor de referencia: menor RUL, ou o mais quente
  uint8_t nValidos;
  float   tRef;             // temperatura filtrada do sensor de referencia
  float   velocidade;       // C/min do sensor de referencia (eq. 2)
  float   rul;              // min (eq. 3); < 0 = nao aplicavel
  float   tLin1, tLin2;     // T + v*H (rampa linear)
  float   tMod1, tMod2;     // previsao do modelo de 1a ordem
  float   rulModelo;        // RUL pelo modelo; < 0 = nao aplicavel
  float   umid;             // media dos sensores validos
  float   velUmid;          // %UR/min (NAN = janela incompleta)
  float   dT;               // mais quente - mais frio (NAN com menos de 2 sensores)
  float   tQuente;          // temperatura filtrada do sensor mais quente
  float   vQuente;          // C/min do sensor mais quente (NAN = janela incompleta)
  float   tNorm;            // min ate voltar abaixo de T_LIMITE_C - T_HIST_C; < 0 = nao aplicavel
  bool    gradienteAlto;    // dT > DIF_T_MAX_C por DIF_PERSIST_MIN
  bool    janelaCompleta;
  uint8_t evento;
};

class PHM {
public:
  ResultadoPHM processar(const Amostra &a);
  void exportar(EstadoPHM &e, uint32_t msRef) const;
  // completo = false: retoma so os alarmes travados (falha, limite), sem a janela de velocidade
  void importar(const EstadoPHM &e, uint32_t msRef, bool completo);

private:
  Estimador _est[N_SENSORES];
  Estimador _estU;
  uint8_t   _nAnt = 0;
  uint16_t  _persist = 0;
  uint16_t  _grad = 0;
  bool      _falha = false;
  bool      _limite = false;
  bool      _critico = false;
};
