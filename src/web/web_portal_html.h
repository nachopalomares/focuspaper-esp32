#pragma once

// Compact, zero-dependency, offline-first HTML/CSS/JS portal served identically
// by the Mac simulator (localhost:8080) and the Heltec Wireless Paper local Wi-Fi server.
static const char WEB_PORTAL_HTML[] = R"FP_HTML(<!doctype html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>FocusPaper — Panel Local</title>
<style>
:root{
  --bg:#f4f2ec;--card:#fffdf8;--soft:#efece3;--ink:#181817;--muted:#5e5c55;
  --line:#d8d4c8;--ok:#1f5e34;--ok-bg:#e6f4ea;--warn:#7a4a00;--warn-bg:#fef3d6;
  --err:#9b1c1c;--err-bg:#fde8e8;
}
*{box-sizing:border-box}
body{margin:0;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--ink);line-height:1.45;-webkit-text-size-adjust:100%}
.wrap{max-width:780px;margin:0 auto;padding:16px 14px 56px}
header{border-bottom:2px solid var(--ink);padding-bottom:12px;margin-bottom:16px}
.hdr-top{display:flex;justify-content:space-between;align-items:flex-start;gap:10px;flex-wrap:wrap}
h1{margin:0;font-size:1.3rem;letter-spacing:-.02em}
.sub{font-size:.82rem;color:var(--muted)}
.pills{display:flex;gap:6px;flex-wrap:wrap;margin-top:10px}
.pill{display:inline-flex;align-items:center;border:1px solid var(--line);background:var(--card);padding:3px 9px;border-radius:99px;font-size:.78rem;font-weight:600;color:var(--ink)}
.pill.accent{background:var(--ink);color:var(--card);border-color:var(--ink)}
.pill.ap{background:var(--warn-bg);color:var(--warn);border-color:#e2c074}
.pill.ok{background:var(--ok-bg);color:var(--ok);border-color:#b2d8be}
.pill.err{background:var(--err-bg);color:var(--err);border-color:#e5b4b4}
nav{display:flex;gap:6px;margin-bottom:16px;flex-wrap:wrap}
nav button{border:1.5px solid var(--ink);background:transparent;color:var(--ink);padding:8px 12px;border-radius:8px;cursor:pointer;font-weight:600;font-size:.86rem;min-height:38px}
nav button.active{background:var(--ink);color:var(--card)}
.card{background:var(--card);border:1.5px solid var(--line);border-radius:12px;padding:16px;margin-bottom:14px}
.card h2{margin:0 0 12px;font-size:1.02rem;letter-spacing:-.01em}
.card h3{margin:0 0 8px;font-size:.9rem}
.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:10px}
.grid-dev{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:10px;align-items:end}
.task-form{display:grid;grid-template-columns:minmax(180px,2fr) minmax(110px,1fr) minmax(110px,1fr) auto;gap:10px;align-items:end;margin-bottom:12px}
@media(max-width:600px){
  .task-form{grid-template-columns:1fr 1fr}
  .task-form .tf-title{grid-column:1/-1}
  .task-form .tf-btn{grid-column:1/-1}
  input,select{font-size:16px}
}
label{display:flex;flex-direction:column;gap:4px;font-size:.8rem;color:var(--muted);font-weight:600}
.chk{flex-direction:row;align-items:center;gap:6px;font-weight:500;font-size:.78rem;color:var(--muted);margin-top:2px}
input,select{padding:8px 10px;border:1.5px solid var(--line);border-radius:8px;background:#fff;color:var(--ink);font-size:.92rem;min-height:38px}
select{width:100%}
input:not([type=checkbox]):not([type=radio]){width:100%;max-width:100%}
input[type=checkbox],input[type=radio]{width:18px;height:18px;min-height:0;padding:0;accent-color:var(--ink);cursor:pointer;flex:0 0 auto}
input:focus-visible,select:focus-visible,button:focus-visible,summary:focus-visible{outline:2px solid var(--ink);outline-offset:1px}
.pw-wrap{display:flex;gap:6px;align-items:center}
.pw-wrap input{flex:1;min-width:0}
.btn{border:1.5px solid var(--ink);background:var(--ink);color:var(--card);padding:8px 13px;border-radius:8px;cursor:pointer;font-weight:600;font-size:.85rem;min-height:38px;display:inline-flex;align-items:center;justify-content:center;gap:6px}
.btn.sec{background:transparent;color:var(--ink)}
.btn.danger{border-color:var(--err);background:transparent;color:var(--err)}
.btn.sm{padding:5px 9px;font-size:.78rem;min-height:32px}
.btn:disabled{opacity:.5;cursor:not-allowed}
.item{display:flex;align-items:center;justify-content:space-between;gap:10px;padding:10px 4px;border-bottom:1px solid var(--line);flex-wrap:wrap}
.item:last-child{border-bottom:none}
.item.active-task{border-left:3.5px solid var(--ink);background:var(--soft);padding:10px 10px;border-radius:8px;margin:4px 0;border-bottom-color:transparent}
.item-main{flex:1;min-width:190px;display:flex;flex-direction:column;gap:4px}
.item-actions{display:flex;gap:6px;align-items:center;flex-wrap:wrap}
.done{text-decoration:line-through;color:var(--muted)}
.edit-box{width:100%;background:var(--soft);border:1px solid var(--line);border-radius:10px;padding:12px;display:flex;flex-direction:column;gap:10px}
.sync-bar{background:var(--soft);border:1px solid var(--line);border-radius:10px;padding:10px 12px;margin-bottom:12px;display:flex;flex-direction:column;gap:8px}
.sync-bar-row{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap}
.warn-note{background:var(--warn-bg);color:var(--warn);border:1px solid #e2c074;border-radius:8px;padding:7px 10px;font-size:.8rem;font-weight:500}
.sync-chips{display:flex;gap:6px;flex-wrap:wrap;align-items:center}
details.guide{margin-top:12px;border:1px solid var(--line);border-radius:10px;background:var(--soft);padding:10px 12px}
details.guide summary{cursor:pointer;font-weight:600;font-size:.86rem;color:var(--ink)}
details.guide .guide-body{margin-top:10px;font-size:.82rem;color:var(--ink);display:flex;flex-direction:column;gap:10px}
details.guide ol{margin:4px 0 0;padding-left:18px}
details.guide li{margin-bottom:3px}
details.guide code{background:var(--card);border:1px solid var(--line);border-radius:4px;padding:1px 4px;font-size:.78rem;word-break:break-all}
.divider{border:0;border-top:1px solid var(--line);margin:14px 0}
.toast{position:fixed;bottom:16px;right:16px;left:16px;max-width:440px;margin-left:auto;background:var(--ink);color:var(--card);padding:11px 14px;border-radius:10px;font-size:.85rem;opacity:0;transition:opacity .2s;pointer-events:none;z-index:20;box-shadow:0 4px 14px rgba(0,0,0,.18)}
.toast.err{background:var(--err)}
.toast.show{opacity:1}
.bars-wrap{position:relative;padding-top:18px}
.goal-line{position:absolute;left:6px;right:6px;border-top:1.5px dashed var(--muted);pointer-events:none;display:flex;justify-content:flex-end}
.goal-line span{font-size:.72rem;color:var(--muted);background:var(--card);padding:0 4px;transform:translateY(-10px)}
.bars{display:flex;align-items:flex-end;gap:8px;height:132px;padding:10px 6px 4px;border-bottom:1.5px solid var(--ink)}
.bar-col{flex:1;display:flex;flex-direction:column;align-items:center;gap:4px;height:100%;justify-content:flex-end}
.bar{width:100%;max-width:34px;background:var(--ink);border-radius:4px 4px 0 0;min-height:2px}
.bar.zero{background:var(--line);min-height:3px}
.day-lbl{font-size:.78rem;color:var(--muted);font-weight:600;padding:1px 5px;border-radius:4px}
.day-lbl.today{background:var(--ink);color:var(--card)}
.prof-nums{display:grid;grid-template-columns:repeat(4,minmax(58px,1fr));gap:8px;flex:1;min-width:240px}
table{width:100%;border-collapse:collapse;font-size:.84rem}
th,td{padding:6px 8px;border-bottom:1px solid var(--line);text-align:left}
th{color:var(--muted);font-weight:600;font-size:.78rem}
td.num,th.num{text-align:right}
.hidden{display:none!important}
.pin-overlay{position:fixed;inset:0;background:rgba(24,24,23,.55);display:flex;align-items:center;justify-content:center;padding:16px;z-index:50}
.pin-card{background:var(--card);border:2px solid var(--ink);border-radius:12px;padding:18px;width:100%;max-width:320px;display:flex;flex-direction:column;gap:10px}
.pin-card h2{margin:0;font-size:1.05rem}
.pin-input{text-align:center;font-size:1.3rem;letter-spacing:.25em;text-transform:uppercase;font-weight:700}
.pin-err{color:var(--err);font-size:.82rem;font-weight:600}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div class="hdr-top">
      <div>
        <h1>FocusPaper · Heltec 2.13"</h1>
        <div class="sub">Panel local offline (1500 mAh)</div>
      </div>
      <button type="button" class="btn sec sm" id="closePortalBtn" onclick="closePortal()">Cerrar Portal</button>
    </div>
    <div class="pills" id="statusPills"></div>
  </header>

  <nav role="tablist">
    <button type="button" class="active" onclick="showTab('pomodoro',this)">Pomodoro</button>
    <button type="button" onclick="showTab('tasks',this)">Tareas</button>
    <button type="button" onclick="showTab('deadlines',this)">Entregas</button>
    <button type="button" onclick="showTab('quotes',this)">Frases</button>
    <button type="button" onclick="showTab('stats',this)">Estadísticas</button>
    <button type="button" onclick="showTab('device',this)">Dispositivo</button>
  </nav>

  <section id="tab-pomodoro">
    <div class="card">
      <h2>Perfiles de Pomodoro y Flowtime</h2>
      <div id="profileList"></div>
      <div class="row" style="margin-top:12px">
        <button type="button" class="btn sec sm" onclick="addProfile()">+ Añadir perfil</button>
        <button type="button" class="btn" onclick="saveConfig()">Guardar perfiles</button>
        <button type="button" class="btn sec launch-btn" onclick="launchSession('start_focus')">Lanzar Pomodoro</button>
        <button type="button" class="btn sec launch-btn" onclick="launchSession('start_warmup')">Arranque 5 min</button>
        <button type="button" class="btn sec launch-btn" onclick="launchSession('start_flowtime')">Lanzar Flowtime</button>
      </div>
    </div>
  </section>

  <section id="tab-tasks" class="hidden">
    <div class="card">
      <h2>Tareas de hoy</h2>
      <div class="task-form">
        <label class="tf-title">Tarea
          <input id="newTask" maxlength="120" placeholder="Ej. Resumir tema 5 de sistemas..." onkeydown="if(event.key==='Enter')addTask()">
        </label>
        <label>Asignatura (ej. SO)
          <input id="newTaskSubject" maxlength="8" autocapitalize="characters" autocorrect="off" autocomplete="off" placeholder="SO">
        </label>
        <label>Meta (pomodoros)
          <input id="newTaskTarget" type="number" min="0" max="20" inputmode="numeric" placeholder="0">
        </label>
        <button type="button" class="btn tf-btn" onclick="addTask()">Añadir</button>
      </div>
      <div class="sync-bar">
        <div class="sync-bar-row">
          <div class="sync-chips sync-status-slot"></div>
          <button type="button" class="btn sec sm sync-btn" data-label="Sincronizar Google Tasks" onclick="syncCalendar(false)">Sincronizar Google Tasks</button>
        </div>
        <div class="warn-note ap-sync-warn hidden">En modo AP tu móvil puede desconectarse unos segundos al sincronizar.</div>
      </div>
      <div id="taskList"></div>
    </div>
  </section>

  <section id="tab-deadlines" class="hidden">
    <div class="card">
      <h2>Exámenes y entregas (cuenta atrás)</h2>
      <div class="grid" style="margin-bottom:10px">
        <label>Nombre del examen / entrega
          <input id="newDlTitle" maxlength="120" placeholder="Ej. Examen Sistemas">
        </label>
        <label>Fecha objetivo
          <input type="date" id="newDlDate">
        </label>
      </div>
      <div class="row" style="margin-bottom:12px">
        <button type="button" class="btn" onclick="addDeadline()">Añadir entrega</button>
      </div>
      <div class="sync-bar">
        <div class="sync-bar-row">
          <div class="sync-chips sync-status-slot"></div>
          <button type="button" class="btn sec sm sync-btn" data-label="Sincronizar Apple Calendar" onclick="syncCalendar(false)">Sincronizar Apple Calendar</button>
        </div>
        <div class="warn-note ap-sync-warn hidden">En modo AP tu móvil puede desconectarse unos segundos al sincronizar.</div>
      </div>
      <div id="deadlineList"></div>
    </div>
  </section>

  <section id="tab-quotes" class="hidden">
    <div class="card">
      <h2>Frases de presión y motivación</h2>
      <div class="grid" style="margin-bottom:10px">
        <label style="grid-column:1/-1">Frase
          <input id="newQuoteText" maxlength="240" placeholder="Escribe una frase que te motive o te dé caña para estudiar...">
        </label>
        <label>Autor / etiqueta
          <input id="newQuoteAuthor" maxlength="64" placeholder="Ej. Realidad / Séneca">
        </label>
        <label>Tono de la frase
          <select id="newQuoteTone">
            <option value="tough">Presión / Caña (para empezar)</option>
            <option value="motivate">Motivación / Disciplina</option>
          </select>
        </label>
      </div>
      <div class="row" style="margin-bottom:12px">
        <button type="button" class="btn" onclick="addQuote()">Añadir frase</button>
        <button type="button" class="btn sec" onclick="triggerAction('next_quote')">Probar siguiente en pantalla</button>
      </div>
      <div id="quoteList"></div>
    </div>
  </section>

  <section id="tab-stats" class="hidden">
    <div class="card">
      <h2>Resumen y racha</h2>
      <div class="grid" id="statsKpis" style="margin-bottom:14px"></div>
      <div class="bars-wrap" id="statsBarsWrap">
        <div class="goal-line" id="statsGoalLine"><span></span></div>
        <div class="bars" id="statsBars"></div>
      </div>
      <div class="sub" id="statsEmptyHint" style="margin-top:6px"></div>
      <div id="subjectSummary" style="margin-top:16px"></div>
      <div class="row" style="margin-top:14px;justify-content:space-between">
        <button type="button" class="btn sec sm" onclick="exportCsv()">Exportar CSV</button>
        <button type="button" class="btn danger sm" onclick="confirmResetStats()">Reiniciar estadísticas</button>
      </div>
    </div>
  </section>

  <section id="tab-device" class="hidden">
    <div class="card">
      <h2>Estudio y Energía</h2>
      <div class="sub" id="batTelemetry" style="margin-bottom:10px"></div>
      <div class="grid-dev">
        <label>Objetivo diario (sesiones)
          <input type="number" id="dailyGoal" min="1" max="24" inputmode="numeric">
        </label>
        <label>Auto-hibernación (Fin de jornada)
          <select id="autoHibMin">
            <option value="0">Solo manual</option>
            <option value="60">Tras 1 hora sin uso</option>
            <option value="120">Tras 2 horas (recomendado)</option>
            <option value="240">Tras 4 horas</option>
          </select>
        </label>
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
        <label>Auto-apagado portal Wi-Fi (min)
          <input type="number" id="webTimeout" min="1" max="30" inputmode="numeric">
        </label>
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
      </div>
      <div class="row" style="margin-top:14px">
        <button type="button" class="btn" onclick="saveConfig()">Guardar ajustes</button>
        <button type="button" class="btn sec" onclick="if(confirm('¿Activar Fin de jornada (hibernar)?'))triggerAction('hibernate')">Fin de jornada</button>
      </div>
    </div>

    <div class="card">
      <h2>Wi-Fi y Sincronización</h2>
      <div class="grid-dev">
        <label>Wi-Fi SSID (para NTP y Calendario)
          <input id="wifiSsid" maxlength="32" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="Tu red Wi-Fi">
        </label>
        <label>Wi-Fi Contraseña
          <div class="pw-wrap">
            <input type="password" id="wifiPass" maxlength="64" autocapitalize="none" autocorrect="off" autocomplete="new-password" placeholder="Nueva contraseña Wi-Fi">
            <button type="button" class="btn sec sm" id="togglePwBtn" onclick="toggleWifiPass()">Ver</button>
          </div>
          <label class="chk"><input type="checkbox" id="clearWifiPass"> Borrar clave guardada</label>
        </label>
        <label style="grid-column:1/-1">Apple Calendar URL (<code>webcal://</code> o <code>https://</code> .ics)
          <input id="icalUrl" maxlength="512" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="webcal://pXX-caldav.icloud.com/published/2/...">
          <label class="chk"><input type="checkbox" id="clearIcalUrl"> Borrar URL de calendario guardada</label>
        </label>
        <label style="grid-column:1/-1">Filtro calendario (.ics, palabras clave separadas por coma)
          <input id="icalFilter" maxlength="200" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="Examen, Entrega, Parcial">
        </label>
        <label style="grid-column:1/-1">Google Tasks URL (Apps Script <code>https://script.google.com/...</code>)
          <input id="tasksSyncUrl" maxlength="512" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="https://script.google.com/macros/s/.../exec?key=...">
          <label class="chk"><input type="checkbox" id="clearTasksSyncUrl"> Borrar URL de Google Tasks guardada</label>
        </label>
        <label>Sync nocturna NTP (~3s/día)
          <select id="nightlySync">
            <option value="true">Activada (hora exacta)</option>
            <option value="false">Desactivada</option>
          </select>
        </label>
        <label>Hora sync nocturna (0-23h)
          <input type="number" id="nightlyHour" min="0" max="23" inputmode="numeric">
        </label>
        <label>Auto-sync diurno (08–23h)
          <select id="autoSyncHours">
            <option value="0">Solo nocturna</option>
            <option value="2">Cada 2 horas</option>
            <option value="3">Cada 3 horas (recomendado)</option>
            <option value="4">Cada 4 horas</option>
            <option value="6">Cada 6 horas</option>
          </select>
        </label>
      </div>
      <div class="sync-bar" style="margin-top:14px;margin-bottom:0">
        <div class="sync-bar-row">
          <div class="sync-chips sync-status-slot"></div>
          <div class="row">
            <button type="button" class="btn" onclick="saveConfig()">Guardar ajustes</button>
            <button type="button" class="btn sec sync-btn" data-label="Guardar y sincronizar ahora" onclick="syncCalendar(true)">Guardar y sincronizar ahora</button>
          </div>
        </div>
        <div class="warn-note ap-sync-warn hidden">En modo AP tu móvil puede desconectarse unos segundos al sincronizar.</div>
      </div>
      <details class="guide">
        <summary>Guía rápida offline: cómo obtener las URLs de Apple Calendar y Google Tasks</summary>
        <div class="guide-body">
          <div>
            <strong>1. Apple Calendar (<code>webcal://</code> / <code>.ics</code>)</strong>
            <ol>
              <li>Abre <strong>Calendario</strong> en tu iPhone o Mac y pulsa el icono <strong>(i)</strong> del calendario de exámenes/entregas.</li>
              <li>Activa <strong>Calendario público</strong> y pulsa <strong>Compartir enlace</strong> para copiar la dirección <code>webcal://...</code> (o <code>https://...</code>).</li>
              <li>Pégala arriba en <em>Apple Calendar URL</em>. Opcionalmente añade palabras clave en el filtro (ej. <code>Examen, Entrega, Parcial</code>) para ignorar otros eventos.</li>
            </ol>
          </div>
          <div>
            <strong>2. Google Tasks (puente gratuito Apps Script)</strong>
            <ol>
              <li>Entra en <code>script.google.com</code>, crea un proyecto nuevo y pega el archivo <code>docs/google_tasks_apps_script.js</code> del repositorio.</li>
              <li>Cambia <code>SECRET_KEY</code> por tu propia clave secreta aleatoria.</li>
              <li>En <strong>Servicios (+)</strong> añade <strong>Google Tasks API</strong>.</li>
              <li>Pulsa <strong>Implementar → Nueva implementación → Aplicación web</strong> (Ejecutar como: <em>Yo</em>; Quién tiene acceso: <em>Cualquier persona</em>).</li>
              <li>Copia la URL <code>https://script.google.com/macros/s/.../exec</code> y añádele <code>?key=TU_CLAVE</code> al final antes de pegarla arriba.</li>
            </ol>
          </div>
        </div>
      </details>
    </div>

    <div class="card">
      <h2>Backup, CSV y Firmware OTA</h2>
      <div class="row">
        <button type="button" class="btn sec" onclick="exportCsv()">Exportar CSV</button>
        <button type="button" class="btn sec" onclick="exportBackup()">Exportar Backup JSON</button>
        <button type="button" class="btn sec" onclick="document.getElementById('backupFile').click()">Restaurar Backup JSON</button>
        <button type="button" class="btn danger" onclick="confirmResetStats()">Reiniciar estadísticas</button>
        <input type="file" id="backupFile" accept="application/json,.json" class="hidden" onchange="restoreBackup(this)">
      </div>
      <div class="sub" style="margin-top:8px">El backup JSON omite la contraseña Wi-Fi y enmascara las URLs de calendario y Google Tasks por seguridad.</div>
      <hr class="divider">
      <h3>Actualizar firmware (.bin) por Wi-Fi (OTA)</h3>
      <div class="row">
        <input type="file" id="otaFile" accept=".bin" style="flex:1;min-width:200px">
        <button type="button" class="btn" id="otaBtn" onclick="uploadOta()">Subir firmware (.bin)</button>
      </div>
      <div class="sub" id="otaStatus" style="margin-top:8px">Sube .pio/build/heltec_wp_v12/firmware.bin (conserva tus datos en LittleFS).</div>
    </div>
  </section>
</div>
<div class="toast" id="toast" role="status" aria-live="polite"></div>
<div class="pin-overlay hidden" id="pinOverlay" role="dialog" aria-modal="true" aria-labelledby="pinTitle">
  <div class="pin-card">
    <h2 id="pinTitle">PIN de sesión (ver pantalla)</h2>
    <div class="sub">Introduce el código de 6 caracteres mostrado en tu FocusPaper.</div>
    <input id="pinInput" class="pin-input" maxlength="6" autocapitalize="characters" autocorrect="off" autocomplete="off" spellcheck="false" placeholder="XXXXXX" onkeydown="if(event.key==='Enter')submitPin()">
    <div class="pin-err hidden" id="pinError"></div>
    <button type="button" class="btn" onclick="submitPin()">Desbloquear</button>
  </div>
</div>
<script>
let S={config:{profiles:[]},tasks:[],deadlines:[],quotes:[],stats:{history:[]},sensors:{battery_pct:0}};
let toastTimer=null;
let idSeq=0;
let isDirty=false;
let isSyncing=false;
let lastKeepaliveAt=0;
let editTaskIdx=-1;
let editDlIdx=-1;
let editQuoteIdx=-1;
let lastSyncInfo=null;

function getPin(){try{return sessionStorage.getItem('fp_pin')||'';}catch(_){return '';}}
function setPin(v){const p=String(v||'').trim().toUpperCase();try{if(p)sessionStorage.setItem('fp_pin',p);else sessionStorage.removeItem('fp_pin');}catch(_){}}
function authHeaders(extra){const h=Object.assign({},extra||{});const p=getPin();if(p)h['X-FocusPaper-Pin']=p;return h;}
function showPinModal(msg){
  const ov=document.getElementById('pinOverlay');
  const err=document.getElementById('pinError');
  const inp=document.getElementById('pinInput');
  if(err){
    if(msg){err.textContent=msg;err.classList.remove('hidden');}
    else{err.textContent='';err.classList.add('hidden');}
  }
  if(ov)ov.classList.remove('hidden');
  if(inp){inp.value=getPin();inp.focus();}
}
function hidePinModal(){
  const ov=document.getElementById('pinOverlay');
  if(ov)ov.classList.add('hidden');
}
async function submitPin(){
  const inp=document.getElementById('pinInput');
  const p=(inp?inp.value:'').trim().toUpperCase();
  if(p.length!==6){showPinModal('El PIN debe tener 6 caracteres.');return;}
  setPin(p);
  hidePinModal();
  await loadAll();
}

function sendKeepalive(){
  const now=Date.now();
  if(now-lastKeepaliveAt<45000)return;
  lastKeepaliveAt=now;
  fetch('/api/action',{
    method:'POST',
    headers:authHeaders({'Content-Type':'application/json','X-FocusPaper':'1'}),
    body:'{"action":"keepalive"}'
  }).catch(()=>{});
}
function markDirty(e){
  const el=e&&e.target;
  if(!el)return;
  const tag=(el.tagName||'').toUpperCase();
  if(['INPUT','SELECT','TEXTAREA'].includes(tag)&&el.type!=='file'){
    if(!el.dataset.noDirty)isDirty=true;
    sendKeepalive();
  }
}
document.addEventListener('input',markDirty);
document.addEventListener('change',markDirty);

function nextId(arr){const m=(arr||[]).reduce((a,x)=>Math.max(a,Number(x&&x.id)||0),0);idSeq=Math.max(idSeq+1,m+1);return idSeq;}
function esc(s){return String(s??'').replace(/[&<>"']/g,m=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m]));}
function toast(m,isErr,ms){
  const t=document.getElementById('toast');
  t.textContent=m;
  t.classList.toggle('err',!!isErr);
  t.classList.add('show');
  if(toastTimer)clearTimeout(toastTimer);
  const dur=ms||(isErr?4200:2600);
  toastTimer=setTimeout(()=>{t.classList.remove('show');toastTimer=null;},dur);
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
async function apiPostRaw(url,payload){
  const r=await fetch(url,{
    method:'POST',
    headers:authHeaders({'Content-Type':'application/json','X-FocusPaper':'1'}),
    body:JSON.stringify(payload)
  });
  let data={};try{data=await r.json();}catch(_){}
  if(r.status===401&&data&&data.pin_required)showPinModal(data.error||'Introduce el PIN mostrado en la pantalla');
  return {ok:r.ok,status:r.status,data};
}
async function apiPost(url,payload){
  const res=await apiPostRaw(url,payload);
  if(!res.ok)throw new Error((res.data&&res.data.error)||('Error HTTP '+res.status));
  return res.data;
}
async function loadAll(){
  try{
    const r=await fetch('/api/state',{cache:'no-store',headers:authHeaders()});
    let data={};try{data=await r.json();}catch(_){}
    if(r.status===401&&data&&data.pin_required){
      showPinModal(getPin()?(data.error||'PIN incorrecto'):'');
      return;
    }
    if(!r.ok)throw new Error(data.error||('Error HTTP '+r.status));
    hidePinModal();
    S=data;
    if(S.has_synced){
      lastSyncInfo={ntp_ok:!!S.last_sync_ntp_ok,ics_ok:!!S.last_sync_ics_ok,tasks_ok:!!S.last_sync_tasks_ok};
    }
    editTaskIdx=-1;editDlIdx=-1;editQuoteIdx=-1;
    renderAll();
    isDirty=false;
  }catch(e){
    toast('No se pudo cargar el estado: '+(e.message||'sin conexión'),true);
  }
}
function fmtDayKey(k){const s=String(k??'');return s.length===8?`${s.slice(6,8)}/${s.slice(4,6)}/${s.slice(0,4)}`:s;}
function fmtDayIso(k){const s=String(k??'');return s.length===8?`${s.slice(0,4)}-${s.slice(4,6)}-${s.slice(6,8)}`:'';}
function daysUntilKey(target,now){
  const a=String(target),b=String(now);
  if(a.length!==8||b.length!==8)return null;
  const ty=+a.slice(0,4),tm=+a.slice(4,6),td=+a.slice(6,8);
  const cy=+b.slice(0,4),cm=+b.slice(4,6),cd=+b.slice(6,8);
  return Math.round((Date.UTC(ty,tm-1,td)-Date.UTC(cy,cm-1,cd))/86400000);
}
function isTimeOk(){
  const sens=S.sensors||{};
  return !!sens.time_synced&&Number(S.day_key)>=20200101;
}

function renderAll(){
  renderHeader();
  renderSyncChrome();
  renderProfiles();
  renderDevice();
  renderTasks();
  renderDeadlines();
  renderQuotes();
  renderStats();
}

function renderHeader(){
  const cfg=S.config||{};
  const stats=S.stats||{};
  const sens=S.sensors||{};
  const timeOk=isTimeOk();
  const p=document.getElementById('statusPills');
  const apPill=S.ap_mode?'<span class="pill ap">Modo AP (sin internet)</span>':'';
  const datePill=timeOk?`<span class="pill">${fmtDayKey(S.day_key)}</span>`:'<span class="pill">Sin hora NTP</span>';
  const batPct=Number(sens.battery_pct??100);
  const batPill=batPct<100?`<span class="pill">Bat ${batPct}%</span>`:'';
  p.innerHTML=`${apPill}${datePill}${batPill}<span class="pill">Racha ${stats.current_streak_days??0}d</span><span class="pill">Hoy ${S.today_sessions??0}/${cfg.daily_goal_sessions??6}</span>`;
  const batTel=document.getElementById('batTelemetry');
  if(batTel){
    const bv=(typeof sens.battery_v==='number'&&Number.isFinite(sens.battery_v))?sens.battery_v.toFixed(2)+' V':'-- V';
    batTel.textContent=`Batería: ${batPct}% (${bv})`;
  }
}

function renderSyncChrome(){
  const isAp=!!S.ap_mode;
  document.querySelectorAll('.ap-sync-warn').forEach(el=>el.classList.toggle('hidden',!isAp));
  const info=lastSyncInfo||(S.has_synced?{ntp_ok:!!S.last_sync_ntp_ok,ics_ok:!!S.last_sync_ics_ok,tasks_ok:!!S.last_sync_tasks_ok}:null);
  const html=info
    ?`<span class="pill ${info.ntp_ok?'ok':'err'}">NTP: ${info.ntp_ok?'OK':'Error'}</span>`
     +`<span class="pill ${info.ics_ok?'ok':'err'}">Calendario: ${info.ics_ok?'OK':'Error'}</span>`
     +`<span class="pill ${info.tasks_ok?'ok':'err'}">Tasks: ${info.tasks_ok?'OK':'Error'}</span>`
    :'<span class="sub">Última sync: sin datos en esta sesión</span>';
  document.querySelectorAll('.sync-status-slot').forEach(el=>{el.innerHTML=html;});
}

function renderProfiles(){
  const cfg=S.config||{};
  const profiles=Array.isArray(cfg.profiles)?cfg.profiles:[];
  const pl=document.getElementById('profileList');
  pl.innerHTML=profiles.map((pr,i)=>`
    <div class="item">
      <label style="flex-direction:row;align-items:center;gap:8px;color:var(--ink);min-width:145px">
        <input type="radio" name="activeProf" ${i===cfg.active_profile_idx?'checked':''} onchange="S.config.active_profile_idx=${i}">
        <input value="${esc(pr.name)}" maxlength="64" style="width:120px" aria-label="Nombre del perfil" oninput="S.config.profiles[${i}].name=this.value">
      </label>
      <div class="prof-nums">
        <label>Focus<input type="number" min="1" max="180" inputmode="numeric" value="${Number(pr.focus_min)||25}" oninput="S.config.profiles[${i}].focus_min=+this.value"></label>
        <label>Corto<input type="number" min="1" max="60" inputmode="numeric" value="${Number(pr.short_break_min)||5}" oninput="S.config.profiles[${i}].short_break_min=+this.value"></label>
        <label>Largo<input type="number" min="1" max="90" inputmode="numeric" value="${Number(pr.long_break_min)||15}" oninput="S.config.profiles[${i}].long_break_min=+this.value"></label>
        <label>Ciclos<input type="number" min="1" max="12" inputmode="numeric" value="${Number(pr.cycles_before_long)||4}" oninput="S.config.profiles[${i}].cycles_before_long=+this.value"></label>
      </div>
      ${profiles.length>1?`<button type="button" class="btn sec sm" aria-label="Eliminar perfil" onclick="removeProfile(${i})">×</button>`:''}
    </div>`).join('');
}

function renderDevice(){
  const cfg=S.config||{};
  document.getElementById('dailyGoal').value=cfg.daily_goal_sessions??6;
  document.getElementById('idleRefresh').value=String(cfg.idle_refresh_min??30);
  document.getElementById('quoteMode').value=String(cfg.quote_mode??0);
  document.getElementById('webTimeout').value=cfg.web_timeout_min??S.web_timeout_min??5;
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
}

function renderTasks(){
  const tasks=Array.isArray(S.tasks)?S.tasks:[];
  const selIdx=Number.isInteger(S.selected_task_idx)?S.selected_task_idx:-1;
  const tl=document.getElementById('taskList');
  if(!tasks.length){
    tl.innerHTML='<div class="sub">No hay tareas todavía.</div>';
    return;
  }
  tl.innerHTML=tasks.map((t,i)=>{
    const isActive=(i===selIdx);
    if(editTaskIdx===i){
      return `
      <div class="item ${isActive?'active-task':''}">
        <div class="edit-box">
          <div class="grid">
            <label style="grid-column:1/-1">Tarea
              <input id="editTaskTitle" maxlength="120" value="${esc(t.title)}">
            </label>
            <label>Asignatura (ej. SO)
              <input id="editTaskSubj" maxlength="8" autocapitalize="characters" autocorrect="off" autocomplete="off" value="${esc(t.subject||'')}">
            </label>
            <label>Meta (pomodoros)
              <input id="editTaskTarget" type="number" min="0" max="20" inputmode="numeric" value="${Number(t.target_pomodoros)||0}">
            </label>
          </div>
          <div class="row">
            <button type="button" class="btn sm" onclick="saveTaskEdit(${i})">Guardar</button>
            <button type="button" class="btn sec sm" onclick="cancelTaskEdit()">Cancelar</button>
          </div>
        </div>
      </div>`;
    }
    const subj=(t.subject||'').trim();
    const cp=t.completed_pomodoros||0;
    const tp=t.target_pomodoros||0;
    const pTxt=tp>0?`${cp}/${tp}p`:(cp?`${cp}p`:'');
    return `
    <div class="item ${isActive?'active-task':''}">
      <div class="item-main">
        <label style="flex-direction:row;align-items:center;gap:8px;color:var(--ink);font-weight:500;flex-wrap:wrap">
          <input type="checkbox" data-no-dirty="1" ${t.done?'checked':''} onchange="toggleTaskDone(${i},this.checked)">
          ${isActive?'<span class="pill accent">Activa</span>':''}
          ${subj?`<span class="pill">[${esc(subj)}]</span>`:''}
          <span class="${t.done?'done':''}">${esc(t.title)}</span>
          ${t.sync_id?'<span class="pill">Google</span>':''}
          ${(t.done&&t.sync_id)?'<span class="pill">Sync pendiente</span>':''}
          ${pTxt?`<span class="pill">${pTxt}</span>`:''}
        </label>
      </div>
      <div class="item-actions">
        ${!isActive?`<button type="button" class="btn sec sm" onclick="selectTask(${i})">Fijar activa</button>`:''}
        <button type="button" class="btn sec sm" aria-label="Subir tarea" ${i===0?'disabled':''} onclick="moveTask(${i},-1)">↑</button>
        <button type="button" class="btn sec sm" aria-label="Bajar tarea" ${i===tasks.length-1?'disabled':''} onclick="moveTask(${i},1)">↓</button>
        <button type="button" class="btn sec sm" onclick="startTaskEdit(${i})">Editar</button>
        <button type="button" class="btn danger sm" onclick="deleteTask(${i})">Borrar</button>
      </div>
    </div>`;
  }).join('');
}

function renderDeadlines(){
  const deadlines=Array.isArray(S.deadlines)?S.deadlines:[];
  const timeOk=isTimeOk();
  const dl=document.getElementById('deadlineList');
  if(!deadlines.length){
    dl.innerHTML='<div class="sub">No hay exámenes ni entregas configuradas.</div>';
    return;
  }
  dl.innerHTML=deadlines.map((d,i)=>{
    if(editDlIdx===i&&!d.from_ics){
      return `
      <div class="item">
        <div class="edit-box">
          <div class="grid">
            <label>Nombre del examen / entrega
              <input id="editDlTitle" maxlength="120" value="${esc(d.title)}">
            </label>
            <label>Fecha objetivo
              <input id="editDlDate" type="date" value="${fmtDayIso(d.target_day_key)}">
            </label>
          </div>
          <div class="row">
            <button type="button" class="btn sm" onclick="saveDlEdit(${i})">Guardar</button>
            <button type="button" class="btn sec sm" onclick="cancelDlEdit()">Cancelar</button>
          </div>
        </div>
      </div>`;
    }
    let badge='<span class="pill">--d</span>';
    if(timeOk){
      const diff=daysUntilKey(d.target_day_key,S.day_key);
      if(diff!==null){
        const lbl=diff<0?'Pasada':diff===0?'¡HOY!':diff===1?'Mañana':`Faltan ${diff}d`;
        const cls=diff===0?'accent':diff<0?'err':'';
        badge=`<span class="pill ${cls}">${lbl}</span>`;
      }
    }
    const src=d.from_ics?'Calendario':'Manual';
    const dateStr=fmtDayKey(d.target_day_key);
    return `
    <div class="item">
      <div class="item-main">
        <div class="row" style="gap:6px">
          <strong>${esc(d.title)}</strong>
          ${badge}
        </div>
        <div class="row" style="gap:6px">
          <span class="sub">${esc(dateStr)}</span>
          <span class="pill">${src}</span>
        </div>
      </div>
      <div class="item-actions">
        ${!d.from_ics?`<button type="button" class="btn sec sm" onclick="startDlEdit(${i})">Editar</button>`:''}
        <button type="button" class="btn danger sm" onclick="deleteDeadline(${i})">Borrar</button>
      </div>
    </div>`;
  }).join('');
}

function renderQuotes(){
  const quotes=Array.isArray(S.quotes)?S.quotes:[];
  const ql=document.getElementById('quoteList');
  ql.innerHTML=quotes.map((q,i)=>{
    if(editQuoteIdx===i){
      return `
      <div class="item">
        <div class="edit-box">
          <div class="grid">
            <label style="grid-column:1/-1">Frase
              <input id="editQuoteText" maxlength="240" value="${esc(q.text)}">
            </label>
            <label>Autor / etiqueta
              <input id="editQuoteAuthor" maxlength="64" value="${esc(q.author||'')}">
            </label>
            <label>Tono
              <select id="editQuoteTone">
                <option value="tough" ${q.tone==='tough'?'selected':''}>Presión / Caña</option>
                <option value="motivate" ${q.tone!=='tough'?'selected':''}>Motivación / Disciplina</option>
              </select>
            </label>
          </div>
          <div class="row">
            <button type="button" class="btn sm" onclick="saveQuoteEdit(${i})">Guardar</button>
            <button type="button" class="btn sec sm" onclick="cancelQuoteEdit()">Cancelar</button>
          </div>
        </div>
      </div>`;
    }
    return `
    <div class="item">
      <div class="item-main">
        <div><span class="pill" style="margin-right:6px">${q.tone==='tough'?'Caña':'Motiva'}</span><strong>“${esc(q.text)}”</strong></div>
        <div class="sub">— ${esc(q.author||'Anónimo')}</div>
      </div>
      <div class="item-actions">
        <button type="button" class="btn sec sm" onclick="startQuoteEdit(${i})">Editar</button>
        ${quotes.length>1?`<button type="button" class="btn danger sm" aria-label="Eliminar frase" onclick="deleteQuote(${i})">×</button>`:''}
      </div>
    </div>`;
  }).join('');
}

function renderStats(){
  const cfg=S.config||{};
  const stats=S.stats||{};
  const history=Array.isArray(stats.history)?stats.history:[];
  const bxp=stats.bonsai_xp||0;
  const bstage=bxp>=700?'Jardín Zen':bxp>=350?'Floración':bxp>=150?'Bonsái':bxp>=50?'Brote':'Semilla';
  const bspecies=['Pino','Cerezo','Arce'][stats.bonsai_species||0]||'Pino';
  const btrees=stats.bonsai_completed_trees||0;
  const bvit=stats.bonsai_vitality??3;
  document.getElementById('statsKpis').innerHTML=`
    <div class="card" style="margin:0"><div class="sub">Racha actual</div><strong style="font-size:1.25rem">${stats.current_streak_days??0} días</strong></div>
    <div class="card" style="margin:0"><div class="sub">Mejor racha</div><strong style="font-size:1.25rem">${stats.best_streak_days??0} días</strong></div>
    <div class="card" style="margin:0"><div class="sub">Total sesiones</div><strong style="font-size:1.25rem">${stats.total_sessions??0}</strong></div>
    <div class="card" style="margin:0"><div class="sub">Tiempo total</div><strong style="font-size:1.25rem">${((stats.total_minutes??0)/60).toFixed(1)} h</strong></div>
    <div class="card" style="margin:0"><div class="sub">Abandonos</div><strong style="font-size:1.25rem">${stats.total_abandoned||0}</strong></div>
    <div class="card" style="margin:0"><div class="sub">Mi Bonsái · ${bspecies}</div><strong style="font-size:1.08rem">${bstage} · ${bxp} XP</strong><div class="sub">Vitalidad: ${bvit}/3 · Árboles: ${btrees}</div></div>`;

  // Always render all 7 days ending today (L M X J V S D), filling 0 for missing days
  const days=['L','M','X','J','V','S','D'];
  let baseUtc;
  const dkStr=String(S.day_key||'');
  if(dkStr.length===8&&Number(S.day_key)>=20200101){
    baseUtc=Date.UTC(+dkStr.slice(0,4),+dkStr.slice(4,6)-1,+dkStr.slice(6,8));
  }else{
    const now=new Date();
    baseUtc=Date.UTC(now.getFullYear(),now.getMonth(),now.getDate());
  }
  const histMap=new Map();
  for(const h of history){
    if(h&&h.day_key)histMap.set(Number(h.day_key),Number(h.sessions)||0);
  }
  const slots=[];
  for(let off=6;off>=0;off--){
    const dt=new Date(baseUtc-off*86400000);
    const key=dt.getUTCFullYear()*10000+(dt.getUTCMonth()+1)*100+dt.getUTCDate();
    const wd=(dt.getUTCDay()+6)%7;
    const sess=histMap.has(key)?histMap.get(key):(off===0?(Number(S.today_sessions)||0):0);
    slots.push({label:days[wd],sessions:sess,isToday:off===0});
  }
  const goal=Math.max(1,Number(cfg.daily_goal_sessions)||6);
  const maxS=Math.max(goal,...slots.map(x=>x.sessions),4);
  const chartPx=88;
  document.getElementById('statsBars').innerHTML=slots.map(x=>{
    const h=x.sessions>0?Math.max(5,Math.round((x.sessions/maxS)*chartPx)):3;
    return `<div class="bar-col"><div class="sub">${x.sessions}</div><div class="bar ${x.sessions===0?'zero':''}" style="height:${h}px"></div><div class="day-lbl ${x.isToday?'today':''}">${x.label}</div></div>`;
  }).join('');
  const goalPx=Math.round((goal/maxS)*chartPx);
  const gl=document.getElementById('statsGoalLine');
  gl.style.bottom=(30+goalPx)+'px';
  gl.querySelector('span').textContent='Meta '+goal;
  document.getElementById('statsEmptyHint').textContent=(stats.total_sessions||0)===0?'Completa tu primera sesión para empezar a llenar los últimos 7 días.':'Últimos 7 días (terminando hoy).';

  const ssum=buildSubjectSummary();
  const sdiv=document.getElementById('subjectSummary');
  sdiv.innerHTML=ssum.length?`<h3>Resumen por asignatura</h3>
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

function csvCell(v){let s=String(v??'');if(/^[=+\-@\t\r]/.test(s))s="'"+s;return /[",\n\r]/.test(s)?`"${s.replace(/"/g,'""')}"`:s;}
function downloadBlob(blob,filename){
  const url=URL.createObjectURL(blob);
  const a=document.createElement('a');
  a.href=url;a.download=filename;a.rel='noopener';
  document.body.appendChild(a);a.click();a.remove();
  setTimeout(()=>URL.revokeObjectURL(url),1000);
}

// Profiles & Config
function addProfile(){
  if(!Array.isArray(S.config.profiles))S.config.profiles=[];
  if(S.config.profiles.length>=8){toast('Máximo 8 perfiles',true);return;}
  S.config.profiles.push({name:'Nuevo',focus_min:30,short_break_min:5,long_break_min:15,cycles_before_long:4});
  isDirty=true;
  sendKeepalive();
  renderProfiles();
}
function removeProfile(i){
  S.config.profiles.splice(i,1);
  if(S.config.active_profile_idx>=S.config.profiles.length)S.config.active_profile_idx=0;
  isDirty=true;
  sendKeepalive();
  renderProfiles();
}
async function saveConfig(silent){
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
    if(!silent){
      toast('Configuración guardada');
      await loadAll();
    }else{
      isDirty=false;
    }
    return true;
  }catch(e){
    toast(e.message||'Error al guardar ajustes',true);
    return false;
  }
}
async function launchSession(actionName){
  const btns=document.querySelectorAll('.launch-btn');
  btns.forEach(b=>b.disabled=true);
  try{
    const saved=await saveConfig(true);
    if(!saved)return;
    await apiPost('/api/action',{action:actionName});
    toast('Perfil guardado y sesión lanzada');
    await loadAll();
  }catch(e){
    toast(e.message||'Error al iniciar sesión',true);
  }finally{
    btns.forEach(b=>b.disabled=false);
  }
}

// Tasks
async function addTask(){
  const inp=document.getElementById('newTask');const title=inp.value.trim();
  if(!title){toast('Escribe el nombre de la tarea',true);return;}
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
function toggleTaskDone(i,checked){
  if(!S.tasks[i])return;
  S.tasks[i].done=!!checked;
  saveTasks();
}
function startTaskEdit(i){
  editTaskIdx=i;isDirty=true;sendKeepalive();renderTasks();
}
function cancelTaskEdit(){
  editTaskIdx=-1;renderTasks();
}
async function saveTaskEdit(i){
  const t=S.tasks[i];if(!t)return;
  const title=document.getElementById('editTaskTitle').value.trim();
  if(!title){toast('El título de la tarea no puede estar vacío',true);return;}
  const subj=Array.from(document.getElementById('editTaskSubj').value.trim()).slice(0,8).join('');
  const tg=parseInt(document.getElementById('editTaskTarget').value,10);
  t.title=title;
  t.subject=subj;
  t.target_pomodoros=(Number.isFinite(tg)&&tg>=0)?Math.min(20,tg):0;
  editTaskIdx=-1;
  await saveTasks();
}
async function moveTask(i,delta){
  const j=i+delta;
  if(!Array.isArray(S.tasks)||j<0||j>=S.tasks.length)return;
  const sel=Number.isInteger(S.selected_task_idx)?S.selected_task_idx:-1;
  const tmp=S.tasks[i];S.tasks[i]=S.tasks[j];S.tasks[j]=tmp;
  let newSel=sel;
  if(sel===i)newSel=j;
  else if(sel===j)newSel=i;
  editTaskIdx=-1;
  try{
    await apiPost('/api/tasks',S.tasks);
    if(newSel!==sel&&newSel>=0){
      try{await apiPost('/api/action',{action:'select_task',index:newSel});}catch(_){}
    }
    toast('Orden de tareas actualizado');
    await loadAll();
  }catch(e){
    toast(e.message||'Error al reordenar tareas',true);
    await loadAll();
  }
}
async function selectTask(i){
  try{
    const res=await apiPost('/api/action',{action:'select_task',index:i});
    S.selected_task_idx=Number.isInteger(res.selected_task_idx)?res.selected_task_idx:i;
    renderTasks();
    toast('Tarea fijada como activa');
  }catch(e){
    toast(e.message||'Error al fijar tarea activa',true);
  }
}
function deleteTask(i){
  S.tasks.splice(i,1);
  editTaskIdx=-1;
  saveTasks();
}
async function saveTasks(){
  try{
    await apiPost('/api/tasks',S.tasks);
    toast('Tareas actualizadas');
    await loadAll();
  }catch(e){
    toast(e.message||'Error al guardar tareas',true);
    await loadAll();
  }
}

// Deadlines
async function addDeadline(){
  const t=document.getElementById('newDlTitle');const d=document.getElementById('newDlDate');
  if(!t.value.trim()||!d.value){toast('Indica nombre y fecha de la entrega',true);return;}
  if(!Array.isArray(S.deadlines))S.deadlines=[];
  if(S.deadlines.length>=40){toast('Máximo 40 entregas',true);return;}
  const key=Number(d.value.replace(/-/g,''));
  S.deadlines.push({id:nextId(S.deadlines),title:t.value.trim(),target_day_key:key});
  t.value='';d.value='';await saveDeadlines();
}
function startDlEdit(i){
  editDlIdx=i;isDirty=true;sendKeepalive();renderDeadlines();
}
function cancelDlEdit(){
  editDlIdx=-1;renderDeadlines();
}
async function saveDlEdit(i){
  const dl=S.deadlines[i];if(!dl||dl.from_ics)return;
  const title=document.getElementById('editDlTitle').value.trim();
  const dateVal=document.getElementById('editDlDate').value;
  if(!title||!dateVal){toast('Indica nombre y fecha válidos',true);return;}
  dl.title=title;
  dl.target_day_key=Number(dateVal.replace(/-/g,''));
  editDlIdx=-1;
  await saveDeadlines();
}
function deleteDeadline(i){
  S.deadlines.splice(i,1);
  editDlIdx=-1;
  saveDeadlines();
}
async function saveDeadlines(){
  try{
    await apiPost('/api/deadlines',S.deadlines);
    toast('Entregas actualizadas');
    await loadAll();
  }catch(e){
    toast(e.message||'Error al guardar entregas',true);
    await loadAll();
  }
}

// Quotes
async function addQuote(){
  const t=document.getElementById('newQuoteText');const a=document.getElementById('newQuoteAuthor');
  const tone=document.getElementById('newQuoteTone').value||'tough';
  if(!t.value.trim()){toast('Escribe el texto de la frase',true);return;}
  if(!Array.isArray(S.quotes))S.quotes=[];
  if(S.quotes.length>=60){toast('Máximo 60 frases',true);return;}
  S.quotes.push({text:t.value.trim(),author:a.value.trim()||(tone==='tough'?'Sin excusas':'Anónimo'),tone});
  t.value='';a.value='';await saveQuotes();
}
function startQuoteEdit(i){
  editQuoteIdx=i;isDirty=true;sendKeepalive();renderQuotes();
}
function cancelQuoteEdit(){
  editQuoteIdx=-1;renderQuotes();
}
async function saveQuoteEdit(i){
  const q=S.quotes[i];if(!q)return;
  const text=document.getElementById('editQuoteText').value.trim();
  if(!text){toast('La frase no puede estar vacía',true);return;}
  const author=document.getElementById('editQuoteAuthor').value.trim();
  const tone=document.getElementById('editQuoteTone').value||'tough';
  q.text=text;
  q.author=author||(tone==='tough'?'Sin excusas':'Anónimo');
  q.tone=tone;
  editQuoteIdx=-1;
  await saveQuotes();
}
function deleteQuote(i){
  S.quotes.splice(i,1);
  editQuoteIdx=-1;
  saveQuotes();
}
async function saveQuotes(){
  try{
    await apiPost('/api/quotes',S.quotes);
    toast('Frases actualizadas');
    await loadAll();
  }catch(e){
    toast(e.message||'Error al guardar frases',true);
    await loadAll();
  }
}

// Actions & Sync
async function triggerAction(name){
  try{
    await apiPost('/api/action',{action:name});
    toast('Acción aplicada');
    await loadAll();
  }catch(e){
    toast(e.message||'Error al ejecutar acción',true);
  }
}
function confirmResetStats(){
  if(confirm('¿Reiniciar todas las estadísticas y rachas?'))triggerAction('reset_stats');
}
async function closePortal(){
  const btn=document.getElementById('closePortalBtn');
  if(btn)btn.disabled=true;
  try{
    await apiPost('/api/action',{action:'close_portal'});
    toast('Portal cerrado. Puedes cerrar esta pestaña.',false,6000);
    if(btn)btn.textContent='Portal cerrado';
  }catch(e){
    if(btn)btn.disabled=false;
    toast(e.message||'Error al cerrar portal',true);
  }
}
function setSyncLoading(active){
  isSyncing=active;
  document.querySelectorAll('.sync-btn').forEach(b=>{
    b.disabled=active;
    b.textContent=active?'Sincronizando...':(b.dataset.label||'Sincronizar');
  });
}
async function syncCalendar(saveFirst){
  if(isSyncing)return;
  setSyncLoading(true);
  try{
    if(saveFirst){
      const saved=await saveConfig(true);
      if(!saved)return;
    }
    const res=await apiPostRaw('/api/action',{action:'sync_now'});
    const d=res.data||{};
    const hasFlags=('ntp_ok' in d)||('ics_ok' in d)||('tasks_ok' in d);
    if(hasFlags){
      lastSyncInfo={ntp_ok:!!d.ntp_ok,ics_ok:!!d.ics_ok,tasks_ok:!!d.tasks_ok};
      if(typeof d.ap_mode==='boolean')S.ap_mode=d.ap_mode;
      renderSyncChrome();
      const summary=`NTP: ${d.ntp_ok?'OK':'Error'} · Calendario: ${d.ics_ok?'OK':'Error'} · Tasks: ${d.tasks_ok?'OK':'Error'}`;
      const anyErr=!res.ok||!d.ok||!d.ntp_ok||!d.ics_ok||!d.tasks_ok;
      await loadAll();
      toast(summary,anyErr,5000);
    }else if(!res.ok){
      toast(d.error||('Error al sincronizar (HTTP '+res.status+')'),true,4500);
    }else{
      await loadAll();
      toast('Sincronizado correctamente');
    }
  }catch(e){
    const extra=S.ap_mode?' (en modo AP la conexión puede haberse cortado brevemente)':'';
    toast('Fallo al sincronizar: '+(e.message||'sin conexión')+extra,true,5000);
  }finally{
    setSyncLoading(false);
  }
}

// Export / Backup / OTA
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
    toast(e.message||'Error al restaurar backup',true);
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
  const otaPin=getPin();
  if(otaPin)xhr.setRequestHeader('X-FocusPaper-Pin',otaPin);
  xhr.upload.onprogress=e=>{
    if(e.lengthComputable){
      const pct=Math.min(100,Math.round((e.loaded/e.total)*100));
      status.textContent='Subiendo firmware: '+pct+'%...';
    }
  };
  xhr.onload=()=>{
    btn.disabled=false;
    let data={};try{data=JSON.parse(xhr.responseText||'{}');}catch(_){}
    if(xhr.status===401&&data&&data.pin_required){
      showPinModal(data.error||'Introduce el PIN mostrado en la pantalla');
    }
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

document.addEventListener('visibilitychange',()=>{if(!document.hidden&&!isDirty)loadAll();});
loadAll();
</script>
</body>
</html>
)FP_HTML";
