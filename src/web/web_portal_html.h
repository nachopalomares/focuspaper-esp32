#pragma once

// Compact, zero-dependency, offline-first HTML/CSS/JS portal served identically
// by the Mac simulator (localhost:8080) and the Heltec Wireless Paper local Wi-Fi server.
static const char WEB_PORTAL_HTML[] = R"HTML(<!doctype html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>FocusPaper — Panel Local</title>
<style>
:root{--bg:#f4f2ec;--card:#fffdf8;--ink:#181817;--muted:#68665f;--line:#d8d4c8;--err:#9b1c1c}
*{box-sizing:border-box}
body{margin:0;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--ink);line-height:1.45}
.wrap{max-width:760px;margin:0 auto;padding:20px 16px 48px}
header{display:flex;justify-content:space-between;align-items:flex-end;gap:12px;border-bottom:2px solid var(--ink);padding-bottom:12px;margin-bottom:18px;flex-wrap:wrap}
h1{margin:0;font-size:1.35rem;letter-spacing:-.02em}
.sub{font-size:.85rem;color:var(--muted)}
.pills{display:flex;gap:8px;flex-wrap:wrap;margin-top:8px}
.pill{border:1px solid var(--line);background:var(--card);padding:4px 10px;border-radius:99px;font-size:.8rem}
nav{display:flex;gap:6px;margin-bottom:18px;flex-wrap:wrap}
nav button{border:1.5px solid var(--ink);background:transparent;color:var(--ink);padding:8px 13px;border-radius:8px;cursor:pointer;font-weight:600;font-size:.86rem}
nav button.active{background:var(--ink);color:var(--card)}
.card{background:var(--card);border:1.5px solid var(--line);border-radius:12px;padding:16px;margin-bottom:14px}
.card h2{margin:0 0 12px;font-size:1rem}
.row{display:flex;gap:10px;align-items:center;flex-wrap:wrap}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px}
#tab-device .grid{grid-template-columns:repeat(auto-fit,minmax(220px,1fr));align-items:end}
label{display:flex;flex-direction:column;gap:4px;font-size:.82rem;color:var(--muted);font-weight:600}
.chk{flex-direction:row;align-items:center;gap:6px;font-weight:500;font-size:.78rem;color:var(--muted)}
input,select{padding:8px 10px;border:1.5px solid var(--line);border-radius:8px;background:#fff;color:var(--ink);font-size:.92rem}
select{width:100%}
input:not([type=checkbox]):not([type=radio]){max-width:100%}
input:focus,select:focus{outline:none;border-color:var(--ink)}
.pw-wrap{display:flex;gap:6px;align-items:center}
.pw-wrap input{flex:1;min-width:0}
.btn{border:1.5px solid var(--ink);background:var(--ink);color:var(--card);padding:8px 14px;border-radius:8px;cursor:pointer;font-weight:600;font-size:.86rem}
.btn.sec{background:transparent;color:var(--ink)}
.btn.sm{padding:5px 9px;font-size:.78rem}
.item{display:flex;align-items:center;justify-content:space-between;gap:10px;padding:10px 0;border-bottom:1px solid var(--line)}
.item:last-child{border-bottom:none}
.done{text-decoration:line-through;color:var(--muted)}
.toast{position:fixed;bottom:18px;right:18px;max-width:calc(100vw - 36px);background:var(--ink);color:var(--card);padding:10px 14px;border-radius:8px;font-size:.85rem;opacity:0;transition:opacity .2s;pointer-events:none;z-index:10}
.toast.err{background:var(--err)}
.toast.show{opacity:1}
.bars{display:flex;align-items:flex-end;gap:10px;height:130px;padding:12px 6px 4px;border-bottom:1.5px solid var(--ink)}
.bar-col{flex:1;display:flex;flex-direction:column;align-items:center;gap:4px;height:100%;justify-content:flex-end}
.bar{width:100%;max-width:34px;background:var(--ink);border-radius:4px 4px 0 0;min-height:3px}
table{width:100%;border-collapse:collapse;font-size:.84rem}
th,td{padding:6px 8px;border-bottom:1px solid var(--line);text-align:left}
th{color:var(--muted);font-weight:600;font-size:.78rem}
td.num,th.num{text-align:right}
.hidden{display:none}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <h1>FocusPaper · Heltec 2.13"</h1>
      <div class="sub">Panel local (Heltec Wireless Paper · 1500 mAh)</div>
    </div>
    <div class="pills" id="statusPills"></div>
  </header>

  <nav>
    <button class="active" onclick="showTab('pomodoro',this)">Pomodoro</button>
    <button onclick="showTab('tasks',this)">Tareas</button>
    <button onclick="showTab('deadlines',this)">Entregas</button>
    <button onclick="showTab('quotes',this)">Frases</button>
    <button onclick="showTab('stats',this)">Estadísticas</button>
    <button onclick="showTab('device',this)">Dispositivo</button>
  </nav>

  <section id="tab-pomodoro">
    <div class="card">
      <h2>Perfiles de Pomodoro y Flowtime</h2>
      <div id="profileList"></div>
      <div class="row" style="margin-top:12px">
        <button class="btn sec sm" onclick="addProfile()">+ Añadir perfil</button>
        <button class="btn" onclick="saveConfig()">Guardar perfiles</button>
        <button class="btn sec" onclick="triggerAction('start_focus')">Lanzar Pomodoro</button>
        <button class="btn sec" onclick="triggerAction('start_warmup')">Arranque 5 min</button>
        <button class="btn sec" onclick="triggerAction('start_flowtime')">Lanzar Flowtime</button>
      </div>
    </div>
  </section>

  <section id="tab-tasks" class="hidden">
    <div class="card">
      <h2>Tareas de hoy</h2>
      <div class="row" style="margin-bottom:12px">
        <input id="newTask" style="flex:1;min-width:160px" maxlength="120" placeholder="Ej. Resumir tema 5 de sistemas..." onkeydown="if(event.key==='Enter')addTask()">
        <input id="newTaskSubject" style="width:96px" maxlength="8" autocapitalize="characters" autocorrect="off" autocomplete="off" placeholder="Asig. (SO)" title="Asignatura opcional (máx. 8 caracteres)">
        <input id="newTaskTarget" type="number" min="0" max="20" style="width:82px" placeholder="Meta p" title="Meta de pomodoros (0-20)">
        <button class="btn" onclick="addTask()">Añadir</button>
        <button class="btn sec" onclick="syncCalendar()">Sincronizar Google Tasks</button>
      </div>
      <div id="taskList"></div>
    </div>
  </section>

  <section id="tab-deadlines" class="hidden">
    <div class="card">
      <h2>Exámenes y entregas (cuenta atrás)</h2>
      <div class="grid" style="margin-bottom:10px">
        <label>Nombre del examen / entrega<input id="newDlTitle" maxlength="120" placeholder="Ej. Examen Sistemas"></label>
        <label>Fecha objetivo<input type="date" id="newDlDate"></label>
      </div>
      <div class="row" style="margin-bottom:12px">
        <button class="btn" onclick="addDeadline()">Añadir entrega</button>
        <button class="btn sec" onclick="syncCalendar()">Sincronizar Apple Calendar ahora</button>
      </div>
      <div id="deadlineList"></div>
    </div>
  </section>

  <section id="tab-quotes" class="hidden">
    <div class="card">
      <h2>Frases de presión y motivación</h2>
      <div class="grid" style="margin-bottom:10px">
        <label style="grid-column:1/-1">Frase<input id="newQuoteText" maxlength="240" placeholder="Escribe una frase que te motive o te dé caña para estudiar..."></label>
        <label>Autor / etiqueta<input id="newQuoteAuthor" maxlength="64" placeholder="Ej. Realidad / Séneca"></label>
        <label>Tono de la frase
          <select id="newQuoteTone">
            <option value="tough">Presión / Caña (para empezar)</option>
            <option value="motivate">Motivación / Disciplina</option>
          </select>
        </label>
      </div>
      <div class="row" style="margin-bottom:12px">
        <button class="btn" onclick="addQuote()">Añadir frase</button>
        <button class="btn sec" onclick="triggerAction('next_quote')">Probar siguiente en pantalla</button>
      </div>
      <div id="quoteList"></div>
    </div>
  </section>

  <section id="tab-stats" class="hidden">
    <div class="card">
      <h2>Resumen y racha</h2>
      <div class="grid" id="statsKpis" style="margin-bottom:14px"></div>
      <div class="bars" id="statsBars"></div>
      <div id="subjectSummary" style="margin-top:16px"></div>
      <div class="row" style="margin-top:14px;justify-content:space-between">
        <button class="btn sec sm" onclick="exportCsv()">Exportar CSV</button>
        <button class="btn sec sm" onclick="if(confirm('¿Reiniciar estadísticas?'))triggerAction('reset_stats')">Reiniciar</button>
      </div>
    </div>
  </section>

  <section id="tab-device" class="hidden">
    <div class="card">
      <h2>Energía, Sync nocturna (NTP) y Wi-Fi</h2>
      <div class="sub" id="batTelemetry" style="margin-bottom:10px"></div>
      <div class="grid">
        <label>Objetivo diario (sesiones)<input type="number" id="dailyGoal" min="1" max="24"></label>
        <label>Rotación de frases en reposo
          <select id="idleRefresh">
            <option value="15">Cada 15 min (~3 meses)</option>
            <option value="30">Cada 30 min (4-6 meses)</option>
            <option value="60">Cada 60 min (6+ meses)</option>
          </select>
        </label>
        <label>Modo de frases en Inicio
          <select id="quoteMode">
            <option value="0">Automático (caña si llevas 0 hoy, luego motiva)</option>
            <option value="1">Solo presión / caña</option>
            <option value="2">Solo motivación</option>
          </select>
        </label>
        <label>Auto-apagado Wi-Fi (min)<input type="number" id="webTimeout" min="1" max="30"></label>
        <label>Aviso postura / mandíbula
          <select id="postureMin">
            <option value="0">Desactivado</option>
            <option value="5">Cada 5 min</option>
            <option value="10">Cada 10 min (recomendado)</option>
            <option value="15">Cada 15 min</option>
          </select>
        </label>
        <label>Margen de racha (días libres)
          <select id="streakGrace">
            <option value="0">0 días (estricto diario)</option>
            <option value="1">1 día libre (recomendado)</option>
            <option value="2">2 días (fin de semana)</option>
          </select>
        </label>
        <label>Auto-hibernación (Fin de jornada)
          <select id="autoHibMin">
            <option value="0">Solo manual</option>
            <option value="60">Tras 1 hora sin uso</option>
            <option value="120">Tras 2 horas (recomendado)</option>
            <option value="240">Tras 4 horas</option>
          </select>
        </label>
        <label>Sync nocturna NTP (~3s/día)
          <select id="nightlySync">
            <option value="true">Activada (hora exacta)</option>
            <option value="false">Desactivada</option>
          </select>
        </label>
        <label>Hora sync nocturna (0-23h)<input type="number" id="nightlyHour" min="0" max="23"></label>
        <label>Auto-sync diurno (08–23h)
          <select id="autoSyncHours">
            <option value="0">Solo nocturna</option>
            <option value="2">Cada 2 horas</option>
            <option value="3">Cada 3 horas (recomendado)</option>
            <option value="4">Cada 4 horas</option>
            <option value="6">Cada 6 horas</option>
          </select>
        </label>
        <label>Wi-Fi SSID (para NTP y Calendario)<input id="wifiSsid" maxlength="32" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="Tu red Wi-Fi"></label>
        <label>Wi-Fi Contraseña
          <div class="pw-wrap">
            <input type="password" id="wifiPass" maxlength="64" autocapitalize="none" autocorrect="off" autocomplete="new-password" placeholder="Nueva contraseña Wi-Fi">
            <button type="button" class="btn sec sm" id="togglePwBtn" onclick="toggleWifiPass()">Ver</button>
          </div>
          <label class="chk"><input type="checkbox" id="clearWifiPass"> Borrar clave guardada</label>
        </label>
        <label style="grid-column:1/-1">Apple Calendar URL (webcal:// o https:// .ics)
          <input id="icalUrl" maxlength="512" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="webcal://pXX-caldav.icloud.com/published/2/...">
          <label class="chk"><input type="checkbox" id="clearIcalUrl"> Borrar URL de calendario guardada</label>
        </label>
        <label style="grid-column:1/-1">Filtro calendario (.ics, palabras clave separadas por coma)
          <input id="icalFilter" maxlength="200" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="Examen, Entrega, Parcial">
        </label>
        <label style="grid-column:1/-1">Google Tasks URL (Apps Script https://script.google.com/...)
          <input id="tasksSyncUrl" maxlength="512" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="https://script.google.com/macros/s/.../exec?key=...">
          <label class="chk"><input type="checkbox" id="clearTasksSyncUrl"> Borrar URL de Google Tasks guardada</label>
        </label>
      </div>
      <div class="row" style="margin-top:14px">
        <button class="btn" onclick="saveConfig()">Guardar ajustes</button>
        <button class="btn sec" onclick="syncCalendar(true)">Sincronizar NTP + Calendario + Tareas</button>
        <button class="btn sec" onclick="exportBackup()">Backup JSON</button>
        <button class="btn sec" onclick="document.getElementById('backupFile').click()">Restaurar Backup JSON</button>
        <input type="file" id="backupFile" accept="application/json,.json" class="hidden" onchange="restoreBackup(this)">
      </div>
      <div class="sub" style="margin-top:8px">El backup JSON omite la contraseña Wi-Fi y enmascara las URLs de calendario y Google Tasks por seguridad.</div>
    </div>
    <div class="card">
      <h2>Actualización de firmware (OTA por Wi-Fi)</h2>
      <div class="row">
        <input type="file" id="otaFile" accept=".bin" style="flex:1;min-width:200px">
        <button class="btn" id="otaBtn" onclick="uploadOta()">Subir firmware (.bin)</button>
      </div>
      <div class="sub" id="otaStatus" style="margin-top:8px">Sube .pio/build/heltec_wp_v12/firmware.bin (conserva tus datos en LittleFS).</div>
    </div>
  </section>
</div>
<div class="toast" id="toast"></div>
<script>
let S={config:{profiles:[]},tasks:[],deadlines:[],quotes:[],stats:{history:[]},sensors:{battery_pct:0}};
let toastTimer=null;
let idSeq=0;
function nextId(arr){const m=(arr||[]).reduce((a,x)=>Math.max(a,Number(x&&x.id)||0),0);idSeq=Math.max(idSeq+1,m+1);return idSeq;}
function toast(m,isErr){
  const t=document.getElementById('toast');
  t.textContent=m;
  t.classList.toggle('err',!!isErr);
  t.classList.add('show');
  if(toastTimer)clearTimeout(toastTimer);
  toastTimer=setTimeout(()=>{t.classList.remove('show');toastTimer=null;},isErr?3500:2200);
}
function showTab(id,btn){
  document.querySelectorAll('section').forEach(s=>s.classList.add('hidden'));
  document.getElementById('tab-'+id).classList.remove('hidden');
  document.querySelectorAll('nav button').forEach(b=>b.classList.remove('active'));
  btn.classList.add('active');
}
function toggleWifiPass(){
  const inp=document.getElementById('wifiPass');
  const btn=document.getElementById('togglePwBtn');
  if(inp.type==='password'){inp.type='text';btn.textContent='Ocultar';}
  else{inp.type='password';btn.textContent='Ver';}
}
async function apiPost(url,payload){
  const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/json','X-FocusPaper':'1'},body:JSON.stringify(payload)});
  let data={};try{data=await r.json();}catch(_){}
  if(!r.ok)throw new Error(data.error||('Error HTTP '+r.status));
  return data;
}
async function loadAll(){
  try{
    const r=await fetch('/api/state',{cache:'no-store'});
    let data={};try{data=await r.json();}catch(_){}
    if(!r.ok)throw new Error(data.error||('Error HTTP '+r.status));
    S=data;
    renderAll();
  }catch(e){
    toast('No se pudo cargar el estado: '+(e.message||'sin conexión'),true);
  }
}
function fmtDayKey(k){const s=String(k);return s.length===8?`${s.slice(6,8)}/${s.slice(4,6)}/${s.slice(0,4)}`:s;}
function fmtDayIso(k){const s=String(k);return s.length===8?`${s.slice(0,4)}-${s.slice(4,6)}-${s.slice(6,8)}`:s;}
function daysUntilKey(target,now){
  const a=String(target),b=String(now);
  if(a.length!==8||b.length!==8)return null;
  const ty=+a.slice(0,4),tm=+a.slice(4,6),td=+a.slice(6,8);
  const cy=+b.slice(0,4),cm=+b.slice(4,6),cd=+b.slice(6,8);
  return Math.round((Date.UTC(ty,tm-1,td)-Date.UTC(cy,cm-1,cd))/86400000);
}
function renderAll(){
  const cfg=S.config||{};
  const stats=S.stats||{};
  const sens=S.sensors||{};
  const timeOk=!!sens.time_synced&&Number(S.day_key)>=20200101;
  const profiles=Array.isArray(cfg.profiles)?cfg.profiles:[];
  const tasks=Array.isArray(S.tasks)?S.tasks:[];
  const deadlines=Array.isArray(S.deadlines)?S.deadlines:[];
  const quotes=Array.isArray(S.quotes)?S.quotes:[];
  const history=Array.isArray(stats.history)?stats.history:[];

  const p=document.getElementById('statusPills');
  const datePill=timeOk?`<span class="pill">${fmtDayKey(S.day_key)}</span>`:'<span class="pill">Sin hora NTP</span>';
  const batPct=Number(sens.battery_pct??100);
  const batPill=batPct<100?`<span class="pill">Bat ${batPct}%</span>`:'';
  p.innerHTML=`${datePill}${batPill}<span class="pill">Racha ${stats.current_streak_days??0}d</span><span class="pill">Hoy ${S.today_sessions??0}/${cfg.daily_goal_sessions??6}</span>`;
  const batTel=document.getElementById('batTelemetry');
  if(batTel){
    const bv=(typeof sens.battery_v==='number'&&Number.isFinite(sens.battery_v))?sens.battery_v.toFixed(2)+' V':'-- V';
    batTel.textContent=`Batería: ${batPct}% (${bv})`;
  }
  // Profiles
  const pl=document.getElementById('profileList');
  pl.innerHTML=profiles.map((pr,i)=>`
    <div class="item" style="flex-wrap:wrap">
      <label style="flex-direction:row;align-items:center;gap:6px;color:var(--ink)">
        <input type="radio" name="activeProf" ${i===cfg.active_profile_idx?'checked':''} onchange="S.config.active_profile_idx=${i}">
        <input value="${esc(pr.name)}" maxlength="64" style="width:110px" onchange="S.config.profiles[${i}].name=this.value">
      </label>
      <div class="row">
        <label>Focus<input type="number" min="1" max="180" style="width:64px" value="${pr.focus_min}" onchange="S.config.profiles[${i}].focus_min=+this.value"></label>
        <label>Corto<input type="number" min="1" max="60" style="width:60px" value="${pr.short_break_min}" onchange="S.config.profiles[${i}].short_break_min=+this.value"></label>
        <label>Largo<input type="number" min="1" max="90" style="width:60px" value="${pr.long_break_min}" onchange="S.config.profiles[${i}].long_break_min=+this.value"></label>
        <label>Ciclos<input type="number" min="1" max="12" style="width:56px" value="${pr.cycles_before_long}" onchange="S.config.profiles[${i}].cycles_before_long=+this.value"></label>
        ${profiles.length>1?`<button class="btn sec sm" onclick="S.config.profiles.splice(${i},1);if(S.config.active_profile_idx>=S.config.profiles.length)S.config.active_profile_idx=0;renderAll()">×</button>`:''}
      </div>
    </div>`).join('');
  // Device settings
  document.getElementById('dailyGoal').value=cfg.daily_goal_sessions??6;
  document.getElementById('idleRefresh').value=String(cfg.idle_refresh_min??30);
  document.getElementById('quoteMode').value=String(cfg.quote_mode??0);
  document.getElementById('webTimeout').value=cfg.web_timeout_min??5;
  document.getElementById('postureMin').value=String(cfg.posture_reminder_min??10);
  document.getElementById('streakGrace').value=String(cfg.streak_grace_days??1);
  document.getElementById('autoHibMin').value=String(cfg.auto_hibernate_min??120);
  document.getElementById('nightlySync').value=String(!!cfg.nightly_sync_enabled);
  document.getElementById('nightlyHour').value=cfg.nightly_sync_hour??4;
  document.getElementById('autoSyncHours').value=String(cfg.auto_sync_interval_hours??3);
  document.getElementById('wifiSsid').value=cfg.wifi_ssid||'';
  const pw=document.getElementById('wifiPass');
  pw.value='';
  pw.placeholder=cfg.wifi_password_set?'•••••• (guardada)':'Nueva contraseña Wi-Fi';
  document.getElementById('clearWifiPass').checked=false;
  const iu=document.getElementById('icalUrl');
  iu.value='';
  iu.placeholder=cfg.ical_url_set?(cfg.ical_url||'URL guardada'):'webcal://pXX-caldav.icloud.com/published/2/...';
  document.getElementById('clearIcalUrl').checked=false;
  document.getElementById('icalFilter').value=cfg.ical_filter_keywords||'';
  const ts=document.getElementById('tasksSyncUrl');
  ts.value='';
  ts.placeholder=cfg.tasks_sync_url_set?(cfg.tasks_sync_url||'URL guardada'):'https://script.google.com/macros/s/.../exec?key=...';
  document.getElementById('clearTasksSyncUrl').checked=false;
  // Tasks
  const tl=document.getElementById('taskList');
  tl.innerHTML=tasks.length?tasks.map((t,i)=>{
    const subj=(t.subject||'').trim();
    const cp=t.completed_pomodoros||0;
    const tp=t.target_pomodoros||0;
    const pTxt=tp>0?`${cp}/${tp}p`:(cp?`${cp}p`:'');
    return `
    <div class="item">
      <label style="flex-direction:row;align-items:center;gap:8px;color:var(--ink);font-weight:500;flex-wrap:wrap">
        <input type="checkbox" ${t.done?'checked':''} onchange="S.tasks[${i}].done=this.checked;saveTasks()">
        ${subj?`<span class="pill">[${esc(subj)}]</span>`:''}
        <span class="${t.done?'done':''}">${esc(t.title)}</span>
        ${t.sync_id?'<span class="pill">Google</span>':''}
        ${(t.done&&t.sync_id)?'<span class="pill">Sync pendiente</span>':''}
        ${pTxt?`<span class="pill">${pTxt}</span>`:''}
      </label>
      <button class="btn sec sm" onclick="S.tasks.splice(${i},1);saveTasks()">Borrar</button>
    </div>`;}).join(''):'<div class="sub">No hay tareas todavía.</div>';
  // Deadlines
  const dl=document.getElementById('deadlineList');
  dl.innerHTML=deadlines.length?deadlines.map((d,i)=>{
    let badge=' <span class="pill">--d</span>';
    if(timeOk){
      const diff=daysUntilKey(d.target_day_key,S.day_key);
      if(diff!==null){
        const lbl=diff<0?'Pasada':diff===0?'¡HOY!':diff===1?'Mañana':`Faltan ${diff} días`;
        badge=` <span class="pill">${lbl}</span>`;
      }
    }
    const src=d.from_ics?'Apple Calendar':'Manual';
    return `
    <div class="item">
      <div><strong>${esc(d.title)}</strong>${badge}<div class="sub">${src}</div></div>
      <button class="btn sec sm" onclick="S.deadlines.splice(${i},1);saveDeadlines()">Borrar</button>
    </div>`;}).join(''):'<div class="sub">No hay exámenes ni entregas configuradas.</div>';
  // Quotes
  const ql=document.getElementById('quoteList');
  ql.innerHTML=quotes.map((q,i)=>`
    <div class="item">
      <div><span class="pill" style="margin-right:6px">${q.tone==='tough'?'Caña':'Motiva'}</span><strong>“${esc(q.text)}”</strong><div class="sub">— ${esc(q.author||'Anónimo')}</div></div>
      ${quotes.length>1?`<button class="btn sec sm" onclick="S.quotes.splice(${i},1);saveQuotes()">×</button>`:''}
    </div>`).join('');
  // Stats
  const bxp=stats.bonsai_xp||0;
  const bstage=bxp>=700?'Jardín Zen':bxp>=350?'Floración':bxp>=150?'Bonsái':bxp>=50?'Brote':'Semilla';
  const bspecies=['Pino','Cerezo','Arce'][stats.bonsai_species||0]||'Pino';
  const btrees=stats.bonsai_completed_trees||0;
  const bvit=stats.bonsai_vitality??3;
  document.getElementById('statsKpis').innerHTML=`
    <div class="card" style="margin:0"><div class="sub">Racha actual</div><strong style="font-size:1.3rem">${stats.current_streak_days??0} días</strong></div>
    <div class="card" style="margin:0"><div class="sub">Mejor racha</div><strong style="font-size:1.3rem">${stats.best_streak_days??0} días</strong></div>
    <div class="card" style="margin:0"><div class="sub">Total sesiones</div><strong style="font-size:1.3rem">${stats.total_sessions??0}</strong></div>
    <div class="card" style="margin:0"><div class="sub">Tiempo total</div><strong style="font-size:1.3rem">${((stats.total_minutes??0)/60).toFixed(1)} h</strong></div>
    <div class="card" style="margin:0"><div class="sub">Abandonos</div><strong style="font-size:1.3rem">${stats.total_abandoned||0}</strong></div>
    <div class="card" style="margin:0"><div class="sub">Mi Bonsái · ${bspecies}</div><strong style="font-size:1.1rem">${bstage} · ${bxp} XP</strong><div class="sub">Vitalidad: ${bvit}/3</div><div class="sub">Invernadero: ${btrees} ${btrees===1?'árbol':'árboles'}</div></div>`;
  const hist=history.slice(-7);
  const maxS=Math.max(cfg.daily_goal_sessions??6,...hist.map(h=>h.sessions),1);
  const days=['L','M','X','J','V','S','D'];
  document.getElementById('statsBars').innerHTML=hist.length?hist.map(h=>`
    <div class="bar-col"><div class="sub">${h.sessions}</div><div class="bar" style="height:${Math.max(4,Math.round((h.sessions/maxS)*90))}px"></div><div class="sub">${days[h.weekday]||'?'}</div></div>`).join(''):'<div class="sub">Completa tu primera sesión para ver el historial.</div>';
  // Subject summary
  const ssum=buildSubjectSummary();
  const sdiv=document.getElementById('subjectSummary');
  sdiv.innerHTML=ssum.length?`<h3 style="margin:0 0 8px;font-size:.92rem">Resumen por asignatura</h3>
    <table><thead><tr><th>Asignatura</th><th class="num">Tareas</th><th class="num">Pom.</th><th class="num">Min est.</th></tr></thead>
    <tbody>${ssum.map(r=>`<tr><td>${esc(r.subject)}</td><td class="num">${r.done}/${r.tasks}</td><td class="num">${r.target>0?`${r.pomodoros}/${r.target}`:r.pomodoros}</td><td class="num">${r.minutes}</td></tr>`).join('')}</tbody></table>`:'';
}
function buildSubjectSummary(){
  const cfg=S.config||{};
  const profiles=Array.isArray(cfg.profiles)?cfg.profiles:[];
  const prof=profiles[cfg.active_profile_idx]||profiles[0]||{};
  const focusMin=Math.max(1,Number(prof.focus_min)||25);
  const tasks=Array.isArray(S.tasks)?S.tasks:[];
  const map=new Map();
  for(const t of tasks){
    const raw=(t&&t.subject?String(t.subject):'').trim();
    const label=raw||'General';
    const key=label.toUpperCase();
    if(!map.has(key))map.set(key,{subject:label,tasks:0,done:0,pomodoros:0,target:0,minutes:0});
    const row=map.get(key);
    row.tasks+=1;
    if(t.done)row.done+=1;
    const p=Math.max(0,Number(t.completed_pomodoros)||0);
    const tg=Math.max(0,Number(t.target_pomodoros)||0);
    row.pomodoros+=p;
    row.target+=tg;
    row.minutes+=p*focusMin;
  }
  return Array.from(map.values()).sort((a,b)=>b.pomodoros-a.pomodoros||b.tasks-a.tasks||a.subject.localeCompare(b.subject));
}
function esc(s){return String(s).replace(/[&<>"']/g,m=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m]));}
function csvCell(v){let s=String(v??'');if(/^[=+\-@\t\r]/.test(s))s="'"+s;return /[",\n\r]/.test(s)?`"${s.replace(/"/g,'""')}"`:s;}
function downloadBlob(blob,filename){
  const url=URL.createObjectURL(blob);
  const a=document.createElement('a');
  a.href=url;a.download=filename;a.rel='noopener';
  document.body.appendChild(a);a.click();a.remove();
  setTimeout(()=>URL.revokeObjectURL(url),1000);
}
function addProfile(){
  if(!Array.isArray(S.config.profiles))S.config.profiles=[];
  if(S.config.profiles.length>=8){toast('Máximo 8 perfiles',true);return;}
  S.config.profiles.push({name:'Nuevo',focus_min:30,short_break_min:5,long_break_min:15,cycles_before_long:4});
  renderAll();
}
async function saveConfig(){
  const dg=parseInt(document.getElementById('dailyGoal').value,10);
  const ir=parseInt(document.getElementById('idleRefresh').value,10);
  const qm=parseInt(document.getElementById('quoteMode').value,10);
  const wt=parseInt(document.getElementById('webTimeout').value,10);
  const pm=parseInt(document.getElementById('postureMin').value,10);
  const sg=parseInt(document.getElementById('streakGrace').value,10);
  const ah=parseInt(document.getElementById('autoHibMin').value,10);
  const nh=parseInt(document.getElementById('nightlyHour').value,10);
  const ash=parseInt(document.getElementById('autoSyncHours').value,10);
  const payload={
    active_profile_idx:S.config.active_profile_idx??0,
    daily_goal_sessions:Number.isFinite(dg)?dg:6,
    idle_refresh_min:Number.isFinite(ir)?ir:30,
    quote_mode:Number.isFinite(qm)?qm:0,
    web_timeout_min:Number.isFinite(wt)?wt:5,
    posture_reminder_min:Number.isFinite(pm)?pm:10,
    streak_grace_days:Number.isFinite(sg)?sg:1,
    auto_hibernate_min:Number.isFinite(ah)?ah:120,
    nightly_sync_enabled:document.getElementById('nightlySync').value==='true',
    nightly_sync_hour:(Number.isFinite(nh)&&nh>=0&&nh<=23)?nh:4,
    auto_sync_interval_hours:(Number.isFinite(ash)&&ash>=0&&ash<=24)?ash:3,
    ical_filter_keywords:document.getElementById('icalFilter').value.trim(),
    wifi_ssid:document.getElementById('wifiSsid').value,
    profiles:S.config.profiles||[]
  };
  const clearPw=document.getElementById('clearWifiPass').checked;
  const newPw=document.getElementById('wifiPass').value;
  if(clearPw)payload.clear_wifi_password=true;
  else if(newPw.length>0)payload.wifi_password=newPw;

  const clearIu=document.getElementById('clearIcalUrl').checked;
  const newIu=document.getElementById('icalUrl').value.trim();
  if(clearIu)payload.clear_ical_url=true;
  else if(newIu.length>0)payload.ical_url=newIu;

  const clearTs=document.getElementById('clearTasksSyncUrl').checked;
  const newTs=document.getElementById('tasksSyncUrl').value.trim();
  if(clearTs)payload.clear_tasks_sync_url=true;
  else if(newTs.length>0)payload.tasks_sync_url=newTs;

  try{
    await apiPost('/api/config',payload);
    toast('Configuración guardada');
    await loadAll();
    return true;
  }catch(e){
    toast('Error al guardar ajustes: '+e.message,true);
    return false;
  }
}
async function addTask(){
  const inp=document.getElementById('newTask');const title=inp.value.trim();if(!title)return;
  if(!Array.isArray(S.tasks))S.tasks=[];
  if(S.tasks.length>=40){toast('Máximo 40 tareas',true);return;}
  const subjInp=document.getElementById('newTaskSubject');
  const tgtInp=document.getElementById('newTaskTarget');
  const subject=Array.from(subjInp.value.trim()).slice(0,8).join('');
  const tg=parseInt(tgtInp.value,10);
  const target_pomodoros=(Number.isFinite(tg)&&tg>=0)?Math.min(20,tg):0;
  S.tasks.push({id:nextId(S.tasks),title,subject,done:false,completed_pomodoros:0,target_pomodoros});
  inp.value='';subjInp.value='';tgtInp.value='';
  await saveTasks();
}
async function saveTasks(){
  try{
    await apiPost('/api/tasks',S.tasks);
    toast('Tareas actualizadas');
    await loadAll();
  }catch(e){
    toast('Error al guardar tareas: '+e.message,true);
    await loadAll();
  }
}
async function addDeadline(){
  const t=document.getElementById('newDlTitle');const d=document.getElementById('newDlDate');
  if(!t.value.trim()||!d.value)return;
  if(!Array.isArray(S.deadlines))S.deadlines=[];
  if(S.deadlines.length>=40){toast('Máximo 40 entregas',true);return;}
  const key=Number(d.value.replace(/-/g,''));
  S.deadlines.push({id:nextId(S.deadlines),title:t.value.trim(),target_day_key:key});
  t.value='';d.value='';await saveDeadlines();
}
async function saveDeadlines(){
  try{
    await apiPost('/api/deadlines',S.deadlines);
    toast('Entregas actualizadas');
    await loadAll();
  }catch(e){
    toast('Error al guardar entregas: '+e.message,true);
    await loadAll();
  }
}
async function addQuote(){
  const t=document.getElementById('newQuoteText');const a=document.getElementById('newQuoteAuthor');
  const tone=document.getElementById('newQuoteTone').value||'tough';
  if(!t.value.trim())return;
  if(!Array.isArray(S.quotes))S.quotes=[];
  if(S.quotes.length>=60){toast('Máximo 60 frases',true);return;}
  S.quotes.push({text:t.value.trim(),author:a.value.trim()||(tone==='tough'?'Sin excusas':'Anónimo'),tone});t.value='';a.value='';await saveQuotes();
}
async function saveQuotes(){
  try{
    await apiPost('/api/quotes',S.quotes);
    toast('Frases actualizadas');
    await loadAll();
  }catch(e){
    toast('Error al guardar frases: '+e.message,true);
    await loadAll();
  }
}
async function triggerAction(name){
  try{
    await apiPost('/api/action',{action:name});
    toast('Acción aplicada');
    await loadAll();
  }catch(e){
    toast('Error: '+e.message,true);
  }
}
async function syncCalendar(saveFirst){
  if(saveFirst){
    const saved=await saveConfig();
    if(!saved)return;
  }
  try{
    await apiPost('/api/action',{action:'sync_now'});
    await loadAll();
    toast('Sincronizado: '+((S.deadlines&&S.deadlines.length)||0)+' entregas · '+((S.tasks&&S.tasks.length)||0)+' tareas');
  }catch(e){
    toast('Fallo al sincronizar: '+e.message,true);
  }
}
function exportCsv(){
  const hist=(S.stats&&Array.isArray(S.stats.history))?S.stats.history:[];
  const rows=['fecha,sesiones,minutos,abandonos',...hist.map(h=>[fmtDayIso(h.day_key),h.sessions,h.focus_minutes,h.abandoned||0].map(csvCell).join(','))];
  const ssum=buildSubjectSummary();
  if(ssum.length){
    rows.push('');
    rows.push('asignatura,tareas,hechas,pomodoros,meta_pomodoros,minutos_est');
    for(const r of ssum){
      rows.push([r.subject,r.tasks,r.done,r.pomodoros,r.target,r.minutes].map(csvCell).join(','));
    }
  }
  downloadBlob(new Blob(['\uFEFF'+rows.join('\n')],{type:'text/csv;charset=utf-8'}),'focuspaper_stats.csv');
}
function exportBackup(){
  downloadBlob(new Blob([JSON.stringify(S,null,2)],{type:'application/json;charset=utf-8'}),'focuspaper_backup.json');
  toast('Backup descargado (credenciales omitidas)');
}
async function restoreBackup(inp){
  const f=inp.files&&inp.files[0];inp.value='';if(!f)return;
  try{
    const txt=await f.text();
    const data=JSON.parse(txt);
    if(!data||typeof data!=='object')throw new Error('JSON inválido');
    if(!confirm('¿Restaurar backup? Los datos actuales se sobrescribirán (la clave Wi-Fi se conserva si no viene incluida).'))return;
    const res=await apiPost('/api/backup',data);
    await loadAll();
    if(res&&res.stats_restored===true)toast('Backup restaurado (incl. estadísticas)');
    else toast('Backup restaurado');
  }catch(e){
    toast('Error al restaurar backup: '+e.message,true);
  }
}
function uploadOta(){
  const inp=document.getElementById('otaFile');
  const status=document.getElementById('otaStatus');
  const btn=document.getElementById('otaBtn');
  const f=inp.files&&inp.files[0];
  if(!f){toast('Selecciona un archivo .bin primero',true);return;}
  if(!f.name.toLowerCase().endsWith('.bin')){toast('El archivo debe ser .bin',true);return;}
  if(!confirm('¿Subir "'+f.name+'" ('+Math.round(f.size/1024)+' KB)? La placa se reiniciará al terminar.'))return;
  btn.disabled=true;
  status.textContent='Subiendo firmware: 0%...';
  const fd=new FormData();
  fd.append('firmware',f,f.name);
  const xhr=new XMLHttpRequest();
  xhr.open('POST','/api/ota',true);
  xhr.setRequestHeader('X-FocusPaper','1');
  xhr.upload.onprogress=e=>{
    if(e.lengthComputable){
      const pct=Math.min(100,Math.round((e.loaded/e.total)*100));
      status.textContent='Subiendo firmware: '+pct+'%...';
    }
  };
  xhr.onload=()=>{
    btn.disabled=false;
    let data={};try{data=JSON.parse(xhr.responseText||'{}');}catch(_){}
    if(xhr.status>=200&&xhr.status<300&&data.ok){
      status.textContent='Actualización completa. Reiniciando FocusPaper...';
      toast('OTA completada, reiniciando');
      inp.value='';
    }else{
      const msg=data.error||('Error HTTP '+xhr.status);
      status.textContent='Error OTA: '+msg;
      toast('Error OTA: '+msg,true);
    }
  };
  xhr.onerror=()=>{
    btn.disabled=false;
    status.textContent='Error de conexión durante la subida OTA.';
    toast('Error de conexión OTA',true);
  };
  xhr.send(fd);
}
document.addEventListener('visibilitychange',()=>{if(!document.hidden&&!['INPUT','SELECT','TEXTAREA'].includes((document.activeElement||{}).tagName))loadAll();});
loadAll();
</script>
</body>
</html>
)HTML";
