// Ensaio de consumo - so no ambiente [env:energia]
//
// Ciclo: acorda -> le os 2 SHT40 e o LDR -> (opcional) liga o Wi-Fi e publica
// um JSON via MQTT -> deep sleep por ENERGIA_SLEEP_S.
// Serve para medir I_ativo e I_sleep com o multimetro em serie e alimentar a
// equacao de autonomia. NAO faz PHM, alertas, Sheets, OTA nem pagina web:
// para voltar ao firmware completo grave o ambiente "usb" pelo cabo.
// O Wi-Fi usado e o que ja foi salvo pelo portal do firmware completo.
#ifdef ENSAIO_ENERGIA

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <esp_sleep.h>
#include "config.h"
#include "secrets.h"
#include "sensores.h"

RTC_DATA_ATTR static uint32_t ciclo = 0;          // sobrevive ao deep sleep
RTC_DATA_ATTR static uint32_t ultAtivoMs = 0;     // duracao do ciclo ativo anterior

void setup() {
  uint32_t t0 = millis();
  Serial.begin(115200);
  ciclo++;

  uint8_t n = sensoresInit();
  float t[N_SENSORES], u[N_SENSORES];
  bool ok[N_SENSORES];
  for (uint8_t i = 0; i < N_SENSORES; i++) {
    t[i] = u[i] = NAN;
    ok[i] = lerSHT(i, t[i], u[i]);
  }
  int ldr = lerLDR();

  char js[240];
  int k = snprintf(js, sizeof(js), "{\"id\":\"%s\",\"ciclo\":%lu,\"ativo_ant_ms\":%lu,\"ldr\":%d",
                   DEVICE_ID, (unsigned long)ciclo, (unsigned long)ultAtivoMs, ldr);
  for (uint8_t i = 0; i < N_SENSORES; i++)
    if (ok[i]) k += snprintf(js + k, sizeof(js) - k, ",\"t%u\":%.2f,\"u%u\":%.1f", i + 1, t[i], i + 1, u[i]);
  snprintf(js + k, sizeof(js) - k, "}");
  Serial.printf("\n[ENERGIA] ciclo %lu | %u sensor(es) | %s\n", (unsigned long)ciclo, n, js);

  bool enviado = false;
  if (ENERGIA_TRANSMITIR) {
    WiFi.mode(WIFI_STA);
    WiFi.begin();                                   // credenciais salvas na flash
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < ENERGIA_WIFI_MAX_MS) delay(20);
    if (WiFi.status() == WL_CONNECTED) {
      WiFiClient net;
      PubSubClient mqtt(net);
      char topico[128], id[40];
      snprintf(topico, sizeof(topico), "%s/energia", MQTT_TOPIC_BASE);
      snprintf(id, sizeof(id), "%s-energia", DEVICE_ID);
      mqtt.setServer(MQTT_BROKER_HOST, MQTT_BROKER_PORT);
      mqtt.setBufferSize(384);
      mqtt.setSocketTimeout(4);
      if (mqtt.connect(id, MQTT_USER[0] ? MQTT_USER : nullptr, MQTT_USER[0] ? MQTT_PASS : nullptr)) {
        enviado = mqtt.publish(topico, js);
        mqtt.loop();
        mqtt.disconnect();
        net.flush();
      }
    }
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }

  ultAtivoMs = millis() - t0;
  Serial.printf("[ENERGIA] ativo por %lu ms | MQTT %s | dormindo %lu s\n", (unsigned long)ultAtivoMs,
                ENERGIA_TRANSMITIR ? (enviado ? "enviado" : "FALHOU") : "desligado",
                (unsigned long)ENERGIA_SLEEP_S);
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)ENERGIA_SLEEP_S * 1000000ULL);
  esp_deep_sleep_start();
}

void loop() {}

#endif  // ENSAIO_ENERGIA
