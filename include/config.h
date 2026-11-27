#pragma once
#include <Arduino.h>

// Configuracoes gerais - camara fria IoT
// ESP32 + 2x SHT40 (via TCA9548A) + LDR

#define FW_VERSION "2.0.0"
#define DEVICE_ID  "camara01"
#define HOSTNAME   "camara-fria"      // acessivel em http://camara-fria.local

// Acesso local (OTA e pagina web)
// As senhas (OTA_PASSWORD, WEB_USER, WEB_PASS, WIFI_AP_PASS) ficam no secrets.h
#include "secrets.h"

// Wi-Fi (provisionamento via portal cativo)
// Sem rede salva, o ESP32 cria o AP abaixo; conecte pelo celular e escolha a rede.
#define WIFI_AP_NAME "CamaraFria-Setup"
constexpr uint32_t WIFI_PORTAL_TIMEOUT_S  = 180;     // tempo do portal aberto
constexpr uint32_t WIFI_OFFLINE_RESTART_S = 1800;    // reinicia se ficar offline por este tempo

// Pinos
constexpr uint8_t PIN_SDA   = 21;   // I2C -> TCA9548A (pull-up 4,7k no barramento principal)
constexpr uint8_t PIN_SCL   = 22;
constexpr uint8_t PIN_LDR   = 34;   // ADC1_CH6 (LDR + 10k em divisor, 3V3-LDR-pino-10k-GND)
constexpr uint8_t PIN_LED   = 2;    // LED de status onboard
constexpr uint8_t PIN_BOTAO = 0;    // BOOT: segurar 3 s apaga o Wi-Fi salvo

// Sensores SHT40 atras do multiplexador TCA9548A
// Os dois SHT40 tem o mesmo endereco I2C (0x44); o TCA9548A liga um canal por vez.
constexpr uint8_t TCA_ADDR   = 0x70;                 // A0=A1=A2=GND
constexpr uint8_t N_SENSORES = 2;
// true: varre os 8 canais do TCA9548A no boot e usa os sensores na ordem em que forem achados
//       (o de menor canal vira S1). false: usa exatamente os canais de TCA_CANAL.
constexpr bool    TCA_VARREDURA_AUTO          = true;
constexpr uint8_t TCA_CANAL[N_SENSORES]       = {0, 1};          // so vale com TCA_VARREDURA_AUTO = false
constexpr uint32_t I2C_CLOCK_HZ               = 50000;           // 50 kHz: mais tolerante a fio longo / pull-up fraco
constexpr char    SENSOR_NOME[N_SENSORES][8]  = {"S1", "S2"};    // rotulos usados nos alertas
// Correcao de calibracao por sensor (RDC 275/2002: registre a afericao contra um termometro padrao)
constexpr float   OFFSET_T_C[N_SENSORES]      = {0.0f, 0.0f};    // somado a temperatura lida
constexpr float   OFFSET_UR[N_SENSORES]       = {0.0f, 0.0f};    // somado a umidade lida
// Diferenca entre os sensores (zona quente / ma circulacao de ar)
constexpr float    DIF_T_MAX_C     = 3.0f;           // acima disso por DIF_PERSIST_MIN => aviso
constexpr uint32_t DIF_PERSIST_MIN = 10;

// Produto armazenado (Portaria CVS 5/2013)
#define PERFIL_PERSONALIZADO 0
#define PERFIL_CARNES        1   // -2 a +4 C
#define PERFIL_PESCADOS      2   // -2 a +2 C
#define PERFIL_LATICINIOS    3   // +1 a +7 C
#define PERFIL_FRIOS         4   // +1 a +4 C
#define PERFIL_CONGELADOS    5   // <= -18 C
#define PERFIL_HORTIFRUTI    6   // +1 a +10 C

#define PERFIL_PRODUTO PERFIL_CARNES            // <<< escolha aqui

#if PERFIL_PRODUTO == PERFIL_CARNES
  #define PERFIL_NOME_PADRAO "Carnes frescas e miudezas"
  constexpr float T_MINIMA_PADRAO_C = -2.0f, T_LIMITE_PADRAO_C = 4.0f;
#elif PERFIL_PRODUTO == PERFIL_PESCADOS
  #define PERFIL_NOME_PADRAO "Pescados e frutos do mar"
  constexpr float T_MINIMA_PADRAO_C = -2.0f, T_LIMITE_PADRAO_C = 2.0f;
#elif PERFIL_PRODUTO == PERFIL_LATICINIOS
  #define PERFIL_NOME_PADRAO "Leite e derivados"
  constexpr float T_MINIMA_PADRAO_C = 1.0f, T_LIMITE_PADRAO_C = 7.0f;
#elif PERFIL_PRODUTO == PERFIL_FRIOS
  #define PERFIL_NOME_PADRAO "Frios e embutidos fatiados"
  constexpr float T_MINIMA_PADRAO_C = 1.0f, T_LIMITE_PADRAO_C = 4.0f;
#elif PERFIL_PRODUTO == PERFIL_CONGELADOS
  #define PERFIL_NOME_PADRAO "Congelados"
  constexpr float T_MINIMA_PADRAO_C = -40.0f, T_LIMITE_PADRAO_C = -18.0f;
#elif PERFIL_PRODUTO == PERFIL_HORTIFRUTI
  #define PERFIL_NOME_PADRAO "Frutas, verduras e legumes"
  constexpr float T_MINIMA_PADRAO_C = 1.0f, T_LIMITE_PADRAO_C = 10.0f;
#else
  #define PERFIL_NOME_PADRAO "Personalizado"
  constexpr float T_MINIMA_PADRAO_C = 0.0f, T_LIMITE_PADRAO_C = 8.0f;   // defina os seus limites
#endif
// T_LIMITE = limite critico usado no RUL (eq. 3). T_MINIMA so entra na coluna "conforme".
// Estes sao so os valores iniciais: o perfil pode ser trocado pela pagina web
// (quadro "Perfil do produto") e fica salvo no ESP32.
constexpr uint8_t PERFIL_PADRAO_ID = PERFIL_PRODUTO;

// Amostragem
constexpr uint32_t INTERVALO_LEITURA_S = 30;    // leitura dos SHT40
constexpr uint32_t INTERVALO_LDR_MS    = 500;   // leitura do LDR
constexpr uint32_t AMOSTRA_MIN_GAP_MS  = 5000;  // amostra extra quando a porta muda de estado (no minimo a cada 5 s)
constexpr float    EMA_ALPHA           = 0.3f;  // filtro de media movel exponencial
// Janelas definidas em MINUTOS (o numero de amostras e calculado sozinho)
constexpr uint32_t SLOPE_JANELA_MIN    = 5;     // janela da regressao que estima a velocidade de aquecimento
constexpr uint32_t PERSIST_MIN         = 5;     // tempo minimo de aquecimento continuo no escuro p/ acusar falha
constexpr uint8_t  SLOPE_N             = (SLOPE_JANELA_MIN * 60) / INTERVALO_LEITURA_S;
constexpr uint16_t PERSIST_N           = (PERSIST_MIN * 60) / INTERVALO_LEITURA_S;
constexpr uint16_t DIF_PERSIST_N       = (DIF_PERSIST_MIN * 60) / INTERVALO_LEITURA_S;
static_assert(SLOPE_N >= 3, "SLOPE_JANELA_MIN muito pequena para o INTERVALO_LEITURA_S");

// Registro "por alteracao"
// Grava no Sheets e na flash a cada N leituras OU quando algo muda:
// evento, estado da porta ou temperatura variando mais que DELTA_T_REGISTRO_C.
constexpr uint8_t  SHEETS_CADA_N       = 2;
constexpr float    DELTA_T_REGISTRO_C  = 0.5f;

// LDR / deteccao de porta
// Leitura ADC 12 bits (0-4095). Mais luz => valor maior. AJUSTE NA BANCADA.
constexpr int      LDR_LIMIAR_LUZ_ON  = 1500;   // acima disso: luz presente
constexpr int      LDR_LIMIAR_LUZ_OFF = 1000;   // abaixo disso: escuro (histerese)
// Apos a luz sumir, o aquecimento residual ainda e atribuido a porta por este tempo.
// Deve ser >= janela de calculo da inclinacao.
constexpr uint32_t LUZ_JANELA_S       = SLOPE_JANELA_MIN * 60 + 120;
constexpr uint32_t PORTA_ABERTA_MAX_S = 300;    // porta aberta por mais que isso => alerta

// Algoritmo preditivo (PHM)
constexpr float    T_HIST_C            = 0.5f;   // histerese para sair de "limite excedido"
constexpr float    V_AQUEC_MIN_C_MIN   = 0.03f;  // inclinacao minima p/ considerar aquecimento (C/min)
constexpr float    V_RESFR_MIN_C_MIN   = 0.02f;  // resfriando mais rapido que isso => compressor voltou
constexpr float    RUL_ALERTA_MIN      = 30.0f;  // alerta vermelho quando RUL <= este valor (min)
// Com 2 sensores: false = basta UM sensor aquecendo no escuro (mais sensivel, nao perde falha);
//                 true  = exige TODOS aquecendo (menos alarmes falsos; nao use se um sensor
//                         estiver dentro de produto/massa termica, pois ele reage devagar).
constexpr bool     FALHA_EXIGE_TODOS   = false;
// Ciclo normal do termostato: o compressor desliga sozinho e a camara aquece um pouco no escuro.
// Para nao confundir isso com falha, so conta aquecimento acima desta temperatura
// (use o pico do ciclo normal + ~0,3 C, medido no passo 10.2 do guia). -100 = desativado.
constexpr float    T_ARME_PADRAO_C     = -3.5f;
// true: com a porta aberta ha pouco, passar do limite continua sendo alerta de porta (amarelo);
//       vira CRITICO se persistir depois de LUZ_JANELA_S ou se a porta ficar aberta demais.
constexpr bool     LIMITE_TOLERA_PORTA = true;
// Umidade na fusao: subida rapida de UR junto com aquecimento sugere entrada de ar externo
constexpr float    UR_SALTO_PCT_MIN    = 1.5f;   // %UR/min
// Tempo para normalizar: com a temperatura acima do limite e o compressor resfriando,
// estima quando ela volta abaixo de (T_LIMITE_C - T_HIST_C), ponto em que o alarme encerra.
constexpr float    T_NORM_MAX_MIN      = 240.0f; // acima disso a previsao e mostrada como "mais de 4 h"
// Previsao de temperatura publicada no MQTT (horizontes em minutos)
constexpr float    HORIZONTE_1_MIN     = 15.0f;
constexpr float    HORIZONTE_2_MIN     = 30.0f;
// Modelo termico de 1a ordem (eq. 1) com o compressor desligado: identifique tau no ensaio
constexpr float    MODELO_TAU_MIN      = 90.0f;  // constante de tempo tau (min)
constexpr float    MODELO_T_AMB_C      = 25.0f;  // temperatura ambiente externa (C)
constexpr uint32_t ALERTA_REPETICAO_S  = 900;    // reenvia alerta vermelho enquanto persistir
constexpr bool     NOTIFICAR_AMARELO   = true;   // envia alerta amarelo (porta) ao Telegram

// Continuidade apos reinicio
// O estado do PHM (filtros, janela de velocidade, persistencia, alarmes) e salvo
// na flash a cada N leituras. Se o ESP32 reiniciar (queda de rede, ruido do
// compressor), ele retoma de onde parou quando o relogio (NTP) volta.
constexpr uint8_t  ESTADO_SALVAR_CADA_N   = 2;                       // 2 x 30 s = a cada 1 min
constexpr uint32_t ESTADO_RESTAURAR_MAX_S = SLOPE_JANELA_MIN * 60;   // parado ate isto: retoma tudo
constexpr uint32_t ESTADO_ALARMES_MAX_S   = 3600;                    // ate isto: retoma so os alarmes
constexpr uint32_t ESTADO_ESPERA_NTP_S    = 60;                      // espera o relogio no boot

// Sensor
constexpr uint8_t  SENSOR_FALHAS_ALERTA = 3;     // leituras seguidas com erro => alerta

// Nuvem
constexpr uint32_t MQTT_RETRY_MS   = 10000;
constexpr uint32_t TS_MIN_MS       = 15500;      // ThingSpeak gratuito aceita 1 mensagem a cada 15 s
constexpr uint8_t  SHEETS_MAX_TENT = 20;
constexpr uint8_t  TG_MAX_TENT     = 8;
constexpr uint16_t TELEM_QUEUE_LEN = 180;        // fila offline do Sheets (~3 h a 1 registro/min)
#define TZ_INFO "<-03>3"                          // America/Sao_Paulo
#define NTP_1   "pool.ntp.org"
#define NTP_2   "time.google.com"

// Registro local na flash (SPIFFS)
// Copia de seguranca dos registros, baixavel em http://camara-fria.local/registro.csv
constexpr uint32_t REG_MAX_BYTES = 40000;        // por arquivo (sao mantidos 2: atual + anterior)

// Ensaio de consumo (Etapa G) - so vale no ambiente [env:energia]
constexpr uint32_t ENERGIA_SLEEP_S     = 30;     // tempo em deep sleep entre leituras
constexpr bool     ENERGIA_TRANSMITIR  = true;   // true: liga Wi-Fi e publica via MQTT a cada ciclo
constexpr uint32_t ENERGIA_WIFI_MAX_MS = 10000;  // desiste do Wi-Fi apos este tempo
