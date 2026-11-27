#pragma once
#include "phm.h"

// Retrato do estado salvo na flash (NVS) para continuar apos um reinicio.
struct Snapshot {
  uint32_t  magic;
  uint16_t  tamanho;          // sizeof(Snapshot): descarta retratos de outra versao do firmware
  uint32_t  epoch;            // hora (NTP) do retrato
  EstadoPHM phm;
  uint8_t   evAnt;            // ultimo evento ja avisado (evita repetir alerta apos reiniciar)
  uint32_t  idadeVermelhoMs;  // ha quanto tempo saiu o ultimo alerta vermelho
  uint32_t  epochUltimaLuz;   // ultima vez que o LDR viu luz (0 = nunca)
  uint32_t  crc;
};

bool persistLer(Snapshot &s);
void persistGravar(Snapshot &s);
void persistApagar();
