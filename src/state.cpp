#include "state.h"

// Estado compartilhado entre as tarefas
Telemetria g_ultima = {};
SemaphoreHandle_t g_mutex = nullptr;
volatile bool g_otaAtivo = false;
volatile bool g_sensorOk = false;
volatile uint16_t g_ldrAgora = 0;
volatile bool     g_luzAgora = false;
volatile int      g_ldrOn  = LDR_LIMIAR_LUZ_ON;
volatile int      g_ldrOff = LDR_LIMIAR_LUZ_OFF;
volatile bool g_zerarPedido = false;
volatile bool g_zerarPlanilha = false;
volatile bool g_reiniciar = false;
volatile float   g_tMin  = T_MINIMA_PADRAO_C;
volatile float   g_tLim  = T_LIMITE_PADRAO_C;
volatile float   g_tArme = T_ARME_PADRAO_C;
volatile uint8_t g_perfilId = PERFIL_PADRAO_ID;
char             g_perfilNome[40] = PERFIL_NOME_PADRAO;
volatile uint32_t g_epochUltimaLuz = 0;
volatile uint32_t g_luzRecenteAte = 0;
