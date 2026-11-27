// Sensores: TCA9548A (multiplexador I2C) + SHT40 (ou SHT3x) + LDR
//
// No boot o firmware varre os 8 canais do TCA9548A procurando sensores
// em 0x44 e 0x45 e identifica o modelo pelo proprio protocolo:
//    SHT4x (SHT40/41/45): comando de 1 byte (0xFD mede, 0x89 le a serie)
//    SHT3x (SHT30/31/35): comando de 2 bytes (0x2400 mede, 0xF32D le o status)
// Driver proprio, com CRC e novas tentativas, para tolerar barramento ruidoso.
#include "sensores.h"
#include <Wire.h>

enum Tipo : uint8_t { TIPO_NENHUM = 0, TIPO_SHT4X, TIPO_SHT3X, TIPO_DESCONHECIDO };

struct Slot {
  int8_t   canal;      // 0-7 = canal do TCA, CANAL_DIRETO = sem mux, -1 = vazio
  uint8_t  addr;
  uint8_t  tipo;
  bool     presente;
  uint32_t serie;
};

static const int8_t CANAL_DIRETO = 8;
static Slot slot[N_SENSORES];
static bool muxOk = false;

// Baixo nivel
static uint8_t crc8(const uint8_t *d, uint8_t n) {           // CRC da Sensirion: poli 0x31, inicio 0xFF
  uint8_t c = 0xFF;
  for (uint8_t i = 0; i < n; i++) {
    c ^= d[i];
    for (uint8_t b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1);
  }
  return c;
}

// Destrava o barramento se algum escravo ficou segurando SDA em nivel baixo
static void liberarBarramento() {
  pinMode(PIN_SDA, INPUT_PULLUP);
  pinMode(PIN_SCL, INPUT_PULLUP);
  delayMicroseconds(20);
  if (digitalRead(PIN_SDA) == HIGH) return;
  pinMode(PIN_SCL, OUTPUT_OPEN_DRAIN);
  for (uint8_t i = 0; i < 9 && digitalRead(PIN_SDA) == LOW; i++) {
    digitalWrite(PIN_SCL, LOW);  delayMicroseconds(10);
    digitalWrite(PIN_SCL, HIGH); delayMicroseconds(10);
  }
  pinMode(PIN_SCL, INPUT_PULLUP);
}

static void barramentoInit() {
  Wire.end();
  liberarBarramento();
  Wire.begin(PIN_SDA, PIN_SCL, I2C_CLOCK_HZ);
  Wire.setTimeOut(100);
}

static bool responde(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

static bool escrever(uint8_t addr, const uint8_t *b, uint8_t n) {
  Wire.beginTransmission(addr);
  Wire.write(b, n);
  return Wire.endTransmission() == 0;
}

static bool ler(uint8_t addr, uint8_t *b, uint8_t n) {
  if (Wire.requestFrom(addr, n) != n) {
    while (Wire.available()) Wire.read();
    return false;
  }
  for (uint8_t i = 0; i < n; i++) b[i] = Wire.read();
  return true;
}

// Liga um canal do TCA (ou desliga todos, para CANAL_DIRETO / 0xFF)
static bool tcaSelecionar(int8_t canal) {
  if (!muxOk) return canal == CANAL_DIRETO;
  uint8_t mascara = (canal >= 0 && canal <= 7) ? (uint8_t)(1U << canal) : 0;
  for (uint8_t t = 0; t < 3; t++) {
    Wire.beginTransmission(TCA_ADDR);
    Wire.write(mascara);
    if (Wire.endTransmission() == 0) { delayMicroseconds(200); return true; }
    delay(2);
  }
  return false;
}
static void tcaDesligar() { if (muxOk) tcaSelecionar(-1); }

// Identificacao e medicao
static uint8_t identificar(uint8_t addr, uint32_t &serie) {
  uint8_t b[6];
  serie = 0;
  // SHT4x: soft reset (0x94) e leitura do numero de serie (0x89)
  for (uint8_t t = 0; t < 2; t++) {
    const uint8_t rst = 0x94, cmd = 0x89;
    escrever(addr, &rst, 1);
    delay(2);
    if (escrever(addr, &cmd, 1)) {
      delay(10);
      if (ler(addr, b, 6) && crc8(b, 2) == b[2] && crc8(b + 3, 2) == b[5]) {
        serie = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[3] << 8) | b[4];
        return TIPO_SHT4X;
      }
    }
    delay(5);
  }
  // SHT3x: soft reset (0x30A2) e leitura do status (0xF32D)
  for (uint8_t t = 0; t < 2; t++) {
    const uint8_t rst[2] = {0x30, 0xA2}, st[2] = {0xF3, 0x2D};
    escrever(addr, rst, 2);
    delay(2);
    if (escrever(addr, st, 2)) {
      delay(2);
      if (ler(addr, b, 3) && crc8(b, 2) == b[2]) return TIPO_SHT3X;
    }
    delay(5);
  }
  return TIPO_DESCONHECIDO;
}

static bool medir(const Slot &s, float &t, float &u) {
  uint8_t b[6];
  if (s.tipo == TIPO_SHT3X) {
    const uint8_t cmd[2] = {0x24, 0x00};                 // alta repetibilidade, sem clock stretching
    if (!escrever(s.addr, cmd, 2)) return false;
    delay(16);
  } else {
    const uint8_t cmd = 0xFD;                            // SHT4x alta precisao
    if (!escrever(s.addr, &cmd, 1)) return false;
    delay(10);
  }
  if (!ler(s.addr, b, 6)) return false;
  if (crc8(b, 2) != b[2] || crc8(b + 3, 2) != b[5]) return false;
  float rt = (float)(((uint16_t)b[0] << 8) | b[1]);
  float rh = (float)(((uint16_t)b[3] << 8) | b[4]);
  t = -45.0f + 175.0f * rt / 65535.0f;
  u = (s.tipo == TIPO_SHT3X) ? 100.0f * rh / 65535.0f : -6.0f + 125.0f * rh / 65535.0f;
  return true;
}

// Varredura e alocacao dos sensores (S1, S2...)
static bool enderecoEmUso(int8_t canal, uint8_t addr, uint8_t exceto) {
  for (uint8_t j = 0; j < N_SENSORES; j++)
    if (j != exceto && slot[j].canal == canal && slot[j].addr == addr && slot[j].tipo != TIPO_NENHUM) return true;
  return false;
}

static bool canalEmUso(int8_t canal, uint8_t exceto) {
  if (canal == CANAL_DIRETO) return false;          // direto: o que conta e o endereco
  for (uint8_t j = 0; j < N_SENSORES; j++)
    if (j != exceto && slot[j].canal == canal) return true;
  return false;
}

// Procura um sensor no canal dado e, se achar, grava no slot i
static bool configurarSlot(uint8_t i, int8_t canal) {
  slot[i].presente = false;
  if (!tcaSelecionar(canal)) return false;
  bool ok = false;
  for (uint8_t addr : {(uint8_t)0x44, (uint8_t)0x45}) {
    if (enderecoEmUso(canal, addr, i) || !responde(addr)) continue;
    uint32_t serie;
    uint8_t tipo = identificar(addr, serie);
    if (tipo == TIPO_DESCONHECIDO) continue;
    slot[i] = {canal, addr, tipo, true, serie};
    ok = true;
    break;
  }
  tcaDesligar();
  return ok;
}

// Preenche os slots vazios com os canais ainda livres, do menor para o maior
static void varrer() {
  for (uint8_t i = 0; i < N_SENSORES; i++) {
    if (slot[i].presente || slot[i].canal >= 0) continue;     // ja tem canal: nao muda de lugar
    if (muxOk) {
      for (int8_t c = 0; c < 8 && !slot[i].presente; c++)
        if (!canalEmUso(c, i)) configurarSlot(i, c);
    }
    if (!slot[i].presente) configurarSlot(i, CANAL_DIRETO);   // sensor ligado direto, sem mux
  }
}

// API
bool muxPresente() { return muxOk; }
bool sensorPresente(uint8_t i) { return i < N_SENSORES && slot[i].presente; }
int8_t sensorCanal(uint8_t i) { return i < N_SENSORES ? slot[i].canal : -1; }
uint32_t sensorSerial(uint8_t i) { return i < N_SENSORES ? slot[i].serie : 0; }
const char *sensorTipo(uint8_t i) {
  if (i >= N_SENSORES) return "-";
  switch (slot[i].tipo) {
    case TIPO_SHT4X: return "SHT4x";
    case TIPO_SHT3X: return "SHT3x";
    default:         return "-";
  }
}

uint8_t sensoresInit() {
  barramentoInit();
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_LDR, ADC_11db);

  for (uint8_t i = 0; i < N_SENSORES; i++) slot[i] = {-1, 0, TIPO_NENHUM, false, 0};
  muxOk = responde(TCA_ADDR) || (delay(5), responde(TCA_ADDR));

  if (TCA_VARREDURA_AUTO || !muxOk) {
    varrer();
  } else {
    for (uint8_t i = 0; i < N_SENSORES; i++) {
      if (!configurarSlot(i, TCA_CANAL[i])) slot[i].canal = TCA_CANAL[i];   // canal fixo, mesmo sem resposta
    }
  }
  uint8_t n = 0;
  for (uint8_t i = 0; i < N_SENSORES; i++) if (slot[i].presente) n++;
  return n;
}

bool sensorReiniciar(uint8_t i) {
  if (i >= N_SENSORES) return false;
  bool muxAntes = muxOk;
  muxOk = responde(TCA_ADDR);
  if (!muxOk) {                                   // mux mudo: reinicia o barramento
    barramentoInit();
    muxOk = responde(TCA_ADDR);
  }
  if (muxOk != muxAntes) Serial.printf("[I2C] TCA9548A %s\n", muxOk ? "voltou a responder" : "parou de responder");
  if (slot[i].canal >= 0 && configurarSlot(i, slot[i].canal)) return true;
  if (TCA_VARREDURA_AUTO && slot[i].canal < 0) {  // nunca foi achado: procura em canais livres
    varrer();
    if (slot[i].presente)
      Serial.printf("[SHT40] %s encontrado no canal %d (%s)\n", SENSOR_NOME[i], slot[i].canal, sensorTipo(i));
  }
  return slot[i].presente;
}

bool lerSHT(uint8_t i, float &temp, float &umid) {
  if (i >= N_SENSORES || !slot[i].presente) return false;
  bool ok = false;
  float t = NAN, u = NAN;
  for (uint8_t tent = 0; tent < 3 && !ok; tent++) {
    if (tent) delay(20);
    if (!tcaSelecionar(slot[i].canal)) continue;
    ok = medir(slot[i], t, u);
  }
  tcaDesligar();
  if (!ok || isnan(t) || isnan(u) || t < -40.0f || t > 85.0f) return false;
  temp = t + OFFSET_T_C[i];
  umid = constrain(u + OFFSET_UR[i], 0.0f, 100.0f);
  return true;
}

int lerLDR() {
  uint32_t soma = 0;
  for (uint8_t i = 0; i < 8; i++) soma += analogRead(PIN_LDR);
  return (int)(soma / 8);
}

// Lista tudo que responde em cada canal (ajuda a achar fio trocado ou sensor de outro modelo)
static void listarEnderecos(Print &out) {
  uint8_t n = 0;
  for (uint8_t a = 0x08; a < 0x78; a++) {
    if (a >= 0x70) continue;                      // 0x70-0x77 sao enderecos possiveis do proprio TCA
    if (responde(a)) { out.printf(" 0x%02X", a); n++; }
  }
  if (!n) out.print(" nada");
}

void sensoresDiagnostico(Print &out) {
  out.printf("[I2C] SDA=GPIO%u SCL=GPIO%u, %lu kHz\n", PIN_SDA, PIN_SCL, (unsigned long)(I2C_CLOCK_HZ / 1000));
  out.printf("[I2C] TCA9548A em 0x%02X: %s\n", TCA_ADDR, muxOk ? "OK" : "NAO RESPONDE");
  tcaDesligar();
  out.print("[I2C] barramento principal (sem canal):");
  listarEnderecos(out);
  out.println();
  if (!muxOk) {
    out.println("[I2C] Confira VIN=3V3, GND, SDA=21, SCL=22, A0-A2 em GND, RST em 3V3 e os pull-ups de 4,7k.");
  } else {
    for (int8_t c = 0; c < 8; c++) {
      if (!tcaSelecionar(c)) { out.printf("[I2C] canal %d: falha ao selecionar\n", c); continue; }
      out.printf("[I2C] canal %d:", c);
      listarEnderecos(out);
      for (uint8_t i = 0; i < N_SENSORES; i++)
        if (slot[i].canal == c && slot[i].presente) out.printf("  <- %s", SENSOR_NOME[i]);
      out.println();
    }
    tcaDesligar();
  }
  for (uint8_t i = 0; i < N_SENSORES; i++) {
    if (slot[i].presente)
      out.printf("[SHT40] %s: canal %d, endereco 0x%02X, %s, serie 0x%08lX\n", SENSOR_NOME[i], slot[i].canal,
                 slot[i].addr, sensorTipo(i), (unsigned long)slot[i].serie);
    else
      out.printf("[SHT40] %s: NAO encontrado\n", SENSOR_NOME[i]);
  }
  out.println("[I2C] Endereco 0x44/0x45 aparece no canal mas o sensor nao e usado? Ele responde ao endereco");
  out.println("      e falha nos comandos: confira pull-up do canal, mau contato e comprimento do cabo.");
}
