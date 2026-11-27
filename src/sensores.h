#pragma once
#include <Arduino.h>
#include "config.h"

// Inicia I2C e ADC, varre o TCA9548A e identifica os sensores. Retorna quantos responderam.
uint8_t     sensoresInit();
bool        muxPresente();                       // TCA9548A respondeu em TCA_ADDR
bool        sensorPresente(uint8_t i);
int8_t      sensorCanal(uint8_t i);              // canal do TCA (0-7), 8 = direto no barramento, -1 = nao achado
const char *sensorTipo(uint8_t i);               // "SHT4x", "SHT3x" ou "-"
uint32_t    sensorSerial(uint8_t i);             // numero de serie do SHT4x (0 = desconhecido)
bool        sensorReiniciar(uint8_t i);          // tenta recuperar (ou achar) um sensor que falhou
bool        lerSHT(uint8_t i, float &temp, float &umid);   // false em caso de erro/valor invalido
int         lerLDR();                            // ADC 12 bits (media de 8 amostras)
void        sensoresDiagnostico(Print &out);     // varredura completa: barramento e cada canal do TCA
