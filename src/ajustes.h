#pragma once
#include <Arduino.h>

// Ajustes feitos pela pagina web e guardados na flash (sobrevivem a reinicios
// e a gravacao de firmware novo). Os valores de config.h sao so o padrao inicial.
void ajustesCarregar();
bool ajustesSalvarLdr(int on, int off);     // false se os valores forem invalidos
void ajustesPadraoLdr();                    // volta para LDR_LIMIAR_LUZ_ON/OFF do config.h

// Perfis da Tabela 1 (Portaria CVS 5/2013). id 0 = personalizado.
struct PerfilProduto { uint8_t id; const char *nome; float tmin, tmax; };
uint8_t perfisQtd();
const PerfilProduto &perfilNum(uint8_t i);
// Troca o perfil em uso. Para id != 0 a faixa vem da tabela; arme <= -99 desativa o bloqueio.
// Retorna "" se deu certo, ou a mensagem de erro.
String ajustesSalvarPerfil(uint8_t id, float tmin, float tmax, float arme);
void ajustesPadraoPerfil();                 // volta ao perfil e T_ARME do config.h

// Hora (NTP) do ultimo "Zerar dados" (0 = nunca); a pagina descarta historico mais antigo
uint32_t ajustesEnsaioDesde();
void ajustesMarcarNovoEnsaio(uint32_t epoch);
