#include "persist.h"
#include <Preferences.h>

static const char NS[] = "estado";
static const char CHAVE[] = "phm";
static const uint32_t MAGIC = 0xCF20E57A;

static uint32_t soma(const Snapshot &s) {            // FNV-1a sobre tudo menos o campo crc
  const uint8_t *p = (const uint8_t *)&s;
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < offsetof(Snapshot, crc); i++) { h ^= p[i]; h *= 16777619u; }
  return h;
}

bool persistLer(Snapshot &s) {
  Preferences p;
  if (!p.begin(NS, true)) return false;
  size_t n = p.getBytesLength(CHAVE) == sizeof(Snapshot) ? p.getBytes(CHAVE, &s, sizeof(Snapshot)) : 0;
  p.end();
  return n == sizeof(Snapshot) && s.magic == MAGIC && s.tamanho == sizeof(Snapshot) && s.crc == soma(s);
}

void persistGravar(Snapshot &s) {
  s.magic = MAGIC;
  s.tamanho = sizeof(Snapshot);
  s.crc = soma(s);
  Preferences p;
  if (!p.begin(NS, false)) return;
  p.putBytes(CHAVE, &s, sizeof(Snapshot));
  p.end();
}

void persistApagar() {
  Preferences p;
  if (p.begin(NS, false)) { p.clear(); p.end(); }
}
