#pragma once
#include <Arduino.h>

// Pagina web do equipamento (servida em http://camara-fria.local/).
// Tudo embutido: funciona sem internet. Dados de /status (5 s), /ldr (1 s)
// e historico de /registro.csv (copia gravada na flash).
static const char PAGINA[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="pt-br"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Monitoramento - Câmara Fria</title>
<style>
:root{--bg:#eef1f4;--pn:#fff;--ink:#111827;--mut:#64707f;--lin:#d8dde4;--sub:#f5f7f9;--head:#1c2733;--headtx:#e8edf2;
--s1:#1d4ed8;--s2:#c2410c;--ok:#15803d;--wa:#b45309;--al:#b91c1c;--ne:#475569;--faixa:rgba(21,128,61,.10);--porta:rgba(180,83,9,.13)}
@media (prefers-color-scheme:dark){:root{--bg:#0d1217;--pn:#151c24;--ink:#e5e9ee;--mut:#8b97a6;--lin:#29333e;--sub:#1b232d;
--head:#0a0f14;--s1:#5b8def;--s2:#e8803f;--ok:#3fae6a;--wa:#d99a3a;--al:#e05a5a;--ne:#8b97a6;--faixa:rgba(63,174,106,.10);--porta:rgba(217,154,58,.14)}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--ink);font:14px/1.5 "Segoe UI",system-ui,-apple-system,Roboto,Helvetica,Arial,sans-serif}
.num{font-variant-numeric:tabular-nums}
.top{background:var(--head);color:var(--headtx)}
.top .in{max-width:1180px;margin:0 auto;padding:12px 18px;display:flex;flex-wrap:wrap;align-items:center;gap:6px 22px}
.top .tt{font-size:15px;font-weight:600;letter-spacing:.01em}
.top .tt span{font-weight:400;opacity:.7;margin-left:8px}
.top .meta{font-size:12.5px;opacity:.8}
.top .con{margin-left:auto;display:flex;align-items:center;gap:7px;font-size:12.5px}
.led{width:8px;height:8px;border-radius:50%;background:#7a8592}.led.on{background:#3fbf6a}.led.off{background:#e05a5a}
main{max-width:1180px;margin:0 auto;padding:16px 18px 8px}
.grid{display:grid;gap:14px;grid-template-columns:repeat(12,1fr)}
.pn{background:var(--pn);border:1px solid var(--lin);border-radius:6px}
.pn>h2{margin:0;padding:10px 14px;border-bottom:1px solid var(--lin);font-size:11.5px;font-weight:600;letter-spacing:.08em;text-transform:uppercase;color:var(--mut);display:flex;flex-wrap:wrap;align-items:center;gap:8px 10px}
.pn>h2 .dir{margin-left:auto;text-transform:none;letter-spacing:0;font-weight:400}
.bd{padding:14px}
.c12{grid-column:span 12}.c6{grid-column:span 6}
@media (max-width:880px){.c6{grid-column:span 12}}
/* estado */
.est{display:flex;border-left:6px solid var(--ne)}
.est .tx{padding:14px 16px;flex:1}
.est .nv{display:inline-block;font-size:11px;font-weight:700;letter-spacing:.1em;padding:2px 8px;border-radius:3px;color:#fff;background:var(--ne)}
.est h1{font-size:20px;margin:6px 0 2px;font-weight:600}
.est p{margin:2px 0;color:var(--mut)}
.est p.ac{color:var(--ink)}
.est .rul{border-left:1px solid var(--lin);padding:14px 20px;min-width:200px;text-align:right}
.est .rul .k{font-size:11.5px;letter-spacing:.06em;text-transform:uppercase;color:var(--mut)}
.est .rul .v{font-size:32px;font-weight:600;line-height:1.2}
.est .rul .s{font-size:12.5px;color:var(--mut)}
.n0{--c:var(--ok)}.n1,.n2{--c:var(--wa)}.n3,.n4{--c:var(--al)}.n5{--c:var(--ne)}
.est.n0,.est.n1,.est.n2,.est.n3,.est.n4,.est.n5{border-left-color:var(--c)}
.n0 .nv,.n1 .nv,.n2 .nv,.n3 .nv,.n4 .nv,.n5 .nv{background:var(--c)}
@media (max-width:640px){.est{flex-direction:column}.est .rul{border-left:none;border-top:1px solid var(--lin);text-align:left}}
/* sensores */
.sn .hd{display:flex;align-items:center;gap:8px}
.sn .sw{width:10px;height:10px;border-radius:2px}
.sn .ref{font-size:11px;border:1px solid var(--lin);border-radius:3px;padding:0 6px;color:var(--mut);text-transform:none;letter-spacing:0;font-weight:400}
.sn .sit{margin-left:auto;font-weight:600;text-transform:none;letter-spacing:0;font-size:12.5px}
.sit.ok{color:var(--ok)}.sit.fo{color:var(--al)}.sit.fa{color:var(--ne)}
.lei{display:flex;align-items:baseline;gap:28px}
.lei .t{font-size:40px;font-weight:600;letter-spacing:-.01em}
.lei .t small,.lei .u small{font-size:15px;font-weight:400;color:var(--mut);margin-left:3px}
.lei .u{font-size:20px}
.lei .l{display:block;font-size:11.5px;color:var(--mut);letter-spacing:.04em;text-transform:uppercase}
.rg{position:relative;height:8px;background:var(--sub);border:1px solid var(--lin);border-radius:2px;margin:16px 0 4px}
.rg .fx{position:absolute;top:0;bottom:0;background:var(--ok);opacity:.28}
.rg .mk{position:absolute;top:-6px;width:3px;height:18px;background:var(--ink);transform:translateX(-1px);transition:left .6s}
.esc{display:flex;justify-content:space-between;font-size:11.5px;color:var(--mut)}
.id{margin-top:10px;font-size:12px;color:var(--mut)}
/* grafico */
.seg{display:inline-flex;border:1px solid var(--lin);border-radius:4px;overflow:hidden}
.seg button{white-space:nowrap;border:0;border-right:1px solid var(--lin);background:var(--pn);color:var(--ink);font:inherit;font-size:12px;padding:3px 10px;cursor:pointer}
.seg button:last-child{border-right:0}.seg button.on{background:var(--ink);color:var(--pn)}
.graf{position:relative}.graf svg{width:100%;height:270px;display:block}
.tip{position:absolute;pointer-events:none;background:var(--pn);border:1px solid var(--lin);border-radius:4px;padding:6px 9px;font-size:12px;box-shadow:0 3px 10px rgba(0,0,0,.12);display:none;white-space:nowrap}
.leg{display:flex;flex-wrap:wrap;gap:16px;font-size:12px;color:var(--mut);margin-top:8px}
.leg i{display:inline-block;width:16px;height:2px;vertical-align:middle;margin-right:6px}
.leg i.bx{height:9px;width:12px}
/* decisao */
.dec{display:grid;grid-template-columns:minmax(0,1.1fr) minmax(0,1fr);gap:18px}
@media (max-width:880px){.dec{grid-template-columns:1fr}}
table{border-collapse:collapse;width:100%}
.mat th,.mat td{border:1px solid var(--lin);padding:9px 10px;text-align:left;vertical-align:top;font-size:13px}
.mat th{background:var(--sub);font-weight:600;color:var(--mut);font-size:12px}
.mat td b{display:block;font-weight:600}
.mat td span{color:var(--mut);font-size:12px}
.mat td.at{box-shadow:inset 4px 0 0 var(--c);background:var(--sub)}
.mat td.at::before{content:"SITUAÇÃO ATUAL";display:block;font-size:10.5px;letter-spacing:.08em;color:var(--c);font-weight:700;margin-bottom:3px}
.ent{width:100%}.ent td{padding:7px 0;border-bottom:1px solid var(--lin);font-size:13px}.ent td:last-child{text-align:right;font-weight:600}
.eq{font-family:Consolas,"SFMono-Regular",Menlo,monospace;font-size:12.5px;background:var(--sub);border:1px solid var(--lin);border-radius:4px;padding:10px 12px;margin-top:12px;line-height:1.8;overflow-x:auto}
/* LDR */
.pt{display:inline-block;font-size:11.5px;font-weight:700;letter-spacing:.08em;padding:3px 10px;border-radius:3px;border:1px solid var(--lin);color:var(--mut)}
.pt.ab{background:var(--wa);border-color:var(--wa);color:#fff}
.ldv{display:flex;align-items:center;gap:14px}
.ldv .v{margin-left:auto;text-align:right}.ldv .v b{font-size:26px;font-weight:600}.ldv .v span{display:block;font-size:11.5px;color:var(--mut);text-transform:uppercase;letter-spacing:.05em}
.lb{position:relative;height:10px;border:1px solid var(--lin);border-radius:2px;background:linear-gradient(90deg,#20262d,#8c8263,#efe6c2);margin:18px 0 22px}
.lb .lim{position:absolute;top:-5px;bottom:-5px;width:1px;background:var(--ink);opacity:.6}
.lb .mk{position:absolute;top:-6px;width:3px;height:20px;background:var(--s1);transform:translateX(-1px);transition:left .5s}
.lb .cal{position:absolute;top:13px;font-size:11px;color:var(--mut);transform:translateX(-50%);white-space:nowrap}
.cal-box{border-top:1px solid var(--lin);margin-top:12px;padding-top:4px}
details summary{cursor:pointer;font-weight:600;padding:8px 0;list-style:none}
details summary::before{content:"+";display:inline-block;width:16px;color:var(--mut)}
details[open] summary::before{content:"\2212"}
.ps{margin:4px 0 0;padding-left:20px}.ps li{margin:9px 0}
.sel{padding:4px 6px;border:1px solid var(--lin);border-radius:3px;background:var(--pn);color:var(--ink);font:inherit;max-width:100%}
.inl{margin-left:10px;font-size:13px;color:var(--mut)}
input[type=number]:disabled{opacity:.6}
input[type=number]{width:80px;padding:4px 6px;border:1px solid var(--lin);border-radius:3px;background:var(--pn);color:var(--ink);font:inherit}
.bt{display:inline-block;border:1px solid var(--lin);background:var(--pn);color:var(--ink);border-radius:4px;padding:5px 12px;font:inherit;font-size:13px;cursor:pointer;text-decoration:none}
.bt:hover{border-color:var(--mut)}
.bt.pr{background:var(--s1);border-color:var(--s1);color:#fff}
.bt.dg{background:var(--al);border-color:var(--al);color:#fff;padding:8px 16px;font-weight:600}
.bt:disabled{opacity:.5;cursor:default}
.msg{font-size:13px;margin:10px 0 0}.msg.er{color:var(--al)}.msg.ok{color:var(--ok)}
/* sistema */
.kv td{padding:6px 0;border-bottom:1px solid var(--lin);font-size:13px}.kv td:first-child{color:var(--mut);width:40%}
.kv tr:last-child td{border-bottom:0}
.wb{display:inline-flex;gap:2px;align-items:flex-end;height:12px;margin-right:8px;vertical-align:-1px}
.wb i{width:3px;background:var(--lin)}.wb i.on{background:var(--ink)}
.av{font-size:12.5px;border-left:3px solid var(--wa);background:var(--sub);padding:7px 10px;margin-top:10px;display:none}
.lst{margin:6px 0 12px;padding-left:18px;color:var(--mut)}
.chk{display:flex;gap:8px;align-items:flex-start;margin:10px 0}
.sep{border-top:1px solid var(--lin);margin:14px 0}
progress{width:100%;height:8px;margin-top:8px}
footer{max-width:1180px;margin:0 auto;padding:6px 18px 18px;color:var(--mut);font-size:11.5px;display:flex;justify-content:space-between;flex-wrap:wrap;gap:6px}
</style></head><body>
<div class="top"><div class="in">
<div class="tt">Monitoramento de Câmara Frigorífica<span id="id"></span></div>
<div class="meta" id="perfil"></div>
<div class="con"><span id="pt" class="led"></span><span id="vivo">Conectando</span></div>
</div></div>

<main><div class="grid">

<section id="stc" class="pn est c12 n5">
<div class="tx"><span class="nv" id="sti">AGUARDE</span><h1 id="stt">Carregando dados do equipamento</h1><p id="std"></p><p id="sta" class="ac"></p></div>
<div class="rul"><div class="k" id="rulk">Tempo até o limite (RUL)</div><div class="v num" id="rul">–</div><div class="s" id="rulx"></div></div>
</section>

<section class="pn sn c6" id="sc0"></section>
<section class="pn sn c6" id="sc1"></section>

<section class="pn c12">
<h2>Histórico de temperatura<span class="dir"><span class="seg btns"><button data-h="0.5">30 min</button><button data-h="2" class="on">2 h</button><button data-h="12">12 h</button><button data-h="0">Tudo</button></span></span></h2>
<div class="bd">
<div class="graf" id="graf"><svg id="svg"></svg><div class="tip" id="tip"></div></div>
<div class="leg"><span><i style="background:var(--s1)"></i><span id="l1">S1</span></span><span><i style="background:var(--s2)"></i><span id="l2">S2</span></span>
<span><i class="bx" style="background:var(--faixa);border:1px solid var(--ok)"></i>Faixa permitida</span>
<span><i style="background:var(--al)"></i>Limite crítico</span><span><i style="background:none;border-top:2px dashed var(--mut)"></i>Previsão pela taxa atual</span><span><i class="bx" style="background:var(--porta)"></i>Porta aberta</span></div>
</div></section>

<section class="pn c12">
<h2>Lógica de diagnóstico (fusão SHT40 + LDR)</h2>
<div class="bd dec">
<div>
<table class="mat">
<tr><th></th><th>Sem luz (porta fechada)</th><th>Com luz (porta aberta)</th></tr>
<tr><th>Sem aquecimento</th><td id="m00"><b>Normal</b><span>Sem evento</span></td><td id="m01"><b>Normal</b><span>Porta aberta sem efeito térmico</span></td></tr>
<tr><th>Aquecendo</th><td id="m10"><b>Alarme: falha no compressor</b><span>Se persistir e RUL ≤ <span class="rula"></span> min</span></td><td id="m11"><b>Atenção: porta aberta</b><span>Operação logística normal</span></td></tr>
</table>
</div>
<div>
<table class="ent">
<tr><td>Taxa de variação da temperatura (eq. 2)</td><td class="num" id="dv">–</td></tr>
<tr><td>Aquecimento detectado</td><td id="daq">–</td></tr>
<tr><td>Luz presente ou recente</td><td id="dlz">–</td></tr>
<tr><td>Previsão em <span class="hh1">15</span> min (taxa atual)</td><td class="num" id="p15">–</td></tr>
<tr><td>Previsão em <span class="hh2">30</span> min (taxa atual)</td><td class="num" id="p30">–</td></tr>
<tr><td>Tempo para normalizar</td><td class="num" id="pnorm">–</td></tr>
</table>
<div class="eq num" id="form"></div>
</div>
</div></section>

<section class="pn c6">
<h2>Perfil do produto</h2>
<div class="bd">
<table class="kv">
<tr><td>Produto armazenado</td><td><select id="pfSel" class="sel"></select></td></tr>
<tr><td>Faixa permitida</td><td><input type="number" step="0.5" id="pfMin"> a <input type="number" step="0.5" id="pfMax"> °C</td></tr>
<tr><td>Bloqueio do ciclo normal</td><td><input type="number" step="0.1" id="pfArme"> °C <label class="inl"><input type="checkbox" id="pfOff"> desativado</label></td></tr>
</table>
<p class="mut" style="margin:10px 0">O limite máximo é usado na RUL, nos alarmes e na conformidade. A faixa só é editável no perfil <i>Personalizado</i>; os demais seguem a Tabela 1 (Portaria CVS 5/2013). O bloqueio do ciclo normal deve ficar <b>acima do pico</b> da temperatura nos ciclos normais do compressor (pico + 0,3 °C) e <b>abaixo do limite</b>.</p>
<button class="bt pr" id="pfSalvar">Salvar perfil</button> <button class="bt" id="pfPadrao">Restaurar padrão do firmware</button>
<p id="pfm" class="msg"></p>
</div></section>

<section class="pn c6">
<h2>Porta / sensor de luz (LDR)</h2>
<div class="bd">
<div class="ldv"><span class="pt" id="pq">FECHADA</span><span id="pt2" class="mut"></span><div class="v"><span>Leitura ADC</span><b class="num" id="ldrvivo">–</b></div></div>
<div class="lb"><span class="lim" id="loff"></span><span class="lim" id="lon"></span><span class="mk" id="lmk"></span><span class="cal" id="cEsc" hidden>escuro</span><span class="cal" id="cClaro" hidden>claro</span></div>
<div class="esc"><span>0</span><span>4095</span></div>
<p class="mut" style="margin:10px 0 0">Porta aberta acima de <b class="num" id="lonv">–</b>; fechada abaixo de <b class="num" id="loffv">–</b>. Entre os dois valores o estado anterior é mantido.</p>
<div class="cal-box"><details id="cal"><summary>Calibrar limiares</summary>
<ol class="ps">
<li>Com a porta fechada: <button class="bt" id="bEsc">Medir escuro</button> <b class="num" id="vEsc"></b></li>
<li>Com a porta aberta e a iluminação de uso: <button class="bt" id="bClaro">Medir claro</button> <b class="num" id="vClaro"></b></li>
<li>Limiares (sugeridos, editáveis): aberta acima de <input type="number" id="iOn" min="1" max="4095"> fechada abaixo de <input type="number" id="iOff" min="0" max="4094"></li>
<li><button class="bt pr" id="bSalvar">Salvar no equipamento</button> <button class="bt" id="bPadrao">Restaurar padrão</button></li>
</ol>
<p id="calm" class="msg"></p>
</details></div>
</div></section>

<section class="pn c6">
<h2>Novo ensaio</h2>
<div class="bd">
<p style="margin:0">Apaga os dados de teste e reinicia o equipamento. São descartados:</p>
<ul class="lst">
<li>registros gravados na flash e o histórico desta página;</li>
<li>leituras pendentes na fila de envio;</li>
<li>velocidade, RUL e alarmes em andamento.</li>
</ul>
<label class="chk"><input type="checkbox" id="zPlan" checked><span>Arquivar a aba <b>Registros</b> do Google Sheets e iniciar uma aba vazia. A aba atual é preservada como <i>Ensaio_ate_data</i>.</span></label>
<p class="mut" style="margin:0 0 12px">Não são alterados: rede Wi-Fi, calibração do LDR e canal do ThingSpeak (limpe em Channel Settings &gt; Clear Channel).</p>
<button class="bt dg" id="bZerar">Zerar dados e iniciar novo ensaio</button>
<p id="zm" class="msg"></p>
</div></section>

<section class="pn c6">
<h2>Equipamento</h2>
<div class="bd">
<table class="kv">
<tr><td>Rede Wi-Fi</td><td id="wf">–</td></tr>
<tr><td>Endereço IP</td><td class="num" id="ip">–</td></tr>
<tr><td>Tempo ligado</td><td class="num" id="up">–</td></tr>
<tr><td>Firmware</td><td id="fw">–</td></tr>
<tr><td>Multiplexador I²C</td><td id="mx">–</td></tr>
<tr><td>Última atualização</td><td class="num" id="ul">–</td></tr>
</table>
<div class="av" id="avw"></div>
</div></section>

<section class="pn c12">
<h2>Registros e firmware</h2>
<div class="bd">
<p style="margin:0 0 6px"><a class="bt" href="/registro.csv" download>Baixar registros (CSV)</a></p>
<p class="mut" style="margin:0">Cópia local gravada na flash do ESP32. Os mesmos dados são enviados ao Google Sheets.</p>
<div class="sep"></div>
<details><summary>Atualizar firmware</summary>
<p class="mut">Envie o arquivo <code>.pio/build/usb/firmware.bin</code> gerado pelo PlatformIO. O equipamento reinicia ao final.</p>
<input type="file" id="fb" accept=".bin"> <button class="bt" id="env">Enviar</button>
<progress id="pg" value="0" max="100" hidden></progress><p id="pgm" class="msg"></p>
</details>
</div></section>

</div></main>
<footer><span>Sistema IoT para Câmaras Frigoríficas · ESP32 + SHT40 + LDR</span><span>Atualização automática a cada 5 s</span></footer>

<script>
const $=i=>document.getElementById(i);
const nf=(x,c)=>x==null||isNaN(x)?'–':Number(x).toLocaleString('pt-BR',{minimumFractionDigits:c,maximumFractionDigits:c});
// [nivel, titulo, descricao, acao]
const EV={
0:['NORMAL','Operação normal','Temperatura dentro da faixa e sem aquecimento anormal.',''],
1:['ATENÇÃO','Porta aberta','Elevação de temperatura associada à entrada de luz: operação de carga e descarga.','Fechar a porta ao concluir a operação.'],
2:['ATENÇÃO','Porta aberta por tempo excessivo','Porta aberta há mais de {pm} min; perda de ar frio.','Fechar a porta.'],
3:['ALARME','Possível falha no compressor','Aquecimento contínuo com a porta fechada, sem relação com abertura de porta.','Verificar compressor e alimentação elétrica antes que a temperatura atinja o limite.'],
4:['ALARME','Temperatura acima do limite','Ao menos um sensor ultrapassou {tmax} °C, máximo definido para {perfil}.','Restabelecer a refrigeração ou transferir os produtos.'],
5:['FALHA','Falha nos sensores','Nenhum sensor de temperatura respondeu na última leitura.','Verificar a ligação do TCA9548A e dos sensores SHT40.']};
let S=null,hist=[],janela=2,ultAmostra=-1,falhas=0;
const cores=['var(--s1)','var(--s2)'];

function sensorCard(i,s){
 const el=$('sc'+i); if(!el||!s) return;
 const lo=S.tmin,hi=S.tmax,ini=Math.min(lo,hi)-8,fim=hi+8;
 const pos=v=>Math.max(0,Math.min(100,(v-ini)/(fim-ini)*100));
 const fora=s.ok&&s.t!=null&&(s.t>hi||s.t<lo);
 const sit=!s.ok?'<span class="sit fa">Sem leitura</span>':fora?'<span class="sit fo">Fora da faixa</span>':'<span class="sit ok">Dentro da faixa</span>';
 el.innerHTML=`<h2 class="hd"><span class="sw" style="background:${cores[i]}"></span>Sensor ${s.nome}${S.sensor_ref==i+1?' <span class="ref">referência</span>':''}${sit}</h2>
 <div class="bd"><div class="lei"><div><span class="l">Temperatura</span><span class="t num">${s.ok?nf(s.t,1):'–'}<small>°C</small></span></div>
 <div><span class="l">Umidade relativa</span><span class="u num">${s.ok?nf(s.u,0):'–'}<small>%</small></span></div></div>
 <div class="rg"><span class="fx" style="left:${pos(lo)}%;width:${pos(hi)-pos(lo)}%"></span>${s.ok&&s.t!=null?`<span class="mk" style="left:${pos(s.t)}%"></span>`:''}</div>
 <div class="esc num"><span>${nf(ini,0)} °C</span><span>faixa ${nf(lo,0)} a ${nf(hi,0)} °C</span><span>${nf(fim,0)} °C</span></div>
 <div class="id">Canal ${s.canal<0?'–':s.canal} do TCA9548A · ${s.tipo} · nº de série ${s.serie}</div></div>`;
}

function render(){
 const s=S,c=s.cfg||{};
 $('id').textContent=s.id; $('perfil').textContent=s.perfil+' · faixa '+nf(s.tmin,0)+' a '+nf(s.tmax,0)+' °C';
 const e=EV[s.evento]||EV[5],sub=t=>t.replace('{pm}',Math.round((c.porta_max_s||300)/60)).replace('{tmax}',nf(s.tmax,1)).replace('{perfil}',s.perfil.toLowerCase());
 $('stc').className='pn est c12 n'+s.evento; $('sti').textContent=e[0]; $('stt').textContent=e[1];
 $('std').textContent=sub(e[2]); $('sta').innerHTML=e[3]?'<b>Ação recomendada:</b> '+sub(e[3]):'';
 const hm=m=>new Date(Date.now()+m*60000).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'});
 const tn=s.t_norm!=null&&s.t_norm>=0, tnTxt=tn?(s.t_norm>c.t_norm_max?'mais de '+nf(c.t_norm_max/60,0)+' h':nf(s.t_norm,0)+' min'):'';
 if(tn){$('rulk').textContent='Tempo para normalizar';$('rul').textContent=tnTxt;
  $('rulx').textContent='voltar abaixo de '+nf(s.alvo_norm,1)+' °C'+(s.t_norm<=c.t_norm_max?' · por volta das '+hm(s.t_norm):'');}
 else if(s.rul!=null&&s.rul>=0){$('rulk').textContent='Tempo até o limite (RUL)';$('rul').textContent=nf(s.rul,0)+' min';$('rulx').textContent='mantida a taxa atual · por volta das '+hm(s.rul);}
 else{$('rulk').textContent='Tempo até o limite (RUL)';$('rul').textContent='–';$('rulx').textContent='não aplicável (sem aquecimento)';}
 document.querySelectorAll('.hh1').forEach(x=>x.textContent=nf(c.h1,0));document.querySelectorAll('.hh2').forEach(x=>x.textContent=nf(c.h2,0));
 const tend=v=>v==null?'':v>0.005?' (subindo)':v<-0.005?' (caindo)':' (estável)';
 $('p15').textContent=s.t15!=null?nf(s.t15,1)+' °C'+tend(s.vel):'–';
 $('p30').textContent=s.t30!=null?nf(s.t30,1)+' °C'+tend(s.vel):'–';
 $('pnorm').textContent=tn?tnTxt+' (abaixo de '+nf(s.alvo_norm,1)+' °C)':(s.t_quente!=null&&s.t_quente>s.alvo_norm?'aguardando resfriamento':'não aplicável (dentro da faixa)');
 s.sensores.forEach((x,i)=>sensorCard(i,x));
 $('l1').textContent='Sensor '+(s.sensores[0]?s.sensores[0].nome:'S1'); $('l2').textContent='Sensor '+(s.sensores[1]?s.sensores[1].nome:'S2');
 const aq=s.vel!=null&&s.vel>c.v_min, lz=!!s.luz_recente;
 $('dv').textContent=nf(s.vel,3)+' °C/min'; $('daq').textContent=aq?'Sim (> '+nf(c.v_min,2)+' °C/min)':'Não (≤ '+nf(c.v_min,2)+' °C/min)';
 $('dlz').textContent=lz?'Sim':'Não';
 ['m00','m01','m10','m11'].forEach(k=>{$(k).className=''}); const at=$('m'+(aq?1:0)+(lz?1:0)); at.className='at n'+(aq?(lz?1:3):0);
 document.querySelectorAll('.rula').forEach(x=>x.textContent=nf(c.rul_alerta,0));
 const ref=s.sensor_ref?s.sensores[s.sensor_ref-1].nome:'–';
 $('form').innerHTML=`v = ΔT / Δt = <b>${nf(s.vel,3)} °C/min</b>  (regressão de ${c.janela_min} min, sensor ${ref})<br>`+
  (aq?`RUL = (T<sub>lim</sub> − T) / v = (${nf(s.tmax,1)} − ${nf(s.temp,2)}) / ${nf(s.vel,3)} = <b>${nf(s.rul,1)} min</b>`
     :`RUL = (T<sub>lim</sub> − T) / v  não aplicável: v ≤ ${nf(c.v_min,2)} °C/min`)+
  (s.t15!=null?`<br>T(+${nf(c.h1,0)} min) = T + v·${nf(c.h1,0)} = ${nf(s.temp,2)} + (${nf(s.vel,3)})·${nf(c.h1,0)} = <b>${nf(s.t15,2)} °C</b>`:'')+
  (tn?`<br>t<sub>norm</sub> = (T<sub>quente</sub> − ${nf(s.alvo_norm,1)}) / |v| = (${nf(s.t_quente,2)} − ${nf(s.alvo_norm,1)}) / ${nf(-s.v_quente,3)} = <b>${nf(s.t_norm,1)} min</b>`:'')+
  (s.dT!=null?`<br>ΔT entre sensores = <b>${nf(s.dT,2)} °C</b>${s.gradiente?'  (acima do normal)':''}`:'');
 if(!L.vivo) ldrUI(s.ldr,s.porta,c.ldr_on,c.ldr_off);
 const r=s.rssi,b=r>-60?4:r>-70?3:r>-80?2:1,q=['','Muito fraco','Fraco','Bom','Ótimo'][b];
 $('wf').innerHTML='<span class="wb">'+[1,2,3,4].map(k=>`<i class="${k<=b?'on':''}" style="height:${k*3}px"></i>`).join('')+'</span>'+q+' <span class="mut num">('+r+' dBm)</span>';
 const av=$('avw'); if(b<=1){av.style.display='block';av.textContent='Sinal Wi-Fi muito fraco. Aproxime o equipamento do roteador para evitar perda de dados.';} else av.style.display='none';
 $('ip').textContent=s.ip; $('fw').textContent=s.fw;
 const u=s.uptime,h=Math.floor(u/3600),m=Math.floor(u%3600/60); $('up').textContent=(h?h+' h ':'')+m+' min';
 $('mx').textContent=s.mux?'TCA9548A em operação':'TCA9548A sem resposta';
 $('ul').textContent=new Date().toLocaleTimeString('pt-BR');
}

async function atualizar(){
 try{
  const r=await fetch('/status',{cache:'no-store'}); S=await r.json(); falhas=0;
  $('pt').className='led on'; $('vivo').textContent='Conectado';
  if(S.amostra_s!==ultAmostra){ultAmostra=S.amostra_s;
   mesclar([{t:S.amostra_ep||Date.now()/1000,t1:S.sensores[0]&&S.sensores[0].ok?S.sensores[0].t:null,t2:S.sensores[1]&&S.sensores[1].ok?S.sensores[1].t:null,p:S.porta?1:0}]);salvarLocal();
   desenhar();}
  render();
 }catch(e){ if(++falhas>1){$('pt').className='led off';$('vivo').textContent='Sem comunicação';} }
}

// Historico: copia no navegador (localStorage) + RAM do ESP32 (/historico) + flash (/registro.csv)
const LS='cf_hist';
function salvarLocal(){try{localStorage.setItem(LS,JSON.stringify(hist.slice(-3000)))}catch(e){}}
function carregarLocal(){try{const a=JSON.parse(localStorage.getItem(LS)||'[]');if(Array.isArray(a))hist=a}catch(e){}}
function mesclar(novos){const m=new Map();hist.concat(novos).forEach(p=>m.set(Math.round(p.t),p));
 hist=[...m.values()].sort((a,b)=>a.t-b.t);if(S&&S.ensaio_desde)hist=hist.filter(p=>p.t>=S.ensaio_desde);}
function lerCsv(txt,kp){const Ls=txt.trim().split('\n'),cab=(Ls.shift()||'').split(','),ix=k=>cab.indexOf(k);
 const ie=ix('epoch'),i1=ix('t1'),i2=ix('t2'),ip=ix(kp),num=v=>v===''||v==null?null:parseFloat(v);
 return Ls.map(l=>l.split(',')).filter(c=>+c[ie]>1700000000).map(c=>({t:+c[ie],t1:num(c[i1]),t2:num(c[i2]),p:+c[ip]||0}));}
async function historico(){
 try{const r=lerCsv(await (await fetch('/historico',{cache:'no-store'})).text(),'porta');mesclar(r);desenhar();salvarLocal();}catch(e){}
 try{const ini=hist.length?hist[0].t:Infinity;
  const f=lerCsv(await (await fetch('/registro.csv',{cache:'no-store'})).text(),'porta').filter(p=>p.t<ini-60);
  mesclar(f);desenhar();salvarLocal();}catch(e){}
}

function desenhar(){
 const svg=$('svg'),W=svg.clientWidth||800,H=270,P={l:44,r:12,t:10,b:28};
 if(!S)return;
 const agora=Date.now()/1000,ini=janela?agora-janela*3600:(hist.length?hist[0].t:agora-3600);
 const pts=hist.filter(p=>p.t>=ini);
 const cf=S.cfg||{},temProj=S.t15!=null&&S.t30!=null&&S.temp!=null&&S.sensor_ref;
 const fim=agora+(temProj?(cf.h2||30)*60:0);
 let vs=[S.tmin,S.tmax];pts.forEach(p=>{if(p.t1!=null)vs.push(p.t1);if(p.t2!=null)vs.push(p.t2)});
 if(temProj)vs.push(S.t15,S.t30);
 let y0=Math.floor(Math.min(...vs)-1),y1=Math.ceil(Math.max(...vs)+1);
 const X=t=>P.l+(t-ini)/Math.max(1,fim-ini)*(W-P.l-P.r),Y=v=>P.t+(y1-v)/(y1-y0)*(H-P.t-P.b);
 let g='';
 for(let i=0;i<pts.length;i++) if(pts[i].p){const a=X(pts[i].t),b=i+1<pts.length?X(pts[i+1].t):X(agora);g+=`<rect x="${a}" y="${P.t}" width="${Math.max(2,b-a)}" height="${H-P.t-P.b}" fill="var(--porta)"/>`;}
 g+=`<rect x="${P.l}" y="${Y(S.tmax)}" width="${W-P.l-P.r}" height="${Math.max(0,Y(S.tmin)-Y(S.tmax))}" fill="var(--faixa)"/>`;
 const passo=Math.max(1,Math.ceil((y1-y0)/6));
 for(let v=Math.ceil(y0/passo)*passo;v<=y1;v+=passo)g+=`<line x1="${P.l}" x2="${W-P.r}" y1="${Y(v)}" y2="${Y(v)}" stroke="var(--lin)"/><text x="${P.l-8}" y="${Y(v)+4}" text-anchor="end" font-size="11" fill="var(--mut)">${v} °C</text>`;
 if(temProj)g+=`<rect x="${X(agora)}" y="${P.t}" width="${X(fim)-X(agora)}" height="${H-P.t-P.b}" fill="var(--sub)"/><text x="${(X(agora)+X(fim))/2}" y="${P.t+12}" text-anchor="middle" font-size="10.5" fill="var(--mut)">previsão</text>`;
 for(let k=0;k<=4;k++){const t=ini+(fim-ini)*k/4;g+=`<text x="${X(t)}" y="${H-8}" text-anchor="${k==0?'start':k==4?'end':'middle'}" font-size="11" fill="var(--mut)">${new Date(t*1000).toLocaleTimeString('pt-BR',{hour:'2-digit',minute:'2-digit'})}</text>`;}
 g+=`<line x1="${P.l}" x2="${P.l}" y1="${P.t}" y2="${H-P.b}" stroke="var(--lin)"/>`;
 g+=`<line x1="${P.l}" x2="${W-P.r}" y1="${Y(S.tmax)}" y2="${Y(S.tmax)}" stroke="var(--al)" stroke-dasharray="6 4" stroke-width="1.2"/>`;
 ['t1','t2'].forEach((k,i)=>{let d='',mv=1;pts.forEach(p=>{if(p[k]==null){mv=1;return}d+=(mv?'M':'L')+X(p.t).toFixed(1)+' '+Y(p[k]).toFixed(1);mv=0});
  if(d)g+=`<path d="${d}" fill="none" stroke="${cores[i]}" stroke-width="1.8" stroke-linejoin="round"/>`;});
 if(temProj){const cr=cores[S.sensor_ref-1]||'var(--mut)';
  g+=`<path d="M${X(agora)} ${Y(S.temp)} L${X(agora+(cf.h1||15)*60)} ${Y(S.t15)} L${X(fim)} ${Y(S.t30)}" fill="none" stroke="${cr}" stroke-width="1.6" stroke-dasharray="5 4"/>`;
  [[cf.h1||15,S.t15],[cf.h2||30,S.t30]].forEach(([h,v])=>{const x=X(agora+h*60);g+=`<circle cx="${x}" cy="${Y(v)}" r="3" fill="${cr}"/><text x="${x-4}" y="${Y(v)-7}" text-anchor="end" font-size="10.5" fill="var(--ink)">${nf(v,1)} °C</text>`;});}
 if(!pts.length)g+=`<text x="${W/2}" y="${H/2}" text-anchor="middle" font-size="12" fill="var(--mut)">Aguardando leituras</text>`;
 g+=`<line id="cur" y1="${P.t}" y2="${H-P.b}" stroke="var(--mut)" stroke-dasharray="2 3" visibility="hidden"/>`;
 svg.setAttribute('viewBox',`0 0 ${W} ${H}`); svg.innerHTML=g;
 svg.onmousemove=ev=>{if(!pts.length)return;const r=svg.getBoundingClientRect(),x=ev.clientX-r.left;
  let m=pts[0];pts.forEach(p=>{if(Math.abs(X(p.t)-x)<Math.abs(X(m.t)-x))m=p});
  const c=$('cur');c.setAttribute('x1',X(m.t));c.setAttribute('x2',X(m.t));c.setAttribute('visibility','visible');
  const tip=$('tip');tip.style.display='block';
  tip.innerHTML=`<b>${new Date(m.t*1000).toLocaleString('pt-BR')}</b><br><span style="color:${cores[0]}">■</span> ${$('l1').textContent}: ${nf(m.t1,2)} °C<br><span style="color:${cores[1]}">■</span> ${$('l2').textContent}: ${nf(m.t2,2)} °C${m.p?'<br>Porta aberta':''}`;
  tip.style.left=Math.min(x+12,r.width-190)+'px';tip.style.top='8px';};
 svg.onmouseleave=()=>{$('tip').style.display='none';const c=$('cur');if(c)c.setAttribute('visibility','hidden');};
}

document.querySelectorAll('.btns button').forEach(b=>b.onclick=()=>{document.querySelectorAll('.btns button').forEach(x=>x.classList.remove('on'));b.classList.add('on');janela=+b.dataset.h;desenhar();});
window.onresize=desenhar;

$('env').onclick=()=>{const f=$('fb').files[0],m=$('pgm');if(!f){m.className='msg er';m.textContent='Selecione o arquivo .bin.';return}
 if(!confirm('Enviar '+f.name+' e reiniciar o equipamento?'))return;
 const fd=new FormData();fd.append('firmware',f);const x=new XMLHttpRequest();x.open('POST','/update');m.className='msg';
 $('pg').hidden=false;x.upload.onprogress=e=>{if(e.lengthComputable){$('pg').value=e.loaded/e.total*100;m.textContent='Enviando: '+Math.round(e.loaded/e.total*100)+' %'}};
 x.onload=()=>{m.textContent=x.responseText+' A página será recarregada em 20 s.';setTimeout(()=>location.reload(),20000)};
 x.onerror=()=>{m.className='msg er';m.textContent='Falha no envio. Tente novamente.'};x.send(fd);};

// LDR ao vivo e calibracao
const L={vivo:false,on:null,off:null,esc:null,claro:null};
const pc=v=>Math.max(0,Math.min(100,v/4095*100));
function ldrUI(v,luz,on,off){
 $('lmk').style.left=pc(v)+'%';$('lon').style.left=pc(on)+'%';$('loff').style.left=pc(off)+'%';
 $('ldrvivo').textContent=v;$('lonv').textContent=on;$('loffv').textContent=off;
 $('pq').textContent=luz?'ABERTA':'FECHADA';$('pq').className='pt'+(luz?' ab':'');$('pt2').textContent=luz?'Luz detectada pelo LDR':'Sem luz detectada';
 if(L.on!==on||L.off!==off){L.on=on;L.off=off;if(document.activeElement.tagName!='INPUT'&&L.esc==null){$('iOn').value=on;$('iOff').value=off;}}
}
async function lerLdr(){try{const d=await (await fetch('/ldr',{cache:'no-store'})).json();L.vivo=true;ldrUI(d.ldr,d.luz,d.on,d.off);return d.ldr}catch(e){return null}}
const espera=ms=>new Promise(r=>setTimeout(r,ms));
function msgCal(t,cl){const m=$('calm');m.className='msg'+(cl?' '+cl:'');m.textContent=t;}
async function medir(qual){
 const bt=$(qual=='esc'?'bEsc':'bClaro'),out=$(qual=='esc'?'vEsc':'vClaro');bt.disabled=true;let soma=0,n=0;
 for(let i=0;i<5;i++){out.textContent='medindo '+(i+1)+'/5';const v=await lerLdr();if(v!=null){soma+=v;n++}await espera(1000);}
 bt.disabled=false;if(!n){out.textContent='sem resposta';return}
 const m=Math.round(soma/n);L[qual]=m;out.textContent='= '+m;
 const mk=$(qual=='esc'?'cEsc':'cClaro');mk.hidden=false;mk.style.left=pc(m)+'%';sugerir();}
function sugerir(){
 if(L.esc==null||L.claro==null){msgCal('Realize as duas medições.');return}
 const d=L.claro-L.esc;
 if(d<300){msgCal('Diferença pequena entre escuro e claro ('+d+'). Reposicione o LDR próximo à entrada de luz ou verifique a ligação e meça novamente.','er');return}
 $('iOn').value=Math.round(L.esc+d*0.5);$('iOff').value=Math.round(L.esc+d*0.3);
 msgCal('Limiares sugeridos: abertura em 50 % e fechamento em 30 % do intervalo medido. Confirme em "Salvar no equipamento".');}
async function salvarLdr(corpo){
 try{const r=await fetch('/ldr',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:corpo});
  const t=await r.text();if(!r.ok){msgCal(t,'er');return}
  const d=JSON.parse(t);ldrUI(d.ldr,d.luz,d.on,d.off);$('iOn').value=d.on;$('iOff').value=d.off;
  msgCal('Salvo no equipamento: aberta acima de '+d.on+', fechada abaixo de '+d.off+'. Válido imediatamente.','ok');}
 catch(e){msgCal('Sem comunicação com o equipamento.','er')}}
$('bEsc').onclick=()=>medir('esc');$('bClaro').onclick=()=>medir('claro');
$('bSalvar').onclick=()=>{const on=+$('iOn').value,off=+$('iOff').value;
 if(!(off>=0&&on<=4095&&off<on)){msgCal('O limiar de fechamento deve ser menor que o de abertura (0 a 4095).','er');return}
 salvarLdr('on='+on+'&off='+off);};
$('bPadrao').onclick=()=>{if(confirm('Restaurar os limiares padrão do firmware?')){L.esc=L.claro=null;$('cEsc').hidden=$('cClaro').hidden=true;$('vEsc').textContent=$('vClaro').textContent='';salvarLdr('padrao=1');}};

// Zerar dados / novo ensaio
$('bZerar').onclick=async()=>{
 const plan=$('zPlan').checked;
 if(!confirm('Apagar os dados de teste e iniciar um novo ensaio?\n\n'+(plan?'A aba Registros da planilha será arquivada e uma nova será criada.\n':'')+'O equipamento será reiniciado.'))return;
 const b=$('bZerar'),m=$('zm');b.disabled=true;m.className='msg';m.textContent='Enviando pedido...';
 try{const r=await fetch('/zerar',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'planilha='+(plan?1:0)});
  m.textContent=await r.text();}catch(e){m.textContent='Pedido enviado.';}
 hist=[];try{localStorage.removeItem(LS)}catch(e){};desenhar();const t0=Date.now();
 const vigia=setInterval(async()=>{
  const s=Math.round((Date.now()-t0)/1000);
  try{const d=await (await fetch('/status',{cache:'no-store'})).json();
   if(d.uptime<s+5){clearInterval(vigia);m.className='msg ok';m.textContent='Concluído. Novo ensaio iniciado; recarregando a página.';setTimeout(()=>location.reload(),1500);return}
  }catch(e){}
  m.textContent='Aguardando reinicialização do equipamento: '+s+' s'+(plan?' (arquivando planilha)':'');
  if(s>120){clearInterval(vigia);m.className='msg er';m.textContent='O equipamento não respondeu em 2 min. Verifique o monitor serial e recarregue a página.';b.disabled=false;}
 },2000);
};

// Perfil do produto
let PF=null;
function pfMsg(t,cl){const m=$('pfm');m.className='msg'+(cl?' '+cl:'');m.textContent=t;}
function pfUI(d){PF=d;const sel=$('pfSel');
 sel.innerHTML=d.perfis.map(p=>`<option value="${p.id}">${p.nome} (${nf(p.tmin,0)} a ${nf(p.tmax,0)} °C)</option>`).join('')+'<option value="0">Personalizado</option>';
 sel.value=d.id;$('pfMin').value=d.tmin;$('pfMax').value=d.tmax;
 const off=d.arme<=-99;$('pfOff').checked=off;$('pfArme').disabled=off;$('pfArme').value=off?'':d.arme;pfTrava();}
function pfTrava(){const id=+$('pfSel').value,p=PF&&PF.perfis.find(x=>x.id==id);
 $('pfMin').disabled=$('pfMax').disabled=id!=0;if(p){$('pfMin').value=p.tmin;$('pfMax').value=p.tmax;}}
async function carregarPerfil(){try{pfUI(await (await fetch('/perfil',{cache:'no-store'})).json())}catch(e){}}
$('pfSel').onchange=pfTrava;
$('pfOff').onchange=()=>{$('pfArme').disabled=$('pfOff').checked;if(!$('pfOff').checked&&$('pfArme').value==='')$('pfArme').value=(+$('pfMax').value-2).toFixed(1);};
async function pfEnviar(corpo){
 try{const r=await fetch('/perfil',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:corpo});
  const t=await r.text();if(!r.ok){pfMsg(t,'er');return}
  pfUI(JSON.parse(t));pfMsg('Perfil salvo no equipamento e aplicado na hora: '+PF.nome+', '+nf(PF.tmin,1)+' a '+nf(PF.tmax,1)+' °C.','ok');atualizar();}
 catch(e){pfMsg('Sem comunicação com o equipamento.','er')}}
$('pfSalvar').onclick=()=>{const id=+$('pfSel').value,mi=+$('pfMin').value,ma=+$('pfMax').value,off=$('pfOff').checked,ar=off?-100:+$('pfArme').value;
 if(!(mi<ma)){pfMsg('A temperatura mínima precisa ser menor que a máxima.','er');return}
 if(!off&&!(ar<=ma-0.5)){pfMsg('O bloqueio do ciclo normal precisa ficar pelo menos 0,5 °C abaixo do limite máximo ('+nf(ma,1)+' °C). Acima dele o alerta preditivo nunca sai.','er');return}
 if(!confirm('Aplicar o perfil agora? Os alarmes passam a usar a nova faixa imediatamente.'))return;
 pfEnviar('id='+id+'&tmin='+mi+'&tmax='+ma+'&arme='+ar);};
$('pfPadrao').onclick=()=>{if(confirm('Voltar ao perfil definido no firmware (config.h)?'))pfEnviar('padrao=1');};

carregarLocal();
atualizar().then(()=>{mesclar([]);desenhar();historico();});setInterval(atualizar,5000);
carregarPerfil();
setInterval(()=>{if(!document.hidden)lerLdr()},1000);
</script></body></html>)rawliteral";
