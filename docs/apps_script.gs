// Google Sheets - registro para auditoria + relatorio de conformidade
// Planilha > Extensoes > Apps Script > cole este codigo.
// Implantar > Nova implantacao > Tipo: App da Web
//    Executar como: Eu | Quem tem acesso: Qualquer pessoa
// Copie a URL (termina em /exec) para SHEETS_URL em include/secrets.h
// Sempre que alterar este codigo: Implantar > Gerenciar implantacoes >
// editar > Versao: Nova versao (a URL continua a mesma).

const TOKEN    = 'troque-este-token';   // igual a SHEETS_TOKEN em secrets.h
const ABA      = 'Registros';
const ABA_CONF = 'Conformidade';

const CAB = ['Data/Hora', 'Dispositivo', 'T1 (°C)', 'T2 (°C)', 'T ref (°C)', 'UR1 (%)', 'UR2 (%)',
             'Vel (°C/min)', 'RUL (min)', 'LDR (ADC)', 'Porta aberta', 'Evento (cod)', 'Evento',
             'Conforme', 'T mín (°C)', 'T máx (°C)', 'Firmware'];

// Recebe cada leitura do ESP32 (HTTPS POST com JSON)
function doPost(e) {
  const lock = LockService.getScriptLock();
  try {
    lock.waitLock(10000);
    const d = JSON.parse(e.postData.contents);
    if (d.token !== TOKEN) return resposta({ ok: false, erro: 'token invalido' });
    if (d.acao === 'novo_ensaio') return resposta(novoEnsaio());

    const sh = abaRegistros();
    const dt = d.epoch > 0 ? new Date(d.epoch * 1000) : new Date();
    // Reenvio da mesma leitura (rede instavel): nao grava duas vezes
    if (d.epoch > 0 && sh.getLastRow() > 1) {
      const ini = Math.max(2, sh.getLastRow() - 30);
      const ult = sh.getRange(ini, 1, sh.getLastRow() - ini + 1, 2).getValues();
      if (ult.some(function (r) { return r[1] === d.id && r[0] instanceof Date && r[0].getTime() === dt.getTime(); }))
        return resposta({ ok: true, duplicado: true });
    }
    sh.appendRow([dt, d.id, d.t1, d.t2, d.tref, d.u1, d.u2, d.vel, d.rul, d.ldr, d.porta,
                  d.evento, d.evento_nome, d.conforme, d.tmin, d.tmax, d.fw]);
    return resposta({ ok: true });
  } catch (err) {
    return resposta({ ok: false, erro: String(err) });
  } finally {
    lock.releaseLock();
  }
}

// Cria a aba de registros (ou guarda a antiga, se o formato mudou)
function abaRegistros() {
  const ss = SpreadsheetApp.getActiveSpreadsheet();
  let sh = ss.getSheetByName(ABA);
  if (sh && sh.getLastColumn() !== CAB.length) {
    sh.setName(ABA + '_antigo_' + Utilities.formatDate(new Date(), ss.getSpreadsheetTimeZone(), 'yyyyMMdd_HHmmss'));
    sh = null;
  }
  if (!sh) {
    sh = ss.insertSheet(ABA);
    sh.appendRow(CAB);
    sh.setFrozenRows(1);
    sh.getRange('A:A').setNumberFormat('dd/MM/yyyy HH:mm:ss');
    // Aviso ao tentar editar a mao: os dados devem vir so do equipamento
    sh.protect().setDescription('Registro automatico do ESP32 - nao editar').setWarningOnly(true);
  }
  return sh;
}

// Botao "Zerar dados" da pagina do equipamento: guarda a aba atual com a data
// (nada e apagado) e cria uma aba Registros vazia para o novo ensaio.
function novoEnsaio() {
  const ss = SpreadsheetApp.getActiveSpreadsheet();
  const sh = ss.getSheetByName(ABA);
  let arquivada = '';
  if (sh && sh.getLastRow() > 1) {
    arquivada = 'Ensaio_ate_' + Utilities.formatDate(new Date(), ss.getSpreadsheetTimeZone(), 'yyyy-MM-dd_HH\'h\'mm');
    sh.setName(arquivada);
  }
  abaRegistros();
  return { ok: true, arquivada: arquivada };
}

function resposta(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj))
                       .setMimeType(ContentService.MimeType.JSON);
}

// Relatorio de conformidade (um resumo por dia e por dispositivo)
// Rode gerarRelatorioConformidade() a mao, ou rode criarGatilhoDiario()
// UMA vez para atualizar sozinho todo dia.
function gerarRelatorioConformidade() {
  const ss = SpreadsheetApp.getActiveSpreadsheet();
  const sh = ss.getSheetByName(ABA);
  if (!sh || sh.getLastRow() < 2) return;
  const linhas = sh.getRange(2, 1, sh.getLastRow() - 1, CAB.length).getValues();
  const tz = ss.getSpreadsheetTimeZone();
  const resumo = resumirPorDia(linhas, function (dt) { return Utilities.formatDate(dt, tz, 'yyyy-MM-dd'); });

  let rel = ss.getSheetByName(ABA_CONF);
  if (!rel) rel = ss.insertSheet(ABA_CONF);
  rel.clear();
  const cab = ['Data', 'Dispositivo', 'Registros', 'T mín (°C)', 'T máx (°C)', 'T média (°C)', 'UR média (%)',
               'Faixa exigida (°C)', '% registros conformes', 'Tempo fora da faixa (min)',
               'Aberturas de porta', 'Alertas vermelhos', 'Falhas de sensor', 'Situação'];
  rel.getRange(1, 1, 1, cab.length).setValues([cab]).setFontWeight('bold');
  rel.setFrozenRows(1);
  if (resumo.length) rel.getRange(2, 1, resumo.length, cab.length).setValues(resumo);
  rel.getRange(resumo.length + 3, 1).setValue('Gerado em ' + Utilities.formatDate(new Date(), tz, 'dd/MM/yyyy HH:mm'));
}

function criarGatilhoDiario() {
  ScriptApp.getProjectTriggers().forEach(function (t) {
    if (t.getHandlerFunction() === 'gerarRelatorioConformidade') ScriptApp.deleteTrigger(t);
  });
  ScriptApp.newTrigger('gerarRelatorioConformidade').timeBased().everyDays(1).atHour(0).create();
}

// Funcao pura (sem servicos do Google) para facilitar o teste.
// linhas: matriz no formato de CAB. diaDe(Date) -> 'yyyy-MM-dd'.
function resumirPorDia(linhas, diaDe) {
  const num = function (x) { return typeof x === 'number' && !isNaN(x); };
  const grupos = {};
  const ordem = [];
  linhas.forEach(function (l) {
    const dt = l[0];
    if (!(dt instanceof Date)) return;
    const chave = diaDe(dt) + '|' + l[1];
    if (!grupos[chave]) {
      grupos[chave] = { dia: diaDe(dt), id: l[1], n: 0, tmin: Infinity, tmax: -Infinity, somaT: 0, nT: 0,
                        somaU: 0, nU: 0, conf: 0, foraMs: 0, portas: 0, vermelhos: 0, falhas: 0,
                        ant: null, faixa: '' };
      ordem.push(chave);
    }
    const g = grupos[chave];
    g.n++;
    [l[2], l[3]].forEach(function (t) {
      if (!num(t)) return;
      g.tmin = Math.min(g.tmin, t); g.tmax = Math.max(g.tmax, t); g.somaT += t; g.nT++;
    });
    [l[5], l[6]].forEach(function (u) { if (num(u)) { g.somaU += u; g.nU++; } });
    const conforme = Number(l[13]) === 1;
    if (conforme) g.conf++;
    if (num(l[14]) && num(l[15])) g.faixa = l[14] + ' a ' + l[15];
    const ev = Number(l[11]), porta = Number(l[10]) === 1;
    if (g.ant) {
      const dtMs = dt.getTime() - g.ant.t;
      // intervalo anterior conta como "fora da faixa" (lacunas maiores que 10 min nao contam)
      if (!g.ant.conforme && dtMs > 0 && dtMs <= 600000) g.foraMs += dtMs;
      if (porta && !g.ant.porta) g.portas++;
      if ((ev === 3 || ev === 4) && !(g.ant.ev === 3 || g.ant.ev === 4)) g.vermelhos++;
      if (ev === 5 && g.ant.ev !== 5) g.falhas++;
    } else {
      if (porta) g.portas++;
      if (ev === 3 || ev === 4) g.vermelhos++;
      if (ev === 5) g.falhas++;
    }
    g.ant = { t: dt.getTime(), conforme: conforme, porta: porta, ev: ev };
  });
  const r2 = function (x) { return Math.round(x * 100) / 100; };
  return ordem.sort().map(function (k) {
    const g = grupos[k];
    const pct = g.n ? r2(100 * g.conf / g.n) : 0;
    return [g.dia, g.id, g.n, g.nT ? r2(g.tmin) : '', g.nT ? r2(g.tmax) : '', g.nT ? r2(g.somaT / g.nT) : '',
            g.nU ? r2(g.somaU / g.nU) : '', g.faixa, pct, Math.round(g.foraMs / 60000),
            g.portas, g.vermelhos, g.falhas, g.conf === g.n ? 'CONFORME' : 'NÃO CONFORME'];
  });
}
