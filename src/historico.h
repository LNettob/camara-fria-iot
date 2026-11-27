#pragma once
#include <functional>
#include <Arduino.h>

// Historico recente na RAM (ultimas ~12 h) para o grafico da pagina web.
// Nao depende da flash: a pagina recarrega o grafico na hora.
void histInit();
void histAdd(uint32_t epoch, float t1, float t2, bool porta);
// Entrega "epoch,t1,t2,porta" (uma linha por leitura) a partir de "desde"
void histLer(uint32_t desde, const std::function<void(const char *dados, size_t n)> &saida);
