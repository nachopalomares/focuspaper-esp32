// FocusPaper — Google Tasks bridge for ESP32-S3 (Google Apps Script)
//
// Pasos de instalación / actualización:
// 1. Entra en https://script.google.com y abre tu proyecto (o crea uno nuevo).
// 2. Pega este código completo y cambia SECRET_KEY por tu propia clave aleatoria.
// 3. En el menú izquierdo, pulsa "+" junto a "Servicios", elige "Google Tasks API" y pulsa "Añadir".
// 4. Pulsa "Implementar" → "Gestionar implementaciones" (o "Nueva implementación") → tipo "Aplicación web":
//    - Ejecutar como: "Yo"
//    - Quién tiene acceso: "Cualquier persona" (la clave SECRET_KEY protege tu endpoint)
// 5. Copia la URL resultante y añádele ?key=TU_CLAVE:
//    https://script.google.com/macros/s/XXXXXXXX/exec?key=TU_CLAVE
// 6. Pégala en http://focuspaper.local/ → pestaña "Dispositivo" → "Google Tasks URL".
//
// Sincronización bidireccional:
// - Cada tarea lleva id = "<listId>:<taskId>".
// - Cuando el ESP32 envía &done=list1:task1,list2:task2 se marcan como completadas en Google Tasks.

const SECRET_KEY = "CAMBIA_ESTA_CLAVE";
const MAX_TASKS = 20;
const MAX_DONE_BATCH = 20;

const DEFAULT_LIST_NAMES = {
  "my tasks": true,
  "mis tareas": true,
  "tareas": true,
  "tasks": true
};

function truncateChars(str, maxChars) {
  return Array.from(String(str || "")).slice(0, maxChars).join("");
}

function jsonOut(obj) {
  return ContentService
    .createTextOutput(JSON.stringify(obj))
    .setMimeType(ContentService.MimeType.JSON);
}

function doGet(e) {
  const key = (e && e.parameter && e.parameter.key) ? String(e.parameter.key) : "";
  if (!SECRET_KEY || SECRET_KEY === "CAMBIA_ESTA_CLAVE" || key !== SECRET_KEY) {
    return jsonOut({ error: "unauthorized" });
  }

  let completedApplied = 0;
  const doneParam = (e && e.parameter && e.parameter.done) ? String(e.parameter.done) : "";
  if (doneParam) {
    const entries = doneParam.split(",");
    const limit = Math.min(entries.length, MAX_DONE_BATCH);
    for (let k = 0; k < limit; k++) {
      const entry = String(entries[k] || "").trim();
      const sep = entry.indexOf(":");
      if (sep > 0 && sep < entry.length - 1) {
        const listId = entry.slice(0, sep);
        const taskId = entry.slice(sep + 1);
        try {
          Tasks.Tasks.patch({ status: "completed" }, listId, taskId);
          completedApplied++;
        } catch (err) {
          // Ignore already-completed or deleted tasks
        }
      }
    }
  }

  const listsResp = Tasks.Tasklists.list({ maxResults: 20 });
  const lists = (listsResp && listsResp.items) ? listsResp.items : [];
  const collected = [];

  for (let i = 0; i < lists.length; i++) {
    const list = lists[i];
    const listTitle = String(list.title || "").trim();
    const isDefaultList = !!DEFAULT_LIST_NAMES[listTitle.toLowerCase()];

    const tasksResp = Tasks.Tasks.list(list.id, {
      showCompleted: false,
      showHidden: false,
      maxResults: 30
    });
    const items = (tasksResp && tasksResp.items) ? tasksResp.items : [];

    for (let j = 0; j < items.length; j++) {
      const t = items[j];
      if (!t || t.status === "completed") continue;
      let title = String(t.title || "").trim();
      if (!title) continue;

      let subject = "";
      const inlineMatch = title.match(/^\s*\[([^\]]+)\]\s*(.+)$/);
      if (inlineMatch) {
        subject = truncateChars(inlineMatch[1].trim(), 8);
        title = inlineMatch[2].trim();
      } else if (!isDefaultList && listTitle) {
        subject = truncateChars(listTitle, 8);
      }

      collected.push({
        id: String(list.id || "") + ":" + String(t.id || ""),
        content: title,
        labels: subject ? [subject] : [],
        checked: false,
        priority: t.due ? 3 : 1
      });
    }
  }

  collected.sort(function (a, b) {
    return b.priority - a.priority;
  });

  return jsonOut({
    results: collected.slice(0, MAX_TASKS),
    completed_applied: completedApplied
  });
}
