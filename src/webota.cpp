#include "webota.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ArduinoJson.h>
#include "config.h"
#include "state.h"
#include "sensores.h"
#include "registro.h"
#include "ajustes.h"
#include "persist.h"
#include "historico.h"
#include "nuvem.h"
#include <time.h>

static WebServer server(80);
static bool uploadAutorizado = false;

#include "pagina.h"

static bool autenticado() {
  if (server.authenticate(WEB_USER, WEB_PASS)) return true;
  server.requestAuthentication();
  return false;
}

static void handleRoot() {
  if (!autenticado()) return;
  server.send_P(200, "text/html; charset=utf-8", PAGINA);
}

// Grava o numero, ou null se nao existir (NAN)
template <typename T>
static void num(T &obj, const char *k, float x) {
  if (isnan(x) || isinf(x)) obj[k] = nullptr;
  else obj[k] = roundf(x * 1000.0f) / 1000.0f;
}

static void handleStatus() {
  if (!autenticado()) return;
  Telemetria t;
  xSemaphoreTake(g_mutex, portMAX_DELAY);
  t = g_ultima;
  xSemaphoreGive(g_mutex);

  JsonDocument d;
  d["id"] = DEVICE_ID;
  d["fw"] = FW_VERSION;
  d["perfil"] = PERFIL_NOME;
  d["perfil_id"] = (int)g_perfilId;
  d["t_arme"] = T_ARME_FALHA_C;
  d["ensaio_desde"] = ajustesEnsaioDesde();
  d["tmin"] = T_MINIMA_C;
  d["tmax"] = T_LIMITE_C;
  d["mux"] = muxPresente();
  JsonArray ss = d["sensores"].to<JsonArray>();
  for (uint8_t i = 0; i < N_SENSORES; i++) {
    JsonObject o = ss.add<JsonObject>();
    char serie[12];
    snprintf(serie, sizeof(serie), "%08lX", (unsigned long)sensorSerial(i));
    o["nome"] = SENSOR_NOME[i];
    o["canal"] = sensorCanal(i);
    o["tipo"] = sensorTipo(i);
    o["serie"] = serie;
    o["ok"] = t.ok[i];
    num(o, "t", t.tf[i]);
    num(o, "u", t.u[i]);
  }
  if (t.sensorRef >= 0) d["sensor_ref"] = t.sensorRef + 1;
  else                  d["sensor_ref"] = 0;
  num(d, "temp", t.temperaturaFiltrada);
  num(d, "umid", t.umidade);
  num(d, "dT", t.dT);
  num(d, "vel", t.velocidade);
  num(d, "rul", t.rul);
  num(d, "rul_modelo", t.rulModelo);
  num(d, "vel_ur", t.velUmid);
  num(d, "t15", t.tLin1);
  num(d, "t30", t.tLin2);
  num(d, "t_quente", t.tQuente);
  num(d, "v_quente", t.vQuente);
  num(d, "t_norm", t.tNorm);
  d["alvo_norm"] = T_LIMITE_C - T_HIST_C;
  d["ldr"] = t.ldr;
  d["porta"] = t.portaAberta;
  d["luz_recente"] = t.luzRecente;
  d["gradiente"] = t.gradienteAlto;
  d["amostra_s"] = t.uptime_s;
  d["amostra_ep"] = t.epoch;
  d["conforme"] = t.conforme;
  d["evento"] = t.evento;
  d["evento_nome"] = eventoNome(t.evento);
  d["sensor_ok"] = (bool)g_sensorOk;
  d["ip"] = WiFi.localIP().toString();
  d["rssi"] = WiFi.RSSI();
  d["uptime"] = millis() / 1000;
  d["heap"] = ESP.getFreeHeap();
  JsonObject c = d["cfg"].to<JsonObject>();
  c["v_min"] = V_AQUEC_MIN_C_MIN;
  c["rul_alerta"] = RUL_ALERTA_MIN;
  c["ldr_on"] = (int)g_ldrOn;
  c["ldr_off"] = (int)g_ldrOff;
  c["ldr_on_padrao"] = LDR_LIMIAR_LUZ_ON;
  c["ldr_off_padrao"] = LDR_LIMIAR_LUZ_OFF;
  c["porta_max_s"] = PORTA_ABERTA_MAX_S;
  c["janela_min"] = SLOPE_JANELA_MIN;
  c["h1"] = HORIZONTE_1_MIN;
  c["h2"] = HORIZONTE_2_MIN;
  c["t_norm_max"] = T_NORM_MAX_MIN;
  c["intervalo_s"] = INTERVALO_LEITURA_S;
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

static void handleRegistro() {
  if (!autenticado()) return;
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.sendHeader("Content-Disposition", "attachment; filename=\"registro_" DEVICE_ID ".csv\"");
  server.send(200, "text/csv; charset=utf-8", "");
  registroLer([](const char *dados, size_t n) { server.sendContent(dados, n); });
  server.sendContent("");
}

// LDR ao vivo (a pagina consulta a cada 1 s durante a calibracao)
static void handleLdr() {
  if (!autenticado()) return;
  char b[96];
  snprintf(b, sizeof(b), "{\"ldr\":%u,\"luz\":%s,\"on\":%d,\"off\":%d}", (unsigned)g_ldrAgora,
           g_luzAgora ? "true" : "false", (int)g_ldrOn, (int)g_ldrOff);
  server.send(200, "application/json", b);
}

// Salva novos limiares: POST /ldr com on=...&off=...  (ou padrao=1)
static void handleLdrSalvar() {
  if (!autenticado()) return;
  if (server.arg("padrao") == "1") {
    ajustesPadraoLdr();
  } else if (!ajustesSalvarLdr(server.arg("on").toInt(), server.arg("off").toInt())) {
    server.send(400, "text/plain; charset=utf-8", "Valores invalidos: use 0 a 4095 e 'escuro' menor que 'luz'.");
    return;
  }
  Serial.printf("[LDR] novos limiares: luz acima de %d, escuro abaixo de %d\n", g_ldrOn, g_ldrOff);
  handleLdr();
}

// Zera os dados e comeca um novo ensaio: POST /zerar (planilha=1 arquiva a aba do Sheets)
static void handleZerar() {
  if (!autenticado()) return;
  if (g_zerarPedido || g_reiniciar) { server.send(200, "text/plain; charset=utf-8", "Ja estou zerando."); return; }
  g_zerarPlanilha = server.arg("planilha") == "1";
  g_zerarPedido = true;                        // primeiro pausa os registros...
  registroApagar();                            // ...depois apaga a flash
  persistApagar();                             // e o estado salvo: o novo ensaio comeca do zero
  time_t agora = time(nullptr);
  ajustesMarcarNovoEnsaio(agora > 1700000000 ? (uint32_t)agora : 0);
  Serial.printf("[ENSAIO] Zerar pedido pela pagina (planilha: %s)\n", g_zerarPlanilha ? "arquivar" : "manter");
  server.send(200, "text/plain; charset=utf-8", "Zerando. O equipamento reinicia em alguns segundos.");
}

// Historico recente da RAM: GET /historico?desde=<epoch>
static void handleHistorico() {
  if (!autenticado()) return;
  uint32_t desde = (uint32_t)strtoul(server.arg("desde").c_str(), nullptr, 10);
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/csv; charset=utf-8", "epoch,t1,t2,porta\n");
  histLer(desde, [](const char *dados, size_t n) { server.sendContent(dados, n); });
  server.sendContent("");
}

// Perfil do produto: GET /perfil (atual + tabela) e POST /perfil (id, tmin, tmax, arme | padrao=1)
static void enviarPerfil() {
  JsonDocument d;
  d["id"] = (int)g_perfilId;
  d["nome"] = PERFIL_NOME;
  d["tmin"] = T_MINIMA_C;
  d["tmax"] = T_LIMITE_C;
  d["arme"] = T_ARME_FALHA_C;
  d["arme_padrao"] = T_ARME_PADRAO_C;
  JsonArray a = d["perfis"].to<JsonArray>();
  for (uint8_t i = 0; i < perfisQtd(); i++) {
    JsonObject o = a.add<JsonObject>();
    o["id"] = perfilNum(i).id;
    o["nome"] = perfilNum(i).nome;
    o["tmin"] = perfilNum(i).tmin;
    o["tmax"] = perfilNum(i).tmax;
  }
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

static void handlePerfil() {
  if (!autenticado()) return;
  enviarPerfil();
}

static void handlePerfilSalvar() {
  if (!autenticado()) return;
  String erro;
  if (server.arg("padrao") == "1") {
    ajustesPadraoPerfil();
  } else {
    auto f = [](const String &s) { return s.length() ? s.toFloat() : NAN; };
    erro = ajustesSalvarPerfil((uint8_t)server.arg("id").toInt(), f(server.arg("tmin")), f(server.arg("tmax")),
                               f(server.arg("arme")));
  }
  if (erro.length()) { server.send(400, "text/plain; charset=utf-8", erro); return; }
  char m[200];
  snprintf(m, sizeof(m), "[%s] Perfil alterado pela página: %s, faixa %.1f a %.1f °C%s", DEVICE_ID, PERFIL_NOME,
           T_MINIMA_C, T_LIMITE_C, T_ARME_FALHA_C > -99 ? "" : " (bloqueio do ciclo normal desativado)");
  nuvemEnfileirarAlerta(m);
  Serial.println(m);
  enviarPerfil();
}

static void handleUpdateFim() {
  if (!autenticado()) return;
  bool ok = !Update.hasError();
  server.sendHeader("Connection", "close");
  server.send(200, "text/plain; charset=utf-8",
              ok ? "Firmware atualizado. Reiniciando..." : "FALHA na atualizacao.");
  delay(500);
  if (ok) ESP.restart();
  g_otaAtivo = false;
}

static void handleUpdateUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    uploadAutorizado = server.authenticate(WEB_USER, WEB_PASS);
    if (!uploadAutorizado) return;
    g_otaAtivo = true;
    Serial.printf("[WEB-OTA] Recebendo %s\n", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (uploadAutorizado && Update.write(up.buf, up.currentSize) != up.currentSize)
      Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_END) {
    if (uploadAutorizado) {
      if (Update.end(true)) Serial.printf("[WEB-OTA] OK, %u bytes\n", (unsigned)up.totalSize);
      else Update.printError(Serial);
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    g_otaAtivo = false;
  }
}

void webBegin() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/registro.csv", HTTP_GET, handleRegistro);
  server.on("/ldr", HTTP_GET, handleLdr);
  server.on("/ldr", HTTP_POST, handleLdrSalvar);
  server.on("/zerar", HTTP_POST, handleZerar);
  server.on("/historico", HTTP_GET, handleHistorico);
  server.on("/perfil", HTTP_GET, handlePerfil);
  server.on("/perfil", HTTP_POST, handlePerfilSalvar);
  server.on("/update", HTTP_POST, handleUpdateFim, handleUpdateUpload);
  server.begin();
}

void webLoop() { server.handleClient(); }
