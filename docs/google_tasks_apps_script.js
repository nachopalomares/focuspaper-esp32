// FocusPaper — Google Tasks bridge for ESP32-S3 (Google Apps Script)
//
// Pasos de instalación (1 sola vez, gratis):
// 1. Entra en https://script.google.com y crea un "Nuevo proyecto".
// 2. Pega este código completo y cambia SECRET_KEY por tu propia clave aleatoria.
// 3. En el menú izquierdo, pulsa "+" junto a "Servicios", elige "Google Tasks API" y pulsa "Añadir".
// 4. Pulsa "Implementar" → "Nueva implementación" → tipo "Aplicación web":
//    - Ejecutar como: "Yo"
//    - Quién tiene acceso: "Cualquier persona" (la clave SECRET_KEY protege tu endpoint)
// 5. Copia la URL resultante y añádele ?key=TU_CLAVE:
//    https://script.google.com/macros/s/XXXXXXXX/exec?key=TU_CLAVE
// 6. Pégala en http://focuspaper.local/ → pestaña "Dispositivo" → "Google Tasks URL".

const SECRET_KEY = "CAMBIA_ESTA_CLAVE";
const MAX_TASKS = 20;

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
        id: String(t.id || ""),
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

  return jsonOut({ results: collected.slice(0, MAX_TASKS) });
}
