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
:root{--bg:#f4f2ec;--card:#fffdf8;--ink:#181817;--muted:#68665f;--line:#d8d4c8}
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
label{display:flex;flex-direction:column;gap:4px;font-size:.82rem;color:var(--muted);font-weight:600}
input,select{padding:8px 10px;border:1.5px solid var(--line);border-radius:8px;background:#fff;color:var(--ink);font-size:.92rem}
input:focus,select:focus{outline:none;border-color:var(--ink)}
.btn{border:1.5px solid var(--ink);background:var(--ink);color:var(--card);padding:8px 14px;border-radius:8px;cursor:pointer;font-weight:600;font-size:.86rem}
.btn.sec{background:transparent;color:var(--ink)}
.btn.sm{padding:5px 9px;font-size:.78rem}
.item{display:flex;align-items:center;justify-content:space-between;gap:10px;padding:10px 0;border-bottom:1px solid var(--line)}
.item:last-child{border-bottom:none}
.done{text-decoration:line-through;color:var(--muted)}
.toast{position:fixed;bottom:18px;right:18px;background:var(--ink);color:var(--card);padding:10px 14px;border-radius:8px;font-size:.85rem;opacity:0;transition:opacity .2s;pointer-events:none}
.toast.show{opacity:1}
.bars{display:flex;align-items:flex-end;gap:10px;height:130px;padding:12px 6px 4px;border-bottom:1.5px solid var(--ink)}
.bar-col{flex:1;display:flex;flex-direction:column;align-items:center;gap:4px;height:100%;justify-content:flex-end}
.bar{width:100%;max-width:34px;background:var(--ink);border-radius:4px 4px 0 0;min-height:3px}
.hidden{display:none}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <h1>FocusPaper · Heltec 2.13"</h1>
      <div class="sub">Panel local (Pala Reader / Wireless Paper · 1500 mAh)</div>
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
        <input id="newTask" style="flex:1" placeholder="Ej. Resumir tema 5 de sistemas..." onkeydown="if(event.key==='Enter')addTask()">
        <button class="btn" onclick="addTask()">Añadir</button>
      </div>
      <div id="taskList"></div>
    </div>
  </section>

  <section id="tab-deadlines" class="hidden">
    <div class="card">
      <h2>Exámenes y entregas (cuenta atrás)</h2>
      <div class="grid" style="margin-bottom:10px">
        <label>Nombre del examen / entrega<input id="newDlTitle" placeholder="Ej. Examen Sistemas"></label>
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
        <label style="grid-column:1/-1">Frase<input id="newQuoteText" placeholder="Escribe una frase que te motive o te dé caña para estudiar..."></label>
        <label>Autor / etiqueta<input id="newQuoteAuthor" placeholder="Ej. Realidad / Séneca"></label>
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
      <div class="row" style="margin-top:14px;justify-content:space-between">
        <button class="btn sec sm" onclick="exportCsv()">Exportar CSV</button>
        <button class="btn sec sm" onclick="if(confirm('¿Reiniciar estadísticas?'))triggerAction('reset_stats')">Reiniciar</button>
      </div>
    </div>
  </section>

  <section id="tab-device" class="hidden">
    <div class="card">
      <h2>Energía, Sync nocturna (NTP) y Wi-Fi</h2>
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
        <label>Wi-Fi SSID (para NTP y Calendario)<input id="wifiSsid" placeholder="Tu red Wi-Fi"></label>
        <label>Wi-Fi Contraseña<input type="password" id="wifiPass" placeholder="••••••••"></label>
        <label style="grid-column:1/-1">Apple Calendar URL (webcal:// o https:// .ics)<input id="icalUrl" placeholder="webcal://pXX-caldav.icloud.com/published/2/..."></label>
      </div>
      <div class="row" style="margin-top:14px">
        <button class="btn" onclick="saveConfig()">Guardar ajustes</button>
        <button class="btn sec" onclick="syncCalendar(true)">Sincronizar NTP + Calendario</button>
        <button class="btn sec" onclick="exportBackup()">Backup JSON</button>
      </div>
    </div>
  </section>
</div>
<div class="toast" id="toast"></div>
<script>
let S={config:{},tasks:[],deadlines:[],quotes:[],stats:{}};
function toast(m){const t=document.getElementById('toast');t.textContent=m;t.classList.add('show');setTimeout(()=>t.classList.remove('show'),2000);}
function showTab(id,btn){document.querySelectorAll('section').forEach(s=>s.classList.add('hidden'));document.getElementById('tab-'+id).classList.remove('hidden');document.querySelectorAll('nav button').forEach(b=>b.classList.remove('active'));btn.classList.add('active');}
async function loadAll(){const r=await fetch('/api/state');S=await r.json();renderAll();}
function fmtDayKey(k){const s=String(k);return s.length===8?`${s.slice(6,8)}/${s.slice(4,6)}/${s.slice(0,4)}`:s;}
function renderAll(){
  const p=document.getElementById('statusPills');
  p.innerHTML=`<span class="pill">Bat ${S.sensors.battery_pct}%</span><span class="pill">Racha ${S.stats.current_streak_days}d</span><span class="pill">Hoy ${S.today_sessions}/${S.config.daily_goal_sessions}</span>`;
  // Profiles
  const pl=document.getElementById('profileList');
  pl.innerHTML=S.config.profiles.map((pr,i)=>`
    <div class="item" style="flex-wrap:wrap">
      <label style="flex-direction:row;align-items:center;gap:6px;color:var(--ink)">
        <input type="radio" name="activeProf" ${i===S.config.active_profile_idx?'checked':''} onchange="S.config.active_profile_idx=${i}">
        <input value="${esc(pr.name)}" style="width:110px" onchange="S.config.profiles[${i}].name=this.value">
      </label>
      <div class="row">
        <label>Focus<input type="number" min="1" max="180" style="width:64px" value="${pr.focus_min}" onchange="S.config.profiles[${i}].focus_min=+this.value"></label>
        <label>Corto<input type="number" min="1" max="60" style="width:60px" value="${pr.short_break_min}" onchange="S.config.profiles[${i}].short_break_min=+this.value"></label>
        <label>Largo<input type="number" min="1" max="90" style="width:60px" value="${pr.long_break_min}" onchange="S.config.profiles[${i}].long_break_min=+this.value"></label>
        <label>Ciclos<input type="number" min="1" max="12" style="width:56px" value="${pr.cycles_before_long}" onchange="S.config.profiles[${i}].cycles_before_long=+this.value"></label>
        ${S.config.profiles.length>1?`<button class="btn sec sm" onclick="S.config.profiles.splice(${i},1);if(S.config.active_profile_idx>=S.config.profiles.length)S.config.active_profile_idx=0;renderAll()">×</button>`:''}
      </div>
    </div>`).join('');
  // Device settings
  document.getElementById('dailyGoal').value=S.config.daily_goal_sessions;
  document.getElementById('idleRefresh').value=String(S.config.idle_refresh_min);
  document.getElementById('quoteMode').value=String(S.config.quote_mode||0);
  document.getElementById('webTimeout').value=S.config.web_timeout_min;
  document.getElementById('postureMin').value=String(S.config.posture_reminder_min??10);
  document.getElementById('streakGrace').value=String(S.config.streak_grace_days??1);
  document.getElementById('autoHibMin').value=String(S.config.auto_hibernate_min??120);
  document.getElementById('nightlySync').value=String(S.config.nightly_sync_enabled);
  document.getElementById('nightlyHour').value=S.config.nightly_sync_hour;
  document.getElementById('wifiSsid').value=S.config.wifi_ssid||'';
  document.getElementById('wifiPass').value=S.config.wifi_password||'';
  document.getElementById('icalUrl').value=S.config.ical_url||'';
  // Tasks
  const tl=document.getElementById('taskList');
  tl.innerHTML=S.tasks.length?S.tasks.map((t,i)=>`
    <div class="item">
      <label style="flex-direction:row;align-items:center;gap:8px;color:var(--ink);font-weight:500">
        <input type="checkbox" ${t.done?'checked':''} onchange="S.tasks[${i}].done=this.checked;saveTasks()">
        <span class="${t.done?'done':''}">${esc(t.title)}</span>
        ${t.completed_pomodoros?`<span class="pill">${t.completed_pomodoros}p</span>`:''}
      </label>
      <button class="btn sec sm" onclick="S.tasks.splice(${i},1);saveTasks()">Borrar</button>
    </div>`).join(''):'<div class="sub">No hay tareas todavía.</div>';
  // Deadlines
  const dl=document.getElementById('deadlineList');
  dl.innerHTML=(S.deadlines&&S.deadlines.length)?S.deadlines.map((d,i)=>`
    <div class="item">
      <div><strong>${esc(d.title)}</strong><div class="sub">Fecha objetivo: ${fmtDayKey(d.target_day_key)}</div></div>
      <button class="btn sec sm" onclick="S.deadlines.splice(${i},1);saveDeadlines()">Borrar</button>
    </div>`).join(''):'<div class="sub">No hay exámenes ni entregas configuradas.</div>';
  // Quotes
  const ql=document.getElementById('quoteList');
  ql.innerHTML=S.quotes.map((q,i)=>`
    <div class="item">
      <div><span class="pill" style="margin-right:6px">${q.tone==='tough'?'Caña':'Motiva'}</span><strong>“${esc(q.text)}”</strong><div class="sub">— ${esc(q.author||'Anónimo')}</div></div>
      ${S.quotes.length>1?`<button class="btn sec sm" onclick="S.quotes.splice(${i},1);saveQuotes()">×</button>`:''}
    </div>`).join('');
  // Stats
  const bxp=S.stats.bonsai_xp||0;
  const bstage=bxp>=700?'Jardín Zen':bxp>=350?'Floración':bxp>=150?'Bonsái':bxp>=50?'Brote':'Semilla';
  let bcnt=0,bm=(S.stats.badges_mask||0)&0xFFF;while(bm){bcnt+=bm&1;bm>>=1;}
  document.getElementById('statsKpis').innerHTML=`
    <div class="card" style="margin:0"><div class="sub">Racha actual</div><strong style="font-size:1.3rem">${S.stats.current_streak_days} días</strong></div>
    <div class="card" style="margin:0"><div class="sub">Mejor racha</div><strong style="font-size:1.3rem">${S.stats.best_streak_days} días</strong></div>
    <div class="card" style="margin:0"><div class="sub">Total sesiones</div><strong style="font-size:1.3rem">${S.stats.total_sessions}</strong></div>
    <div class="card" style="margin:0"><div class="sub">Tiempo total</div><strong style="font-size:1.3rem">${(S.stats.total_minutes/60).toFixed(1)} h</strong></div>
    <div class="card" style="margin:0"><div class="sub">Abandonos</div><strong style="font-size:1.3rem">${S.stats.total_abandoned||0}</strong></div>
    <div class="card" style="margin:0"><div class="sub">Mi Bonsái</div><strong style="font-size:1.1rem">${bstage} · ${bxp} XP</strong><div class="sub">${bcnt}/12 medallas</div></div>`;
  const hist=S.stats.history.slice(-7);
  const maxS=Math.max(S.config.daily_goal_sessions,...hist.map(h=>h.sessions),1);
  const days=['L','M','X','J','V','S','D'];
  document.getElementById('statsBars').innerHTML=hist.length?hist.map(h=>`
    <div class="bar-col"><div class="sub">${h.sessions}</div><div class="bar" style="height:${Math.max(4,Math.round((h.sessions/maxS)*90))}px"></div><div class="sub">${days[h.weekday]||'?'}</div></div>`).join(''):'<div class="sub">Completa tu primera sesión para ver el historial.</div>';
}
function esc(s){return String(s).replace(/[&<>"']/g,m=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m]));}
function addProfile(){S.config.profiles.push({name:'Nuevo',focus_min:30,short_break_min:5,long_break_min:15,cycles_before_long:4});renderAll();}
async function saveConfig(){
  S.config.daily_goal_sessions=+document.getElementById('dailyGoal').value||6;
  S.config.idle_refresh_min=+document.getElementById('idleRefresh').value||30;
  S.config.quote_mode=+document.getElementById('quoteMode').value||0;
  S.config.web_timeout_min=+document.getElementById('webTimeout').value||5;
  S.config.posture_reminder_min=+document.getElementById('postureMin').value;
  S.config.streak_grace_days=+document.getElementById('streakGrace').value;
  S.config.auto_hibernate_min=+document.getElementById('autoHibMin').value;
  S.config.nightly_sync_enabled=document.getElementById('nightlySync').value==='true';
  S.config.nightly_sync_hour=+document.getElementById('nightlyHour').value||4;
  S.config.wifi_ssid=document.getElementById('wifiSsid').value;
  S.config.wifi_password=document.getElementById('wifiPass').value;
  S.config.ical_url=document.getElementById('icalUrl').value.trim();
  await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(S.config)});
  toast('Configuración guardada');loadAll();
}
async function addTask(){
  const inp=document.getElementById('newTask');const title=inp.value.trim();if(!title)return;
  S.tasks.push({id:Date.now()%1000000,title,done:false,completed_pomodoros:0});inp.value='';await saveTasks();
}
async function saveTasks(){
  await fetch('/api/tasks',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(S.tasks)});
  toast('Tareas actualizadas');loadAll();
}
async function addDeadline(){
  const t=document.getElementById('newDlTitle');const d=document.getElementById('newDlDate');
  if(!t.value.trim()||!d.value)return;
  const key=Number(d.value.replace(/-/g,''));
  S.deadlines.push({id:Date.now()%1000000,title:t.value.trim(),target_day_key:key});
  t.value='';d.value='';await saveDeadlines();
}
async function saveDeadlines(){
  await fetch('/api/deadlines',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(S.deadlines)});
  toast('Entregas actualizadas');loadAll();
}
async function addQuote(){
  const t=document.getElementById('newQuoteText');const a=document.getElementById('newQuoteAuthor');
  const tone=document.getElementById('newQuoteTone').value||'tough';
  if(!t.value.trim())return;
  S.quotes.push({text:t.value.trim(),author:a.value.trim()||(tone==='tough'?'Sin excusas':'Anónimo'),tone});t.value='';a.value='';await saveQuotes();
}
async function saveQuotes(){
  await fetch('/api/quotes',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(S.quotes)});
  toast('Frases actualizadas');loadAll();
}
async function triggerAction(name){
  await fetch('/api/action',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:name})});
  toast('Acción aplicada');loadAll();
}
async function syncCalendar(saveFirst){
  if(saveFirst) await saveConfig();
  await fetch('/api/action',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:'sync_now'})});
  await loadAll();
  toast('Sincronizado: '+(S.deadlines?S.deadlines.length:0)+' entregas futuras');
}
function exportCsv(){
  const rows=['fecha,sesiones,minutos,abandonos',...S.stats.history.map(h=>`${h.day_key},${h.sessions},${h.focus_minutes},${h.abandoned||0}`)];
  const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([rows.join('\n')],{type:'text/csv'}));a.download='focuspaper_stats.csv';a.click();
}
function exportBackup(){
  const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify(S,null,2)],{type:'application/json'}));a.download='focuspaper_backup.json';a.click();
}
loadAll();
</script>
</body>
</html>
)HTML";
