#include "nuvem.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include "config.h"
#include "secrets.h"

static QueueHandle_t qVivo   = nullptr;   // ultima leitura (MQTT / ThingSpeak, tempo real)
static QueueHandle_t qSheets = nullptr;   // registros para auditoria (fila offline)
static QueueHandle_t qAlerta = nullptr;   // alertas (Telegram + MQTT)

static WiFiClient   netBroker;
static WiFiClient   netTS;
static PubSubClient mqttBroker(netBroker);
static PubSubClient mqttTS(netTS);

static char idBroker[40];
static char topTelem[112];
static char topAlerta[112];
static char topStatus[112];

static float arred(float x, int casas) {
  float f = powf(10.0f, (float)casas);
  return roundf(x * f) / f;
}

// Grava o campo arredondado, ou null se o valor nao existe
static void campo(JsonDocument &d, const char *k, float v, int casas, bool nuloSeNegativo = false) {
  if (isnan(v) || isinf(v) || (nuloSeNegativo && v < 0)) d[k] = nullptr;
  else d[k] = arred(v, casas);
}

static bool venceu(uint32_t quando) { return (int32_t)(millis() - quando) >= 0; }

// MQTT
static bool conectarBroker() {
  if (!MQTT_BROKER_HOST[0]) return false;
  if (mqttBroker.connected()) return true;
  static uint32_t prox = 0;
  if (!venceu(prox)) return false;
  prox = millis() + MQTT_RETRY_MS;
  const char *u = MQTT_USER[0] ? MQTT_USER : nullptr;
  const char *p = MQTT_USER[0] ? MQTT_PASS : nullptr;
  bool ok = mqttBroker.connect(idBroker, u, p, topStatus, 1, true, "offline");
  if (ok) mqttBroker.publish(topStatus, "online", true);
  return ok;
}

static bool conectarTS() {
  if (!TS_CHANNEL_ID[0] || !TS_CLIENT_ID[0]) return false;
  if (mqttTS.connected()) return true;
  static uint32_t prox = 0;
  if (!venceu(prox)) return false;
  prox = millis() + MQTT_RETRY_MS;
  return mqttTS.connect(TS_CLIENT_ID, TS_USER, TS_PASS);
}

// Payload JSON: temperatura, umidade, RUL, status de porta e classificacao de evento
static void publicarBroker(const Telemetria &t) {
  if (!mqttBroker.connected()) return;
  JsonDocument d;
  d["id"]    = DEVICE_ID;
  d["fw"]    = FW_VERSION;
  d["epoch"] = t.epoch;      // 0 ate o NTP sincronizar
  d["up_s"]  = t.uptime_s;   // base de tempo monotonica
  char k[8];
  for (uint8_t i = 0; i < N_SENSORES; i++) {
    snprintf(k, sizeof(k), "t%u", i + 1);  campo(d, k, t.t[i], 3);    // bruta
    snprintf(k, sizeof(k), "tf%u", i + 1); campo(d, k, t.tf[i], 3);   // filtrada
    snprintf(k, sizeof(k), "u%u", i + 1);  campo(d, k, t.u[i], 1);
  }
  if (t.sensorRef >= 0) d["sensor_ref"] = t.sensorRef + 1;
  else                  d["sensor_ref"] = nullptr;
  campo(d, "temp",      t.temperatura, 3);           // sensor de referencia (pior caso)
  campo(d, "temp_f",    t.temperaturaFiltrada, 3);
  campo(d, "umid",      t.umidade, 1);               // media
  campo(d, "dT",        t.dT, 2);
  campo(d, "vel_c_min", t.velocidade, 4);
  campo(d, "vel_ur_min", t.velUmid, 3);
  campo(d, "rul_min",   t.rul, 1, true);
  d["t_limite"] = T_LIMITE_C;
  d["h1_min"]   = HORIZONTE_1_MIN;
  d["h2_min"]   = HORIZONTE_2_MIN;
  campo(d, "t_lin_h1",  t.tLin1, 3);   // previsao pela rampa de aquecimento
  campo(d, "t_lin_h2",  t.tLin2, 3);
  campo(d, "t_mod_h1",  t.tMod1, 3);   // previsao pelo modelo de 1a ordem
  campo(d, "t_mod_h2",  t.tMod2, 3);
  campo(d, "rul_modelo_min", t.rulModelo, 1, true);
  campo(d, "t_quente",  t.tQuente, 3);
  campo(d, "v_quente",  t.vQuente, 4);
  campo(d, "t_norm_min", t.tNorm, 1, true);     // tempo previsto para voltar abaixo de alvo_norm
  d["alvo_norm"] = T_LIMITE_C - T_HIST_C;
  d["ldr"]          = t.ldr;
  d["porta_aberta"] = t.portaAberta;
  d["conforme"]     = t.conforme;
  d["evento"]       = t.evento;
  d["evento_nome"]  = eventoNome(t.evento);
  d["rssi"]         = WiFi.RSSI();
  static char buf[1000];
  size_t n = serializeJson(d, buf, sizeof(buf));
  mqttBroker.publish(topTelem, (const uint8_t *)buf, n, false);
}

// ThingSpeak: F1 T1 | F2 T2 | F3 UR1 | F4 UR2 | F5 RUL | F6 velocidade | F7 evento | F8 LDR
static void publicarTS(const Telemetria &t) {
  if (!mqttTS.connected()) return;
  char topic[48];
  snprintf(topic, sizeof(topic), "channels/%s/publish", TS_CHANNEL_ID);
  char pl[240];
  size_t n = 0;
  auto add = [&](const char *fmt, double v) {
    if (n < sizeof(pl) - 1) n += snprintf(pl + n, sizeof(pl) - n, fmt, v);
    if (n > sizeof(pl) - 1) n = sizeof(pl) - 1;
  };
  if (t.ok[0]) { add("field1=%.2f&", t.tf[0]); add("field3=%.1f&", t.u[0]); }
  if (N_SENSORES > 1 && t.ok[N_SENSORES - 1]) {
    add("field2=%.2f&", t.tf[N_SENSORES - 1]);
    add("field4=%.1f&", t.u[N_SENSORES - 1]);
  }
  if (t.rul >= 0) add("field5=%.1f&", t.rul);
  add("field6=%.3f&", t.velocidade);
  add("field7=%.0f&", t.evento);
  add("field8=%.0f", t.ldr);
  mqttTS.publish(topic, pl);
}

// HTTPS: Google Sheets e Telegram
// setInsecure() nao valida o certificado do servidor. Para producao,
// troque por setCACert() com o certificado raiz correspondente.
static bool enviarSheets(const Telemetria &t) {
  if (!SHEETS_URL[0]) return true;
  WiFiClientSecure cli;
  cli.setInsecure();
  HTTPClient http;
  // O Apps Script grava a linha e responde 302 (redirecionamento para a resposta).
  // Nao seguimos o redirecionamento: se essa 2a conexao falhasse (Wi-Fi fraco),
  // o firmware achava que nao gravou e reenviava, duplicando linhas na planilha.
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.setTimeout(12000);
  if (!http.begin(cli, SHEETS_URL)) return false;
  http.addHeader("Content-Type", "application/json");

  // Leitura feita antes de o relogio sincronizar: reconstroi a hora pelo tempo decorrido
  uint32_t epoch = t.epoch;
  time_t agora = time(nullptr);
  if (!epoch && agora > 1700000000) epoch = (uint32_t)agora - (millis() - t.ms) / 1000;

  JsonDocument d;
  d["token"] = SHEETS_TOKEN;
  d["id"]    = DEVICE_ID;
  d["fw"]    = FW_VERSION;
  d["epoch"] = epoch;
  campo(d, "t1",   t.tf[0], 2);
  campo(d, "t2",   N_SENSORES > 1 ? t.tf[N_SENSORES - 1] : NAN, 2);
  campo(d, "tref", t.temperaturaFiltrada, 2);
  campo(d, "u1",   t.u[0], 1);
  campo(d, "u2",   N_SENSORES > 1 ? t.u[N_SENSORES - 1] : NAN, 1);
  campo(d, "vel",  t.velocidade, 3);
  campo(d, "rul",  t.rul, 1, true);
  d["ldr"]         = t.ldr;
  d["porta"]       = t.portaAberta ? 1 : 0;
  d["evento"]      = t.evento;
  d["evento_nome"] = eventoNome(t.evento);
  d["conforme"]    = t.conforme ? 1 : 0;
  d["tmin"]        = T_MINIMA_C;
  d["tmax"]        = T_LIMITE_C;
  String body;
  serializeJson(d, body);

  int code = http.POST(body);
  http.end();
  // 302 = o doPost ja executou e gravou; 200 tambem e sucesso
  if (code != 200 && code != 302) Serial.printf("[SHEETS] falha HTTP %d (nova tentativa em 5 s)\n", code);
  return code == 200 || code == 302;
}

// Pede ao Apps Script para arquivar a aba atual e comecar uma nova
static bool enviarNovoEnsaioSheets() {
  if (!SHEETS_URL[0]) return true;
  WiFiClientSecure cli;
  cli.setInsecure();
  HTTPClient http;
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setTimeout(12000);
  if (!http.begin(cli, SHEETS_URL)) return false;
  http.addHeader("Content-Type", "application/json");
  JsonDocument d;
  d["token"] = SHEETS_TOKEN;
  d["id"]    = DEVICE_ID;
  d["acao"]  = "novo_ensaio";
  String body;
  serializeJson(d, body);
  int code = http.POST(body);
  String resp = code > 0 ? http.getString() : String();
  http.end();
  Serial.printf("[ENSAIO] Sheets: HTTP %d %s\n", code, resp.c_str());
  return code >= 200 && code < 400 && resp.indexOf("arquivada") >= 0;   // script antigo nao responde isso
}

static bool enviarTelegram(const char *texto) {
  if (!TG_TOKEN[0] || !TG_CHAT_ID[0]) return true;
  WiFiClientSecure cli;
  cli.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  String url = String("https://api.telegram.org/bot") + TG_TOKEN + "/sendMessage";
  if (!http.begin(cli, url)) return false;
  http.addHeader("Content-Type", "application/json");
  JsonDocument d;
  d["chat_id"] = TG_CHAT_ID;
  d["text"]    = texto;
  String body;
  serializeJson(d, body);
  int code = http.POST(body);
  http.end();
  return code == 200;
}

// Tarefa 3: comunicacao (core 0)
static void taskNuvem(void *) {
  bool ntpIniciado = false;
  static Alerta al;
  bool tenhoAlerta = false, alertaNoMqtt = false;
  uint8_t tentAlerta = 0, tentSheets = 0;
  uint32_t proxAlerta = 0, proxSheets = 0, ultTS = 0;
  bool tsJaPublicou = false;
  static Telemetria viva, head, conf;

  for (;;) {
    // Zerar dados e comecar novo ensaio (pedido pela pagina web)
    if (g_zerarPedido) {
      xQueueReset(qSheets);
      xQueueReset(qVivo);
      xQueueReset(qAlerta);
      tenhoAlerta = false;
      tentSheets = 0;
      if (WiFi.status() == WL_CONNECTED) {
        bool ok = !g_zerarPlanilha;
        for (uint8_t t = 0; t < 3 && !ok; t++) ok = enviarNovoEnsaioSheets();
        char m[200];
        snprintf(m, sizeof(m), "🧹 %s: dados zerados pela página web. Novo ensaio começando agora.%s", DEVICE_ID,
                 g_zerarPlanilha ? (ok ? " Planilha arquivada e aba nova criada." : " ATENÇÃO: não consegui arquivar a planilha.") : "");
        enviarTelegram(m);
        if (mqttBroker.connected()) {
          mqttBroker.publish(topAlerta, m, true);
          mqttBroker.loop();
        }
      }
      g_zerarPedido = false;
      g_reiniciar = true;
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    if (g_reiniciar) { vTaskDelay(pdMS_TO_TICKS(200)); continue; }

    if (g_otaAtivo || WiFi.status() != WL_CONNECTED) {
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    if (!ntpIniciado) {
      configTzTime(TZ_INFO, NTP_1, NTP_2);
      ntpIniciado = true;
    }

    // 1) Conexoes MQTT
    if (conectarBroker()) mqttBroker.loop();
    if (conectarTS())     mqttTS.loop();

    // 2) Alertas (prioridade): topico MQTT de alerta + Telegram com novas tentativas
    if (!tenhoAlerta && xQueueReceive(qAlerta, &al, 0) == pdTRUE) {
      tenhoAlerta = true;
      alertaNoMqtt = false;
      tentAlerta = 0;
      proxAlerta = millis();
    }
    if (tenhoAlerta && venceu(proxAlerta)) {
      if (!alertaNoMqtt && mqttBroker.connected())
        alertaNoMqtt = mqttBroker.publish(topAlerta, al.texto, true);   // retido: ultimo alerta
      if (enviarTelegram(al.texto) || ++tentAlerta >= TG_MAX_TENT) tenhoAlerta = false;
      else proxAlerta = millis() + 3000;
    }

    // 3) Telemetria em tempo real (so dado fresco; o historico vai pelo Sheets)
    if (xQueueReceive(qVivo, &viva, 0) == pdTRUE) {
      if ((millis() - viva.ms) < 2UL * INTERVALO_LEITURA_S * 1000UL) {
        publicarBroker(viva);
        if (!tsJaPublicou || (millis() - ultTS) >= TS_MIN_MS) {
          publicarTS(viva);
          ultTS = millis();
          tsJaPublicou = true;
        }
      }
    }

    // 4) Registros de auditoria: Google Sheets, em ordem, com novas tentativas
    if (venceu(proxSheets) && xQueuePeek(qSheets, &head, 0) == pdTRUE) {
      if (enviarSheets(head) || ++tentSheets >= SHEETS_MAX_TENT) {
        // so remove se a cabeca da fila ainda for o registro enviado
        if (xQueuePeek(qSheets, &conf, 0) == pdTRUE && conf.ms == head.ms) xQueueReceive(qSheets, &conf, 0);
        tentSheets = 0;
      } else {
        proxSheets = millis() + 5000;
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// API publica
void nuvemInit() {
  qVivo   = xQueueCreate(1, sizeof(Telemetria));
  qSheets = xQueueCreate(TELEM_QUEUE_LEN, sizeof(Telemetria));
  qAlerta = xQueueCreate(8, sizeof(Alerta));

  uint64_t mac = ESP.getEfuseMac();
  snprintf(idBroker, sizeof(idBroker), "%s-%04X", DEVICE_ID, (unsigned)(mac & 0xFFFF));
  snprintf(topTelem, sizeof(topTelem), "%s/telemetria", MQTT_TOPIC_BASE);
  snprintf(topAlerta, sizeof(topAlerta), "%s/alerta", MQTT_TOPIC_BASE);
  snprintf(topStatus, sizeof(topStatus), "%s/status", MQTT_TOPIC_BASE);

  mqttBroker.setServer(MQTT_BROKER_HOST, MQTT_BROKER_PORT);
  mqttBroker.setBufferSize(1280);
  mqttBroker.setKeepAlive(60);
  mqttBroker.setSocketTimeout(5);
  mqttTS.setServer(TS_HOST, TS_PORT);
  mqttTS.setBufferSize(512);
  mqttTS.setKeepAlive(60);
  mqttTS.setSocketTimeout(5);

  xTaskCreatePinnedToCore(taskNuvem, "nuvem", 12288, nullptr, 1, nullptr, 0);
}

void nuvemEnfileirarTelemetria(const Telemetria &t) {
  if (!qVivo) return;
  xQueueOverwrite(qVivo, &t);
  if (!t.paraSheets) return;
  if (xQueueSend(qSheets, &t, 0) != pdTRUE) {   // fila cheia: descarta o registro mais antigo
    Telemetria descarte;
    xQueueReceive(qSheets, &descarte, 0);
    xQueueSend(qSheets, &t, 0);
  }
}

void nuvemEnfileirarAlerta(const char *texto) {
  if (!qAlerta) return;
  Alerta a;
  strlcpy(a.texto, texto, sizeof(a.texto));
  xQueueSend(qAlerta, &a, 0);
}
