#pragma once
#include <Arduino.h>

// Copie este arquivo para secrets.h e preencha. O secrets.h nao vai pro git.
// Campo vazio desativa o servico correspondente.

// Acesso local
#define OTA_PASSWORD ""              // mesma senha do --auth no platformio.ini
#define WEB_USER     "admin"
#define WEB_PASS     ""
#define WIFI_AP_PASS ""              // portal de configuracao, minimo 8 caracteres

// Broker MQTT
constexpr char     MQTT_BROKER_HOST[] = "broker.emqx.io";
constexpr uint16_t MQTT_BROKER_PORT   = 1883;
constexpr char     MQTT_USER[]        = "";
constexpr char     MQTT_PASS[]        = "";
// broker publico: use um prefixo unico pra nao misturar com outros usuarios
constexpr char     MQTT_TOPIC_BASE[]  = "seu/prefixo/camara01";

// ThingSpeak (dispositivo MQTT em ThingSpeak > Devices > MQTT)
constexpr char     TS_HOST[]       = "mqtt3.thingspeak.com";
constexpr uint16_t TS_PORT         = 1883;
constexpr char     TS_CLIENT_ID[]  = "";
constexpr char     TS_USER[]       = "";
constexpr char     TS_PASS[]       = "";
constexpr char     TS_CHANNEL_ID[] = "";

// Google Sheets (ver docs/apps_script.gs)
constexpr char SHEETS_URL[]   = "";   // URL do Web App, termina em /exec
constexpr char SHEETS_TOKEN[] = "";   // igual ao TOKEN do script

// Telegram
constexpr char TG_TOKEN[]   = "";     // token do BotFather
constexpr char TG_CHAT_ID[] = "";
