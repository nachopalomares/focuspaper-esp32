#include "web/web_api.h"
#include "core/json_tiny.h"
#include "core/storage.h"
#include "web/web_portal_html.h"
#include <cctype>
#include <cstdio>
#include <sstream>
#include <utility>

namespace WebApi {

namespace {

constexpr size_t MAX_API_BODY_BYTES = 65536;
constexpr int MAX_JSON_DEPTH = 16;

bool consume_next_or_end(TinyJson::Reader& r, char close_char) {
    char next = r.peek();
    if (next == close_char) return true;
    if (next == ',') {
        r.consume(',');
        return true;
    }
    return false;
}

void skip_ws(const std::string& s, size_t& pos) {
    while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
}

bool read_json_string_span(const std::string& s, size_t& pos, std::string& out_key) {
    skip_ws(s, pos);
    if (pos >= s.size() || s[pos] != '"') return false;
    size_t start = pos;
    ++pos;
    while (pos < s.size()) {
        char c = s[pos++];
        if (c == '"') {
            std::string raw = s.substr(start, pos - start);
            TinyJson::Reader r(raw);
            return r.read_string(out_key);
        }
        if (c == '\\') {
            if (pos >= s.size()) return false;
            ++pos;
        }
    }
    return false;
}

bool scan_json_value_span(const std::string& s, size_t& pos, size_t& val_start, size_t& val_end, int depth = 0) {
    if (depth > MAX_JSON_DEPTH) return false;
    skip_ws(s, pos);
    if (pos >= s.size()) return false;
    val_start = pos;
    char c = s[pos];
    if (c == '"') {
        ++pos;
        while (pos < s.size()) {
            char ch = s[pos++];
            if (ch == '"') {
                val_end = pos;
                return true;
            }
            if (ch == '\\') {
                if (pos >= s.size()) return false;
                ++pos;
            }
        }
        return false;
    }
    if (c == '{' || c == '[') {
        char close_c = (c == '{') ? '}' : ']';
        ++pos;
        skip_ws(s, pos);
        if (pos < s.size() && s[pos] == close_c) {
            ++pos;
            val_end = pos;
            return true;
        }
        while (pos < s.size()) {
            if (c == '{') {
                std::string k;
                if (!read_json_string_span(s, pos, k)) return false;
                skip_ws(s, pos);
                if (pos >= s.size() || s[pos] != ':') return false;
                ++pos;
            }
            size_t cs = 0, ce = 0;
            if (!scan_json_value_span(s, pos, cs, ce, depth + 1)) return false;
            skip_ws(s, pos);
            if (pos >= s.size()) return false;
            if (s[pos] == ',') {
                ++pos;
                continue;
            }
            if (s[pos] == close_c) {
                ++pos;
                val_end = pos;
                return true;
            }
            return false;
        }
        return false;
    }
    while (pos < s.size()) {
        char ch = s[pos];
        if (ch == ',' || ch == '}' || ch == ']' || std::isspace(static_cast<unsigned char>(ch))) break;
        ++pos;
    }
    val_end = pos;
    return val_end > val_start;
}

struct BackupSlices {
    bool has_config = false;
    bool has_tasks = false;
    bool has_deadlines = false;
    bool has_quotes = false;
    bool has_stats = false;
    std::string config;
    std::string tasks;
    std::string deadlines;
    std::string quotes;
    std::string stats;
};

bool parse_backup_slices(const std::string& body, BackupSlices& out) {
    size_t pos = 0;
    skip_ws(body, pos);
    if (pos >= body.size() || body[pos] != '{') return false;
    ++pos;
    skip_ws(body, pos);
    if (pos < body.size() && body[pos] == '}') {
        ++pos;
        skip_ws(body, pos);
        return pos == body.size();
    }
    while (pos < body.size()) {
        std::string key;
        if (!read_json_string_span(body, pos, key)) return false;
        skip_ws(body, pos);
        if (pos >= body.size() || body[pos] != ':') return false;
        ++pos;
        size_t vs = 0, ve = 0;
        if (!scan_json_value_span(body, pos, vs, ve, 1)) return false;
        std::string slice = body.substr(vs, ve - vs);
        if (key == "config")         { out.has_config = true; out.config = std::move(slice); }
        else if (key == "tasks")     { out.has_tasks = true; out.tasks = std::move(slice); }
        else if (key == "deadlines") { out.has_deadlines = true; out.deadlines = std::move(slice); }
        else if (key == "quotes")    { out.has_quotes = true; out.quotes = std::move(slice); }
        else if (key == "stats")     { out.has_stats = true; out.stats = std::move(slice); }
        skip_ws(body, pos);
        if (pos >= body.size()) return false;
        if (body[pos] == ',') {
            ++pos;
            continue;
        }
        if (body[pos] == '}') {
            ++pos;
            skip_ws(body, pos);
            return pos == body.size();
        }
        return false;
    }
    return false;
}

std::string to_lower_ascii(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool origin_matches_host(const std::string& origin, const std::string& host) {
    if (origin.empty() || host.empty()) return false;
    std::string orig_l = to_lower_ascii(origin);
    std::string host_l = to_lower_ascii(host);
    return orig_l == ("http://" + host_l) || orig_l == ("https://" + host_l);
}

std::string json_error(const std::string& msg) {
    return std::string("{\"ok\":false,\"error\":\"") + TinyJson::escape(msg) + "\"}";
}

const char* screen_mode_name(ScreenMode mode) {
    switch (mode) {
        case ScreenMode::IDLE:            return "IDLE";
        case ScreenMode::MENU:            return "MENU";
        case ScreenMode::POMODORO_FOCUS:  return "POMODORO_FOCUS";
        case ScreenMode::POMODORO_PAUSED: return "POMODORO_PAUSED";
        case ScreenMode::POMODORO_BREAK:  return "POMODORO_BREAK";
        case ScreenMode::BONSAI_VIEW:     return "BONSAI_VIEW";
        case ScreenMode::CONFIRM_ABANDON: return "CONFIRM_ABANDON";
        case ScreenMode::WARMUP_DONE:     return "WARMUP_DONE";
        case ScreenMode::FLOWTIME_FOCUS:  return "FLOWTIME_FOCUS";
        case ScreenMode::FLOWTIME_PAUSED: return "FLOWTIME_PAUSED";
        case ScreenMode::TASKS:           return "TASKS";
        case ScreenMode::POMODORO_EDIT:   return "POMODORO_EDIT";
        case ScreenMode::DEADLINES:       return "DEADLINES";
        case ScreenMode::STATS:           return "STATS";
        case ScreenMode::WEB_CONFIG:      return "WEB_CONFIG";
        case ScreenMode::HIBERNATE:       return "HIBERNATE";
        case ScreenMode::ZEN_BREAK:       return "ZEN_BREAK";
    }
    return "IDLE";
}

bool constant_time_eq(const std::string& a, const std::string& b) {
    size_t diff = a.size() ^ b.size();
    size_t max_len = (a.size() > b.size()) ? a.size() : b.size();
    for (size_t i = 0; i < max_len; ++i) {
        unsigned char ca = (i < a.size()) ? static_cast<unsigned char>(a[i]) : 0u;
        unsigned char cb = (i < b.size()) ? static_cast<unsigned char>(b[i]) : 0u;
        diff |= static_cast<size_t>(ca ^ cb);
    }
    return diff == 0;
}

} // namespace

bool validate_post_csrf(const RequestMeta& meta) {
    if (meta.x_focuspaper == "1") return true;
    std::string ctype = to_lower_ascii(meta.content_type);
    bool is_json = (ctype.find("application/json") != std::string::npos);
    if (is_json && origin_matches_host(meta.origin, meta.host)) return true;
    return false;
}

bool requires_pin(const AppController& app) {
    const auto& net = app.network_info();
    return net.active && !net.ap_mode && !net.portal_pin.empty();
}

bool validate_pin(const AppController& app, const RequestMeta& meta) {
    if (!requires_pin(app)) return true;
    return constant_time_eq(meta.pin, app.network_info().portal_pin);
}

HttpResponse handle_request(AppController& app,
                            const std::string& method,
                            const std::string& path,
                            const std::string& body,
                            const RequestMeta& meta) {
    if (path.rfind("/api/", 0) == 0 && !validate_pin(app, meta)) {
        return {401, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"Introduce el PIN mostrado en la pantalla\",\"pin_required\":true}"};
    }
    if (method == "POST" && !validate_post_csrf(meta)) {
        return {403, "application/json; charset=utf-8", json_error("Petición bloqueada (CSRF)")};
    }
    return handle_request(app, method, path, body);
}

HttpResponse handle_request(AppController& app,
                            const std::string& method,
                            const std::string& path,
                            const std::string& body) {
    if (body.size() > MAX_API_BODY_BYTES) {
        return {413, "application/json; charset=utf-8", json_error("Cuerpo demasiado grande (máx. 64 KB)")};
    }

    if (path == "/favicon.ico" && (method == "GET" || method == "HEAD")) {
        return {204, "image/x-icon", ""};
    }

    if ((path == "/" || path == "/index.html") && (method == "GET" || method == "HEAD")) {
        app.touch_web_activity();
        return {200, "text/html; charset=utf-8", (method == "HEAD") ? "" : WEB_PORTAL_HTML};
    }

    if (method == "GET" && path == "/api/state") {
        app.touch_web_activity();
        std::ostringstream os;
        const auto& s = app.last_sensors();
        os << "{";
        os << "\"screen\":\"" << screen_mode_name(app.state().screen) << "\",";
        os << "\"selected_task_idx\":" << app.state().selected_task_idx << ",";
        os << "\"ap_mode\":" << (app.network_info().ap_mode ? "true" : "false") << ",";
        os << "\"web_timeout_min\":" << app.config().web_timeout_min << ",";
        os << "\"last_sync_ntp_ok\":" << (app.last_sync_ntp_ok() ? "true" : "false") << ",";
        os << "\"last_sync_ics_ok\":" << (app.last_sync_ics_ok() ? "true" : "false") << ",";
        os << "\"last_sync_tasks_ok\":" << (app.last_sync_tasks_ok() ? "true" : "false") << ",";
        os << "\"has_synced\":" << (app.has_synced() ? "true" : "false") << ",";
        os << "\"today_sessions\":" << app.today_sessions() << ",";
        os << "\"today_minutes\":" << app.today_minutes() << ",";
        os << "\"day_key\":" << app.last_datetime().day_key() << ",";
        char vbuf[16];
        std::snprintf(vbuf, sizeof(vbuf), "%.2f", s.battery_v);
        os << "\"sensors\":{\"battery_pct\":" << s.display_battery_pct()
           << ",\"battery_v\":" << vbuf
           << ",\"time_synced\":" << (s.time_synced ? "true" : "false") << "},";
        os << "\"config\":" << Storage::serialize_config_redacted(app.config()) << ",";
        os << "\"tasks\":" << Storage::serialize_tasks(app.tasks()) << ",";
        os << "\"deadlines\":" << Storage::serialize_deadlines(app.deadlines()) << ",";
        os << "\"quotes\":" << Storage::serialize_quotes(app.quotes()) << ",";
        os << "\"stats\":" << Storage::serialize_stats(app.stats());
        os << "}";
        return {200, "application/json; charset=utf-8", os.str()};
    }

    if (method == "POST" && path == "/api/config") {
        app.touch_web_activity();
        AppConfig cfg = app.config();
        std::string err;
        if (!Storage::deserialize_config_preserve_secrets(body, cfg, &err)) {
            return {400, "application/json; charset=utf-8",
                    json_error(err.empty() ? "Configuración inválida" : err)};
        }
        if (!app.update_config(cfg)) {
            return {500, "application/json; charset=utf-8", json_error("No se pudo guardar la configuración")};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/tasks") {
        app.touch_web_activity();
        std::vector<TaskItem> tasks;
        std::string err;
        if (!Storage::deserialize_tasks(body, tasks, &err)) {
            return {400, "application/json; charset=utf-8",
                    json_error(err.empty() ? "Lista de tareas inválida" : err)};
        }
        if (!app.update_tasks(tasks)) {
            return {500, "application/json; charset=utf-8", json_error("No se pudieron guardar las tareas")};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/deadlines") {
        app.touch_web_activity();
        std::vector<DeadlineItem> dls;
        std::string err;
        if (!Storage::deserialize_deadlines(body, dls, &err)) {
            return {400, "application/json; charset=utf-8",
                    json_error(err.empty() ? "Lista de entregas inválida" : err)};
        }
        if (!app.update_deadlines(dls)) {
            return {500, "application/json; charset=utf-8", json_error("No se pudieron guardar las entregas")};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/quotes") {
        app.touch_web_activity();
        std::vector<QuoteItem> quotes;
        std::string err;
        if (!Storage::deserialize_quotes(body, quotes, &err)) {
            return {400, "application/json; charset=utf-8",
                    json_error(err.empty() ? "Lista de frases inválida" : err)};
        }
        if (!app.update_quotes(quotes)) {
            return {500, "application/json; charset=utf-8", json_error("No se pudieron guardar las frases")};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/backup") {
        app.touch_web_activity();
        BackupSlices slices;
        if (!parse_backup_slices(body, slices)) {
            return {400, "application/json; charset=utf-8", json_error("JSON de backup inválido")};
        }
        if (!slices.has_config && !slices.has_tasks && !slices.has_deadlines &&
            !slices.has_quotes && !slices.has_stats) {
            return {400, "application/json; charset=utf-8", json_error("El backup está vacío")};
        }

        AppConfig cfg = app.config();
        std::vector<TaskItem> tasks;
        std::vector<DeadlineItem> dls;
        std::vector<QuoteItem> quotes;
        AppStats stats = app.stats();
        std::string err;

        if (slices.has_config && !Storage::deserialize_config_preserve_secrets(slices.config, cfg, &err)) {
            return {400, "application/json; charset=utf-8",
                    json_error(err.empty() ? "Configuración de backup inválida" : err)};
        }
        if (slices.has_tasks && !Storage::deserialize_tasks(slices.tasks, tasks, &err)) {
            return {400, "application/json; charset=utf-8",
                    json_error(err.empty() ? "Tareas de backup inválidas" : err)};
        }
        if (slices.has_deadlines && !Storage::deserialize_deadlines(slices.deadlines, dls, &err)) {
            return {400, "application/json; charset=utf-8",
                    json_error(err.empty() ? "Entregas de backup inválidas" : err)};
        }
        if (slices.has_quotes && !Storage::deserialize_quotes(slices.quotes, quotes, &err)) {
            return {400, "application/json; charset=utf-8",
                    json_error(err.empty() ? "Frases de backup inválidas" : err)};
        }
        if (slices.has_stats && !Storage::deserialize_stats(slices.stats, stats)) {
            return {400, "application/json; charset=utf-8", json_error("Estadísticas de backup inválidas")};
        }

        bool saved = true;
        if (slices.has_config)    saved = app.update_config(cfg) && saved;
        if (slices.has_tasks)     saved = app.update_tasks(tasks) && saved;
        if (slices.has_deadlines) saved = app.update_deadlines(dls) && saved;
        if (slices.has_quotes)    saved = app.update_quotes(quotes) && saved;
        if (slices.has_stats)     saved = app.update_stats(stats) && saved;
        if (!saved) {
            return {500, "application/json; charset=utf-8", json_error("No se pudo guardar el backup")};
        }
        if (slices.has_stats) {
            return {200, "application/json; charset=utf-8",
                    "{\"ok\":true,\"stats_restored\":true}"};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/ota") {
        app.touch_web_activity();
        return {501, "application/json; charset=utf-8",
                json_error("OTA solo disponible en la placa ESP32-S3")};
    }

    if (method == "POST" && path == "/api/action") {
        app.touch_web_activity();
        TinyJson::Reader r(body);
        std::string action;
        bool has_index = false;
        int index_val = -1;
        if (!r.consume('{')) {
            return {400, "application/json; charset=utf-8", json_error("JSON de acción inválido")};
        }
        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) {
                return {400, "application/json; charset=utf-8", json_error("JSON de acción inválido")};
            }
            if (!r.consume(':')) {
                return {400, "application/json; charset=utf-8", json_error("JSON de acción inválido")};
            }
            if (k == "action") {
                if (!r.read_string(action)) {
                    return {400, "application/json; charset=utf-8", json_error("Campo action inválido")};
                }
            } else if (k == "index") {
                if (!r.read_int(index_val)) {
                    return {400, "application/json; charset=utf-8", json_error("Índice de tarea inválido")};
                }
                has_index = true;
            } else {
                r.skip_value();
            }
            if (!consume_next_or_end(r, '}')) {
                return {400, "application/json; charset=utf-8", json_error("JSON de acción inválido")};
            }
        }
        if (!r.consume('}')) {
            return {400, "application/json; charset=utf-8", json_error("JSON de acción inválido")};
        }
        r.skip_ws();
        if (!r.eof()) {
            return {400, "application/json; charset=utf-8", json_error("JSON de acción inválido")};
        }

        if (action == "start_focus") {
            app.start_focus();
        } else if (action == "start_warmup") {
            app.start_warmup();
        } else if (action == "start_flowtime") {
            app.start_flowtime();
        } else if (action == "hibernate") {
            app.enter_hibernate();
        } else if (action == "next_quote") {
            app.next_quote();
        } else if (action == "close_portal") {
            app.close_web_portal();
        } else if (action == "keepalive") {
            app.touch_web_activity();
        } else if (action == "select_task") {
            if (!has_index || !app.set_selected_task(index_val)) {
                return {400, "application/json; charset=utf-8",
                        json_error("Índice de tarea fuera de rango")};
            }
            std::ostringstream os;
            os << "{\"ok\":true,\"selected_task_idx\":" << index_val << "}";
            return {200, "application/json; charset=utf-8", os.str()};
        } else if (action == "sync_now") {
            bool ok = app.trigger_sync_now(false);
            app.touch_web_activity();
            std::ostringstream os;
            os << "{\"ok\":" << (ok ? "true" : "false")
               << ",\"ntp_ok\":" << (app.last_sync_ntp_ok() ? "true" : "false")
               << ",\"ics_ok\":" << (app.last_sync_ics_ok() ? "true" : "false")
               << ",\"tasks_ok\":" << (app.last_sync_tasks_ok() ? "true" : "false")
               << ",\"ap_mode\":" << (app.network_info().ap_mode ? "true" : "false");
            if (!ok) {
                const std::string& err = app.last_sync_error();
                os << ",\"error\":\"" << TinyJson::escape(err.empty() ? "Error al sincronizar" : err) << "\"";
            }
            os << "}";
            return {ok ? 200 : 502, "application/json; charset=utf-8", os.str()};
        } else if (action == "reset_stats") {
            app.reset_stats();
        } else {
            return {400, "application/json; charset=utf-8", json_error("Acción desconocida")};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    return {404, "application/json; charset=utf-8", json_error("Ruta no encontrada")};
}

} // namespace WebApi
