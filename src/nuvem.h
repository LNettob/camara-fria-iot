#pragma once
#include "state.h"

void nuvemInit();                                        // cria filas e a tarefa de rede
void nuvemEnfileirarTelemetria(const Telemetria &t);     // nao bloqueia
void nuvemEnfileirarAlerta(const char *texto);           // nao bloqueia
