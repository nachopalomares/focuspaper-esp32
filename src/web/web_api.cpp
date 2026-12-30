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

} // namespace

HttpResponse handle_request(AppController& app,
                            const std::string& method,
                            const std::string& path,
                            const std::string& body) {
    if (body.size() > MAX_API_BODY_BYTES) {
        return {413, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"payload too large\"}"};
    }

    if (path == "/favicon.ico" && (method == "GET" || method == "HEAD")) {
        return {204, "image/x-icon", ""};
    }

    // Keep local portal alive while the user is actively interacting with it
    app.touch_web_activity();

    if ((path == "/" || path == "/index.html") && (method == "GET" || method == "HEAD")) {
        return {200, "text/html; charset=utf-8", (method == "HEAD") ? "" : WEB_PORTAL_HTML};
    }

    if (method == "GET" && path == "/api/state") {
        std::ostringstream os;
        const auto& s = app.last_sensors();
        os << "{";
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
        AppConfig cfg = app.config();
        if (!Storage::deserialize_config_preserve_secrets(body, cfg)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid config\"}"};
        }
        if (!app.update_config(cfg)) {
            return {500, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"save failed\"}"};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/tasks") {
        std::vector<TaskItem> tasks;
        if (!Storage::deserialize_tasks(body, tasks)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid tasks\"}"};
        }
        if (!app.update_tasks(tasks)) {
            return {500, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"save failed\"}"};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/deadlines") {
        std::vector<DeadlineItem> dls;
        if (!Storage::deserialize_deadlines(body, dls)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid deadlines\"}"};
        }
        if (!app.update_deadlines(dls)) {
            return {500, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"save failed\"}"};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/quotes") {
        std::vector<QuoteItem> quotes;
        if (!Storage::deserialize_quotes(body, quotes)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid quotes\"}"};
        }
        if (!app.update_quotes(quotes)) {
            return {500, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"save failed\"}"};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/backup") {
        BackupSlices slices;
        if (!parse_backup_slices(body, slices)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid backup json\"}"};
        }
        if (!slices.has_config && !slices.has_tasks && !slices.has_deadlines &&
            !slices.has_quotes && !slices.has_stats) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"empty backup\"}"};
        }

        AppConfig cfg = app.config();
        std::vector<TaskItem> tasks;
        std::vector<DeadlineItem> dls;
        std::vector<QuoteItem> quotes;
        AppStats stats = app.stats();

        if (slices.has_config && !Storage::deserialize_config_preserve_secrets(slices.config, cfg)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid backup config\"}"};
        }
        if (slices.has_tasks && !Storage::deserialize_tasks(slices.tasks, tasks)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid backup tasks\"}"};
        }
        if (slices.has_deadlines && !Storage::deserialize_deadlines(slices.deadlines, dls)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid backup deadlines\"}"};
        }
        if (slices.has_quotes && !Storage::deserialize_quotes(slices.quotes, quotes)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid backup quotes\"}"};
        }
        if (slices.has_stats && !Storage::deserialize_stats(slices.stats, stats)) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid backup stats\"}"};
        }

        bool saved = true;
        if (slices.has_config)    saved = app.update_config(cfg) && saved;
        if (slices.has_tasks)     saved = app.update_tasks(tasks) && saved;
        if (slices.has_deadlines) saved = app.update_deadlines(dls) && saved;
        if (slices.has_quotes)    saved = app.update_quotes(quotes) && saved;
        if (slices.has_stats)     saved = app.update_stats(stats) && saved;
        if (!saved) {
            return {500, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"save failed\"}"};
        }
        if (slices.has_stats) {
            return {200, "application/json; charset=utf-8",
                    "{\"ok\":true,\"stats_restored\":true}"};
        }
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    if (method == "POST" && path == "/api/ota") {
        return {501, "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"OTA solo disponible en la placa ESP32-S3\"}"};
    }

    if (method == "POST" && path == "/api/action") {
        TinyJson::Reader r(body);
        std::string action;
        if (!r.consume('{')) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid action json\"}"};
        }
        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) {
                return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid action json\"}"};
            }
            if (!r.consume(':')) {
                return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid action json\"}"};
            }
            if (k == "action") {
                if (!r.read_string(action)) {
                    return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid action\"}"};
                }
            } else {
                r.skip_value();
            }
            if (!consume_next_or_end(r, '}')) {
                return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid action json\"}"};
            }
        }
        if (!r.consume('}')) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid action json\"}"};
        }
        r.skip_ws();
        if (!r.eof()) {
            return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid action json\"}"};
        }

        if (action == "start_focus") app.start_focus();
        else if (action == "start_warmup") app.start_warmup();
        else if (action == "start_flowtime") app.start_flowtime();
        else if (action == "next_quote") app.next_quote();
        else if (action == "sync_now") {
            bool ok = app.trigger_sync_now();
            if (!ok) {
                return {502, "application/json; charset=utf-8",
                        "{\"ok\":false,\"error\":\"Error al sincronizar\"}"};
            }
        } else if (action == "reset_stats") app.reset_stats();
        else return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"unknown action\"}"};
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    return {404, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"not found\"}"};
}

} // namespace WebApi
