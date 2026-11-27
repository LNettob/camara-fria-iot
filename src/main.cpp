// Sistema IoT para Camaras Frigorificas - firmware principal
// Tres tarefas FreeRTOS:
//    taskLeitura (core 1)  le os 2 SHT40 pelo TCA9548A e o LDR
//    taskPHM     (core 1)  velocidade de aquecimento, RUL e fusao sensorial
//    taskNuvem   (core 0)  Wi-Fi: MQTT, ThingSpeak, Google Sheets, Telegram
#ifndef ENSAIO_ENERGIA   // o ambiente [env:energia] usa ensaio_energia.cpp no lugar deste arquivo

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <ArduinoOTA.h>
#include <time.h>
#include <esp_system.h>
#include "config.h"
#include "state.h"
#include "sensores.h"
#include "phm.h"
#include "nuvem.h"
#include "registro.h"
#include "webota.h"
#include "ajustes.h"
#include "persist.h"
#include "historico.h"

static QueueHandle_t qAmostra = nullptr;

// Utilidades
static uint32_t epochAgora() {
  time_t now = time(nullptr);
  return now > 1700000000 ? (uint32_t)now : 0;   // 0 = NTP ainda nao sincronizou
}

// Hora local daqui a "min" minutos (vazio se o relogio ainda nao sincronizou)
static void horaDaqui(float min, char *out, size_t n) {
  out[0] = 0;
  time_t agora = time(nullptr);
  if (agora < 1700000000) return;
  time_t alvo = agora + (time_t)(min * 60.0f);
  struct tm lt;
  localtime_r(&alvo, &lt);
  strftime(out, n, "%H:%M", &lt);
}

static bool ehVermelho(uint8_t e) { return e == EV_FALHA_COMPRESSOR || e == EV_LIMITE_EXCEDIDO; }

static void enviarAlerta(const char *titulo, const Telemetria &t, bool comRul) {
  char b[sizeof(Alerta::texto)];
  size_t n = 0;
  auto add = [&](const char *fmt, ...) {
    if (n >= sizeof(b) - 1) return;
    va_list ap;
    va_start(ap, fmt);
    int k = vsnprintf(b + n, sizeof(b) - n, fmt, ap);
    va_end(ap);
    if (k > 0) n = min(n + (size_t)k, sizeof(b) - 1);
  };
  add("%s\nCâmara: %s (%s)", titulo, DEVICE_ID, PERFIL_NOME);
  for (uint8_t i = 0; i < N_SENSORES; i++) {
    if (t.ok[i]) add("\n%s: %.2f °C | %.1f %%UR", SENSOR_NOME[i], t.tf[i], t.u[i]);
    else         add("\n%s: sem leitura", SENSOR_NOME[i]);
  }
  if (t.sensorRef >= 0) add("\nVel. aquecimento: %.3f °C/min (%s)", t.velocidade, SENSOR_NOME[t.sensorRef]);
  add("\nLimite: %.1f °C", T_LIMITE_C);
  if (comRul && t.rul >= 0) add("\nRUL estimada: %.0f min", t.rul);
  // Previsao pela rampa atual: "em X min estara a Y graus"
  if (!isnan(t.tLin1) && !isnan(t.tLin2))
    add("\nPrevisão (taxa atual %+.2f °C/min): em %.0f min ≈ %.1f °C; em %.0f min ≈ %.1f °C", t.velocidade,
        HORIZONTE_1_MIN, t.tLin1, HORIZONTE_2_MIN, t.tLin2);
  if (t.tNorm >= 0) {
    char hora[8] = "";
    horaDaqui(t.tNorm, hora, sizeof(hora));
    if (t.tNorm <= T_NORM_MAX_MIN)
      add("\nResfriando %.2f °C/min: volta abaixo de %.1f °C em ~%.0f min%s%s", t.vQuente, T_LIMITE_C - T_HIST_C,
          t.tNorm, hora[0] ? ", por volta das " : "", hora);
    else
      add("\nResfriando devagar (%.2f °C/min): mais de %.0f h para voltar abaixo de %.1f °C", t.vQuente,
          T_NORM_MAX_MIN / 60, T_LIMITE_C - T_HIST_C);
  }
  if (!isnan(t.velUmid) && t.velUmid >= UR_SALTO_PCT_MIN)
    add("\nUR subindo %.1f %%/min (possível entrada de ar externo)", t.velUmid);
  nuvemEnfileirarAlerta(b);
  Serial.printf("[ALERTA] %s\n", titulo);
}

// Tarefa 1: leitura sensorial (SHT40 x2 via TCA9548A + LDR)
static void taskLeitura(void *) {
  bool luz = false, luzAmostrada = false, teveLuz = false, primeira = true;
  uint32_t luzDesdeMs = 0, ultimaLuzMs = 0, ultPeriodicaMs = 0, ultAmostraMs = 0;

  for (;;) {
    uint32_t agora = millis();

    // LDR (rapido) com histerese
    int raw = lerLDR();
    if (!luz && raw > g_ldrOn) { luz = true; luzDesdeMs = agora; }
    else if (luz && raw < g_ldrOff) { luz = false; }
    g_ldrAgora = (uint16_t)raw;
    g_luzAgora = luz;
    if (luz) { ultimaLuzMs = agora; teveLuz = true; uint32_t e = epochAgora(); if (e) g_epochUltimaLuz = e; }
    else if (teveLuz && (agora - ultimaLuzMs) >= LUZ_JANELA_S * 1000UL) teveLuz = false;
    bool luzAntesDoReinicio = g_luzRecenteAte && epochAgora() && epochAgora() < g_luzRecenteAte;
    bool luzRecente = luz || teveLuz || luzAntesDoReinicio;
    bool portaLonga = luz && (agora - luzDesdeMs) > PORTA_ABERTA_MAX_S * 1000UL;

    // SHT40: a cada INTERVALO_LEITURA_S, ou logo que a porta muda de estado
    bool periodica = primeira || (agora - ultPeriodicaMs) >= INTERVALO_LEITURA_S * 1000UL;
    bool porMudanca = (luz != luzAmostrada) && (agora - ultAmostraMs) >= AMOSTRA_MIN_GAP_MS;
    if (periodica || porMudanca) {
      if (periodica) ultPeriodicaMs = agora;
      primeira = false;
      ultAmostraMs = agora;
      luzAmostrada = luz;

      Amostra a = {};
      a.ms = agora;
      a.ldr = (uint16_t)raw;
      a.luz = luz;
      a.luzRecente = luzRecente;
      a.portaLonga = portaLonga;
      for (uint8_t i = 0; i < N_SENSORES; i++) {
        a.t[i] = a.u[i] = NAN;
        a.ok[i] = lerSHT(i, a.t[i], a.u[i]);
        if (!a.ok[i]) sensorReiniciar(i);        // tenta recuperar para a proxima leitura
      }
      xQueueSend(qAmostra, &a, 0);
    }
    vTaskDelay(pdMS_TO_TICKS(INTERVALO_LDR_MS));
  }
}

// Tarefa 2: PHM (velocidade, RUL, fusao sensorial) e geracao de alertas
static void taskPHM(void *) {
  PHM phm;
  Amostra a;
  uint8_t evAnt = EV_NORMAL;
  uint32_t ultVermelhoMs = 0, ciclo = 0;
  uint8_t falhas[N_SENSORES] = {};
  bool alertado[N_SENSORES] = {};
  bool gradAnt = false, portaAnt = false;
  float tRegistrada = NAN;
  uint32_t nSalvar = 0;

  // Continuidade: retoma o estado salvo antes do reinicio
  static Snapshot snap;
  if (persistLer(snap)) {
    uint32_t t0 = millis();
    while (!epochAgora() && millis() - t0 < ESTADO_ESPERA_NTP_S * 1000UL) vTaskDelay(pdMS_TO_TICKS(500));
    uint32_t agoraEp = epochAgora();
    uint32_t parado = (agoraEp && agoraEp >= snap.epoch) ? agoraEp - snap.epoch : UINT32_MAX;
    if (parado <= ESTADO_RESTAURAR_MAX_S) {
      uint32_t msRef = millis() - parado * 1000UL;          // o instante do retrato no relogio atual
      phm.importar(snap.phm, msRef, true);
      evAnt = snap.evAnt;
      ultVermelhoMs = msRef - snap.idadeVermelhoMs;
      if (snap.epochUltimaLuz) g_luzRecenteAte = snap.epochUltimaLuz + LUZ_JANELA_S;
      Serial.printf("[ESTADO] Retomado: equipamento ficou parado %lu s. Calculos continuam.\n", (unsigned long)parado);
    } else if (parado <= ESTADO_ALARMES_MAX_S || !agoraEp) {
      phm.importar(snap.phm, millis(), false);              // so os alarmes travados
      evAnt = snap.evAnt;
      ultVermelhoMs = millis();
      Serial.printf("[ESTADO] Parado %s: janela de velocidade recomeca, alarmes mantidos.\n",
                    agoraEp ? "por muito tempo" : "(sem relogio)");
    } else {
      Serial.println("[ESTADO] Retrato muito antigo: comecando do zero.");
    }
  }

  for (;;) {
    if (xQueueReceive(qAmostra, &a, portMAX_DELAY) != pdTRUE) continue;
    ResultadoPHM r = phm.processar(a);
    g_sensorOk = r.nValidos > 0;

    Telemetria tel = {};
    tel.epoch = epochAgora();
    tel.ms = a.ms;
    tel.uptime_s = a.ms / 1000;
    tel.conforme = r.nValidos > 0;
    for (uint8_t i = 0; i < N_SENSORES; i++) {
      tel.t[i] = a.t[i];
      tel.u[i] = a.u[i];
      tel.ok[i] = a.ok[i];
      tel.tf[i] = r.tf[i];
      if (a.ok[i] && (r.tf[i] > T_LIMITE_C || r.tf[i] < T_MINIMA_C)) tel.conforme = false;
    }
    tel.sensorRef = r.sensorRef;
    tel.temperatura = r.sensorRef >= 0 ? a.t[r.sensorRef] : NAN;
    tel.temperaturaFiltrada = r.tRef;
    tel.umidade = r.umid;
    tel.dT = r.dT;
    tel.velocidade = r.velocidade;
    tel.velUmid = r.velUmid;
    tel.rul = r.rul;
    tel.tLin1 = r.tLin1; tel.tLin2 = r.tLin2;
    tel.tMod1 = r.tMod1; tel.tMod2 = r.tMod2;
    tel.rulModelo = r.rulModelo;
    tel.tQuente = r.tQuente;
    tel.vQuente = r.vQuente;
    tel.tNorm = r.tNorm;
    tel.ldr = a.ldr;
    tel.portaAberta = a.luz;
    tel.luzRecente = a.luzRecente;
    tel.gradienteAlto = r.gradienteAlto;
    tel.evento = r.evento;

    // Registro periodico ou por alteracao
    bool mudouT = !isnan(r.tRef) && (isnan(tRegistrada) || fabsf(r.tRef - tRegistrada) >= DELTA_T_REGISTRO_C);
    tel.paraSheets = (ciclo % SHEETS_CADA_N == 0) || r.evento != evAnt || a.luz != portaAnt || mudouT;
    if (tel.paraSheets && !isnan(r.tRef)) tRegistrada = r.tRef;
    portaAnt = a.luz;
    ciclo++;

    // Saude de cada sensor
    for (uint8_t i = 0; i < N_SENSORES; i++) {
      char m[160];
      if (a.ok[i]) {
        if (alertado[i]) {
          snprintf(m, sizeof(m), "✅ Sensor %s (canal %d do TCA9548A) voltou a responder.", SENSOR_NOME[i], sensorCanal(i));
          nuvemEnfileirarAlerta(m);
        }
        falhas[i] = 0;
        alertado[i] = false;
      } else {
        if (falhas[i] < 255) falhas[i]++;
        Serial.printf("[SHT40] %s (canal %d): falha de leitura (%u)\n", SENSOR_NOME[i], sensorCanal(i), falhas[i]);
        if (falhas[i] >= SENSOR_FALHAS_ALERTA && !alertado[i]) {
          alertado[i] = true;
          snprintf(m, sizeof(m), "⚠️ Sensor %s (canal %d do TCA9548A) sem resposta em %s. %s", SENSOR_NOME[i],
                   sensorCanal(i), DEVICE_ID,
                   r.nValidos > 0 ? "Monitoramento segue com o outro sensor." : "NENHUM sensor ativo: monitoramento parado!");
          nuvemEnfileirarAlerta(m);
        }
      }
    }

    // Aviso de gradiente termico (zona quente)
    if (r.gradienteAlto && !gradAnt) {
      char m[200];
      snprintf(m, sizeof(m), "🟠 Diferença de %.1f °C entre %s e %s há mais de %u min em %s. Verifique circulação de ar e disposição da carga.",
               r.dT, SENSOR_NOME[0], SENSOR_NOME[N_SENSORES - 1], (unsigned)DIF_PERSIST_MIN, DEVICE_ID);
      nuvemEnfileirarAlerta(m);
    }
    gradAnt = r.gradienteAlto;

    // Compressor voltou a resfriar com a temperatura acima do limite
    static bool normAnt = false;
    bool norm = r.tNorm >= 0 && ehVermelho(r.evento);
    if (norm && !normAnt) enviarAlerta("🔵 Temperatura voltando a cair (resfriamento detectado)", tel, false);
    normAnt = norm;

    // Alertas por transicao de evento
    bool mudouEvento = r.evento != evAnt;
    if (r.evento != evAnt) {
      if (ehVermelho(evAnt) && !ehVermelho(r.evento) && r.evento != EV_FALHA_SENSOR)
        enviarAlerta("✅ Temperatura normalizada", tel, false);

      switch (r.evento) {
        case EV_FALHA_COMPRESSOR:
          enviarAlerta("🔴 ALERTA VERMELHO: possível falha no compressor (aquecimento sem abertura de porta)", tel, true);
          ultVermelhoMs = a.ms;
          break;
        case EV_LIMITE_EXCEDIDO:
          enviarAlerta("🔴 CRÍTICO: temperatura acima do limite de conservação", tel, true);
          ultVermelhoMs = a.ms;
          break;
        case EV_PORTA_ABERTA_LONGA: {
          char tit[80];
          snprintf(tit, sizeof(tit), "🟠 Porta aberta há mais de %u min", (unsigned)(PORTA_ABERTA_MAX_S / 60));
          enviarAlerta(tit, tel, false);
          break;
        }
        case EV_PORTA_ABERTA:
          if (NOTIFICAR_AMARELO)
            enviarAlerta("🟡 ALERTA AMARELO: porta aberta (operação normal)", tel, false);
          break;
        default: break;
      }
      evAnt = r.evento;
    } else if (ehVermelho(r.evento) && (a.ms - ultVermelhoMs) >= ALERTA_REPETICAO_S * 1000UL) {
      enviarAlerta(r.evento == EV_FALHA_COMPRESSOR
                       ? "🔴 (lembrete) falha no compressor persiste"
                       : "🔴 (lembrete) temperatura acima do limite",
                   tel, true);
      ultVermelhoMs = a.ms;
    }

    xSemaphoreTake(g_mutex, portMAX_DELAY);
    g_ultima = tel;
    xSemaphoreGive(g_mutex);
    if (g_zerarPedido || g_reiniciar) continue;     // zerando: descarta ate reiniciar
    histAdd(tel.epoch, a.ok[0] ? r.tf[0] : NAN, N_SENSORES > 1 && a.ok[N_SENSORES - 1] ? r.tf[N_SENSORES - 1] : NAN, a.luz);
    nuvemEnfileirarTelemetria(tel);
    if (tel.paraSheets) registroGravar(tel);

    // Retrato do estado na flash (para continuar apos um reinicio)
    if (tel.epoch && (++nSalvar % ESTADO_SALVAR_CADA_N == 0 || mudouEvento)) {
      snap.epoch = tel.epoch;
      phm.exportar(snap.phm, a.ms);
      snap.evAnt = evAnt;
      snap.idadeVermelhoMs = a.ms - ultVermelhoMs;
      snap.epochUltimaLuz = g_epochUltimaLuz;
      persistGravar(snap);
    }

    Serial.printf("[%lus]", (unsigned long)(a.ms / 1000));
    for (uint8_t i = 0; i < N_SENSORES; i++) {
      if (a.ok[i]) Serial.printf(" %s=%.2fC/%.1f%%", SENSOR_NOME[i], a.t[i], a.u[i]);
      else         Serial.printf(" %s=FALHA", SENSOR_NOME[i]);
    }
    Serial.printf(" ref=%s Tf=%.2f v=%.3f C/min RUL=%.1f LDR=%u luz=%d ev=%s\n",
                  r.sensorRef >= 0 ? SENSOR_NOME[r.sensorRef] : "-", r.tRef, r.velocidade, r.rul,
                  (unsigned)a.ldr, (int)a.luz, eventoNome(r.evento));
  }
}

// Wi-Fi + OTA
static void conectarWiFi() {
  WiFi.setHostname(HOSTNAME);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(true);

  WiFiManager wm;
  wm.setConfigPortalTimeout(WIFI_PORTAL_TIMEOUT_S);
  wm.setConnectTimeout(20);
  Serial.println("[WiFi] Conectando (ou abrindo portal de configuracao)...");
  if (wm.autoConnect(WIFI_AP_NAME, WIFI_AP_PASS)) {
    Serial.printf("[WiFi] Conectado. IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("[WiFi] Sem rede. Operando offline; sensores continuam ativos.");
  }
}

static void configurarOTA() {
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { g_otaAtivo = true; Serial.println("[OTA] Inicio"); });
  ArduinoOTA.onEnd([]() { Serial.println("\n[OTA] Fim, reiniciando"); });
  ArduinoOTA.onProgress([](unsigned int p, unsigned int total) {
    static uint8_t ult = 255;
    uint8_t pct = (uint8_t)(p * 100 / total);
    if (pct != ult && pct % 10 == 0) { Serial.printf("[OTA] %u%%\n", pct); ult = pct; }
  });
  ArduinoOTA.onError([](ota_error_t e) { g_otaAtivo = false; Serial.printf("[OTA] Erro %u\n", e); });
}

// Arduino
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("\n=== Camara Fria IoT | %s | FW %s | %s (%.0f a %.0f C) ===\n", DEVICE_ID, FW_VERSION,
                PERFIL_NOME, T_MINIMA_C, T_LIMITE_C);

  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BOTAO, INPUT_PULLUP);
  g_mutex = xSemaphoreCreateMutex();
  qAmostra = xQueueCreate(8, sizeof(Amostra));

  ajustesCarregar();
  histInit();
  Serial.printf("[LDR] limiares: luz acima de %d, escuro abaixo de %d\n", g_ldrOn, g_ldrOff);
  uint8_t n = sensoresInit();
  sensoresDiagnostico(Serial);
  if (n < N_SENSORES) Serial.printf("[SHT40] ATENCAO: %u de %u sensores encontrados.\n", n, N_SENSORES);

  if (!registroInit()) Serial.println("[FLASH] SPIFFS indisponivel: sem copia local dos registros.");

  nuvemInit();
  {
    const char *motivo;
    switch (esp_reset_reason()) {
      case ESP_RST_POWERON:  motivo = "energia ligada (queda ou religamento da alimentacao)"; break;
      case ESP_RST_BROWNOUT: motivo = "queda de tensao (brownout): fonte ou cabo USB fraco"; break;
      case ESP_RST_PANIC:    motivo = "erro de software (panic)"; break;
      case ESP_RST_INT_WDT:
      case ESP_RST_TASK_WDT:
      case ESP_RST_WDT:      motivo = "watchdog (travamento)"; break;
      case ESP_RST_SW:       motivo = "reinicio pelo proprio firmware (OTA, botao Zerar ou Wi-Fi offline)"; break;
      case ESP_RST_EXT:      motivo = "botao EN / reset externo"; break;
      default:               motivo = "outro"; break;
    }
    Serial.printf("[BOOT] Motivo do reinicio: %s\n", motivo);
    char m[200];
    snprintf(m, sizeof(m), "[%s] Equipamento reiniciado. Motivo: %s.", DEVICE_ID, motivo);
    nuvemEnfileirarAlerta(m);
  }
  xTaskCreatePinnedToCore(taskPHM, "phm", 8192, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(taskLeitura, "leitura", 4096, nullptr, 3, nullptr, 1);

  configurarOTA();
  conectarWiFi();   // bloqueia ate conectar ou estourar o timeout do portal
}

void loop() {
  static bool servicosOn = false;
  static uint32_t offlineDesde = 0, botaoDesde = 0;
  bool online = WiFi.status() == WL_CONNECTED;

  // Servicos locais sobem assim que houver rede (mesmo se conectar depois)
  if (online && !servicosOn) {
    ArduinoOTA.begin();
    webBegin();
    servicosOn = true;
    Serial.printf("[OTA] Pronto: %s.local | Web: http://%s/\n", HOSTNAME, WiFi.localIP().toString().c_str());
  }
  if (servicosOn) { ArduinoOTA.handle(); webLoop(); }

  // Pedido de "zerar dados": a tarefa de nuvem ja limpou tudo -> reinicia do zero
  if (g_reiniciar) {
    Serial.println("[ENSAIO] Dados zerados. Reiniciando...");
    delay(800);
    ESP.restart();
  }

  // Watchdog de conectividade
  if (online) offlineDesde = 0;
  else {
    if (!offlineDesde) offlineDesde = millis() | 1;
    if (millis() - offlineDesde > WIFI_OFFLINE_RESTART_S * 1000UL) {
      Serial.println("[WiFi] Offline por muito tempo. Reiniciando...");
      delay(200);
      ESP.restart();
    }
  }

  // Botao BOOT segurado 3 s: apaga Wi-Fi salvo e reabre o portal
  if (digitalRead(PIN_BOTAO) == LOW) {
    if (!botaoDesde) botaoDesde = millis() | 1;
    if (millis() - botaoDesde > 3000) {
      Serial.println("[WiFi] Apagando credenciais e reiniciando...");
      WiFi.disconnect(true, true);
      delay(300);
      ESP.restart();
    }
  } else botaoDesde = 0;

  // LED: rapido = sem Wi-Fi | aceso fixo = alerta vermelho | pulso curto = OK
  uint8_t ev;
  xSemaphoreTake(g_mutex, portMAX_DELAY);
  ev = g_ultima.evento;
  xSemaphoreGive(g_mutex);
  uint32_t agora = millis();
  if (g_otaAtivo)              digitalWrite(PIN_LED, (agora / 100) % 2);
  else if (!online)            digitalWrite(PIN_LED, (agora / 250) % 2);
  else if (ehVermelho(ev))     digitalWrite(PIN_LED, HIGH);
  else                         digitalWrite(PIN_LED, agora % 3000 < 80);

  vTaskDelay(pdMS_TO_TICKS(10));
}

#endif  // !ENSAIO_ENERGIA
