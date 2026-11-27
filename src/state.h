#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"

enum Evento : uint8_t {
  EV_NORMAL = 0,
  EV_PORTA_ABERTA = 1,        // Alerta amarelo
  EV_PORTA_ABERTA_LONGA = 2,  // Porta aberta por tempo excessivo
  EV_FALHA_COMPRESSOR = 3,    // Alerta vermelho (com RUL)
  EV_LIMITE_EXCEDIDO = 4,     // Backup reativo: T >= T_LIMITE
  EV_FALHA_SENSOR = 5         // nenhum SHT40 respondeu
};

inline const char* eventoNome(uint8_t e) {
  switch (e) {
    case EV_NORMAL:             return "NORMAL";
    case EV_PORTA_ABERTA:       return "ALERTA_AMARELO_PORTA_ABERTA";
    case EV_PORTA_ABERTA_LONGA: return "PORTA_ABERTA_LONGA";
    case EV_FALHA_COMPRESSOR:   return "ALERTA_VERMELHO_FALHA_COMPRESSOR";
    case EV_LIMITE_EXCEDIDO:    return "CRITICO_LIMITE_EXCEDIDO";
    case EV_FALHA_SENSOR:       return "FALHA_SENSOR";
    default:                    return "DESCONHECIDO";
  }
}

// Leitura bruta: tarefa de leitura -> tarefa do PHM
struct Amostra {
  uint32_t ms;                  // millis() da amostra
  float    t[N_SENSORES];       // C (ja com OFFSET_T_C)
  float    u[N_SENSORES];       // %UR (ja com OFFSET_UR)
  bool     ok[N_SENSORES];
  uint16_t ldr;                 // ADC 0-4095
  bool     luz;                 // luz presente agora (porta aberta)
  bool     luzRecente;          // luz agora ou nos ultimos LUZ_JANELA_S
  bool     portaLonga;          // luz ha mais de PORTA_ABERTA_MAX_S
};

// Resultado completo: tarefa do PHM -> tarefa de nuvem / pagina web / flash
// Valores indisponiveis ficam em NAN (viram null no JSON e celula vazia na planilha).
struct Telemetria {
  uint32_t epoch;               // 0 se o NTP ainda nao sincronizou
  uint32_t ms;
  uint32_t uptime_s;
  float t[N_SENSORES];          // temperatura bruta por sensor
  float tf[N_SENSORES];         // temperatura filtrada por sensor
  float u[N_SENSORES];          // umidade por sensor
  bool  ok[N_SENSORES];
  int8_t sensorRef;             // indice do sensor de referencia (pior caso); -1 = nenhum
  float temperatura;            // bruta do sensor de referencia
  float temperaturaFiltrada;    // filtrada do sensor de referencia (usada no RUL)
  float umidade;                // media dos sensores validos
  float dT;                     // diferenca entre o sensor mais quente e o mais frio
  float velocidade;             // C/min (eq. 2) do sensor de referencia
  float velUmid;                // %UR/min
  float rul;                    // min (eq. 3); < 0 = nao aplicavel
  float tLin1, tLin2;           // previsao linear (rampa) em +H1 / +H2 min
  float tMod1, tMod2;           // previsao do modelo de 1a ordem em +H1 / +H2 min
  float rulModelo;              // RUL pelo modelo de 1a ordem; < 0 = nao aplicavel
  float tQuente, vQuente;       // sensor mais quente: temperatura e velocidade
  float tNorm;                  // min para voltar abaixo de T_LIMITE_C - T_HIST_C; < 0 = nao aplicavel
  uint16_t ldr;
  bool portaAberta;
  bool luzRecente;              // luz agora ou ha pouco (entra na matriz de decisao)
  bool conforme;                // T_MINIMA_C <= T <= T_LIMITE_C em todos os sensores validos
  bool gradienteAlto;
  bool paraSheets;              // registrar (Sheets + flash)
  uint8_t evento;
};

struct Alerta {
  char texto[640];
};

// Estado compartilhado (definido em main.cpp)
extern Telemetria g_ultima;
extern SemaphoreHandle_t g_mutex;
extern volatile bool g_otaAtivo;   // true durante OTA: pausa tarefas de rede
extern volatile bool g_sensorOk;   // pelo menos um SHT40 respondendo
// LDR ao vivo e limiares (ajustaveis pela pagina, salvos na flash)
extern volatile uint16_t g_ldrAgora;
extern volatile bool     g_luzAgora;
extern volatile int      g_ldrOn, g_ldrOff;
// "Zerar dados e comecar novo ensaio" pedido pela pagina
extern volatile bool g_zerarPedido;      // pausa registros e avisa a tarefa de nuvem
extern volatile bool g_zerarPlanilha;    // tambem arquiva a aba do Google Sheets
extern volatile bool g_reiniciar;
// Perfil do produto em uso (padrao do config.h ou o salvo pela pagina web)
extern volatile float   g_tMin, g_tLim, g_tArme;
extern volatile uint8_t g_perfilId;
extern char             g_perfilNome[40];
#define T_MINIMA_C     ((float)g_tMin)
#define T_LIMITE_C     ((float)g_tLim)
#define T_ARME_FALHA_C ((float)g_tArme)
#define PERFIL_NOME    ((const char *)g_perfilNome)
// Luz vista antes de um reinicio continua valendo para a fusao sensorial
extern volatile uint32_t g_epochUltimaLuz;   // ultima vez que o LDR viu luz (hora NTP)
extern volatile uint32_t g_luzRecenteAte;    // restaurado no boot: "luz recente" ate esta hora        // a tarefa de nuvem terminou: reinicia o ESP32
