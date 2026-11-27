#pragma once
#include <functional>
#include "state.h"

// Copia de seguranca dos registros na flash interna (SPIFFS), em CSV.
// Mantem dois arquivos (atual + anterior) e descarta o mais antigo ao encher.
bool registroInit();
void registroGravar(const Telemetria &t);
void registroApagar();                       // apaga os dois arquivos (novo ensaio)
// Entrega o CSV completo (cabecalho + anterior + atual) em pedacos
void registroLer(const std::function<void(const char *dados, size_t n)> &saida);
