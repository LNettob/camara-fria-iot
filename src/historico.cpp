#include "historico.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

struct __attribute__((packed)) Ponto {
  uint32_t epoch;
  int16_t  t1, t2;      // centesimos de grau; INT16_MIN = sem leitura
  uint8_t  porta;
};

static const uint16_t CAP = 1440;          // 12 h a cada 30 s
static Ponto buf[CAP];
static uint16_t ini = 0, n = 0;
static SemaphoreHandle_t mtx = nullptr;

static int16_t cod(float t) { return isnan(t) ? INT16_MIN : (int16_t)lroundf(t * 100.0f); }

void histInit() { if (!mtx) mtx = xSemaphoreCreateMutex(); }

void histAdd(uint32_t epoch, float t1, float t2, bool porta) {
  if (!mtx || !epoch) return;
  if (xSemaphoreTake(mtx, pdMS_TO_TICKS(200)) != pdTRUE) return;
  uint16_t pos = (ini + n) % CAP;
  buf[pos] = {epoch, cod(t1), cod(t2), (uint8_t)porta};
  if (n < CAP) n++; else ini = (ini + 1) % CAP;
  xSemaphoreGive(mtx);
}

void histLer(uint32_t desde, const std::function<void(const char *, size_t)> &saida) {
  if (!mtx) return;
  // copia rapida sob o mutex; o envio pela rede vem depois, sem travar o PHM
  Ponto *copia = (Ponto *)malloc(sizeof(Ponto) * CAP);
  if (!copia) return;
  uint16_t m = 0;
  if (xSemaphoreTake(mtx, pdMS_TO_TICKS(1000)) == pdTRUE) {
    for (uint16_t k = 0; k < n; k++) {
      const Ponto &p = buf[(ini + k) % CAP];
      if (p.epoch >= desde) copia[m++] = p;
    }
    xSemaphoreGive(mtx);
  }
  char linha[48], bloco[1024];
  size_t usado = 0;
  for (uint16_t k = 0; k < m; k++) {
    const Ponto &p = copia[k];
    char a[10] = "", b[10] = "";
    if (p.t1 != INT16_MIN) snprintf(a, sizeof(a), "%.2f", p.t1 / 100.0f);
    if (p.t2 != INT16_MIN) snprintf(b, sizeof(b), "%.2f", p.t2 / 100.0f);
    int len = snprintf(linha, sizeof(linha), "%lu,%s,%s,%u\n", (unsigned long)p.epoch, a, b, (unsigned)p.porta);
    if (usado + len > sizeof(bloco)) { saida(bloco, usado); usado = 0; }
    memcpy(bloco + usado, linha, len);
    usado += len;
  }
  if (usado) saida(bloco, usado);
  free(copia);
}
