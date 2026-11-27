#include "registro.h"
#include <SPIFFS.h>

static const char ARQ_ATUAL[] = "/reg.csv";
static const char ARQ_ANT[]   = "/reg_ant.csv";
static const char CABECALHO[] =
    "epoch,up_s,t1,t2,t_ref,u1,u2,vel_c_min,rul_min,ldr,porta,evento,conforme\n";

static SemaphoreHandle_t mtx = nullptr;
static bool montado = false;

bool registroInit() {
  if (!mtx) mtx = xSemaphoreCreateMutex();
  montado = SPIFFS.begin(true);     // formata na primeira vez
  return montado;
}

// Acrescenta "valor," (ou so "," se indisponivel)
static int col(char *b, size_t n, float v, int casas, bool vazioSeNegativo = false) {
  if (isnan(v) || (vazioSeNegativo && v < 0)) return snprintf(b, n, ",");
  return snprintf(b, n, "%.*f,", casas, v);
}

void registroGravar(const Telemetria &t) {
  if (!montado) return;
  char l[200];
  int n = snprintf(l, sizeof(l), "%lu,%lu,", (unsigned long)t.epoch, (unsigned long)t.uptime_s);
  for (uint8_t i = 0; i < 2; i++)
    n += col(l + n, sizeof(l) - n, i < N_SENSORES ? t.t[i] : NAN, 2);
  n += col(l + n, sizeof(l) - n, t.temperaturaFiltrada, 2);
  for (uint8_t i = 0; i < 2; i++)
    n += col(l + n, sizeof(l) - n, i < N_SENSORES ? t.u[i] : NAN, 1);
  n += col(l + n, sizeof(l) - n, t.velocidade, 3);
  n += col(l + n, sizeof(l) - n, t.rul, 1, true);
  snprintf(l + n, sizeof(l) - n, "%u,%u,%u,%u\n", (unsigned)t.ldr, (unsigned)t.portaAberta,
           (unsigned)t.evento, (unsigned)t.conforme);

  if (xSemaphoreTake(mtx, pdMS_TO_TICKS(5000)) != pdTRUE) return;
  File f = SPIFFS.open(ARQ_ATUAL, FILE_APPEND);
  if (f && f.size() > REG_MAX_BYTES) {           // gira: atual vira anterior
    f.close();
    SPIFFS.remove(ARQ_ANT);
    SPIFFS.rename(ARQ_ATUAL, ARQ_ANT);
    f = SPIFFS.open(ARQ_ATUAL, FILE_APPEND);
  }
  if (f) { f.print(l); f.close(); }
  xSemaphoreGive(mtx);
}

void registroApagar() {
  if (!montado) return;
  if (xSemaphoreTake(mtx, pdMS_TO_TICKS(5000)) != pdTRUE) return;
  SPIFFS.remove(ARQ_ATUAL);
  SPIFFS.remove(ARQ_ANT);
  xSemaphoreGive(mtx);
}

void registroLer(const std::function<void(const char *, size_t)> &saida) {
  saida(CABECALHO, strlen(CABECALHO));
  if (!montado) return;
  if (xSemaphoreTake(mtx, pdMS_TO_TICKS(5000)) != pdTRUE) return;
  static char buf[1024];
  for (const char *nome : {ARQ_ANT, ARQ_ATUAL}) {
    if (!SPIFFS.exists(nome)) continue;
    File f = SPIFFS.open(nome, FILE_READ);
    while (f && f.available()) {
      size_t n = f.readBytes(buf, sizeof(buf));
      if (!n) break;
      saida(buf, n);
    }
    if (f) f.close();
  }
  xSemaphoreGive(mtx);
}
