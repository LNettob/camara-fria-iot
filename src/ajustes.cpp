#include "ajustes.h"
#include <Preferences.h>
#include "config.h"
#include "state.h"

static const char NS[] = "camara";

static const PerfilProduto PERFIS[] = {
  {PERFIL_CARNES,     "Carnes frescas e miudezas",  -2.0f,   4.0f},
  {PERFIL_PESCADOS,   "Pescados e frutos do mar",   -2.0f,   2.0f},
  {PERFIL_LATICINIOS, "Leite e derivados",           1.0f,   7.0f},
  {PERFIL_FRIOS,      "Frios e embutidos fatiados",  1.0f,   4.0f},
  {PERFIL_CONGELADOS, "Congelados",                -40.0f, -18.0f},
  {PERFIL_HORTIFRUTI, "Frutas, verduras e legumes",  1.0f,  10.0f},
};
uint8_t perfisQtd() { return sizeof(PERFIS) / sizeof(PERFIS[0]); }
const PerfilProduto &perfilNum(uint8_t i) { return PERFIS[i < perfisQtd() ? i : 0]; }

static void aplicarPerfil(uint8_t id, float tmin, float tmax, float arme) {
  g_perfilId = id;
  g_tMin = tmin;
  g_tLim = tmax;
  g_tArme = arme;
  const char *nome = "Personalizado";
  for (uint8_t i = 0; i < perfisQtd(); i++) if (PERFIS[i].id == id) nome = PERFIS[i].nome;
  strlcpy(g_perfilNome, nome, sizeof(g_perfilNome));
}

void ajustesCarregar() {
  Preferences p;
  if (!p.begin(NS, true)) return;            // ainda nao existe: fica o padrao do config.h
  int on  = p.getInt("ldr_on", LDR_LIMIAR_LUZ_ON);
  int off = p.getInt("ldr_off", LDR_LIMIAR_LUZ_OFF);
  if (p.isKey("perfil")) {
    uint8_t id = p.getUChar("perfil", PERFIL_PADRAO_ID);
    float tmin = p.getFloat("tmin", T_MINIMA_PADRAO_C);
    float tmax = p.getFloat("tmax", T_LIMITE_PADRAO_C);
    float arme = p.getFloat("arme", T_ARME_PADRAO_C);
    if (tmin < tmax) aplicarPerfil(id, tmin, tmax, arme);
  }
  p.end();
  if (off >= 0 && on <= 4095 && off < on) { g_ldrOn = on; g_ldrOff = off; }
}

bool ajustesSalvarLdr(int on, int off) {
  if (off < 0 || on > 4095 || off >= on) return false;
  Preferences p;
  if (!p.begin(NS, false)) return false;
  p.putInt("ldr_on", on);
  p.putInt("ldr_off", off);
  p.end();
  g_ldrOn = on;
  g_ldrOff = off;
  return true;
}

void ajustesPadraoLdr() {
  Preferences p;
  if (p.begin(NS, false)) { p.remove("ldr_on"); p.remove("ldr_off"); p.end(); }
  g_ldrOn = LDR_LIMIAR_LUZ_ON;
  g_ldrOff = LDR_LIMIAR_LUZ_OFF;
}

String ajustesSalvarPerfil(uint8_t id, float tmin, float tmax, float arme) {
  if (id != 0) {
    bool achou = false;
    for (uint8_t i = 0; i < perfisQtd(); i++)
      if (PERFIS[i].id == id) { tmin = PERFIS[i].tmin; tmax = PERFIS[i].tmax; achou = true; }
    if (!achou) return "Perfil desconhecido.";
  }
  if (isnan(tmin) || isnan(tmax) || tmin < -50 || tmax > 40 || tmin >= tmax)
    return "Faixa invalida: a minima precisa ser menor que a maxima (entre -50 e 40 C).";
  if (isnan(arme)) arme = -100.0f;
  if (arme > -99.0f && arme > tmax - T_HIST_C)
    return "O bloqueio do ciclo normal precisa ficar abaixo do limite (pelo menos 0,5 C abaixo). "
           "Acima dele o alerta preditivo nunca sai.";
  Preferences p;
  if (!p.begin(NS, false)) return "Nao consegui gravar na flash.";
  p.putUChar("perfil", id);
  p.putFloat("tmin", tmin);
  p.putFloat("tmax", tmax);
  p.putFloat("arme", arme);
  p.end();
  aplicarPerfil(id, tmin, tmax, arme);
  return "";
}

void ajustesPadraoPerfil() {
  Preferences p;
  if (p.begin(NS, false)) { p.remove("perfil"); p.remove("tmin"); p.remove("tmax"); p.remove("arme"); p.end(); }
  aplicarPerfil(PERFIL_PADRAO_ID, T_MINIMA_PADRAO_C, T_LIMITE_PADRAO_C, T_ARME_PADRAO_C);
  strlcpy(g_perfilNome, PERFIL_NOME_PADRAO, sizeof(g_perfilNome));
}

uint32_t ajustesEnsaioDesde() {
  Preferences p;
  if (!p.begin(NS, true)) return 0;
  uint32_t e = p.getUInt("ensaio", 0);
  p.end();
  return e;
}

void ajustesMarcarNovoEnsaio(uint32_t epoch) {
  Preferences p;
  if (p.begin(NS, false)) { p.putUInt("ensaio", epoch); p.end(); }
}
