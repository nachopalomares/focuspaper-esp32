#include "web/web_api.h"
#include "core/json_tiny.h"
#include "core/storage.h"
#include "web/web_portal_html.h"
#include <sstream>

namespace WebApi {

HttpResponse handle_request(AppController& app,
                            const std::string& method,
                            const std::string& path,
                            const std::string& body) {
    if (method == "GET" && (path == "/" || path == "/index.html")) {
        return {200, "text/html; charset=utf-8", WEB_PORTAL_HTML};
    }

    if (method == "GET" && path == "/api/state") {
        std::ostringstream os;
        const auto& s = app.last_sensors();
        os << "{";
        os << "\"today_sessions\":" << app.today_sessions() << ",";
        os << "\"today_minutes\":" << app.today_minutes() << ",";
        os << "\"sensors\":{\"battery_pct\":" << s.display_battery_pct()
           << ",\"time_synced\":" << (s.time_synced ? "true" : "false") << "},";
        os << "\"config\":" << Storage::serialize_config(app.config()) << ",";
        os << "\"tasks\":" << Storage::serialize_tasks(app.tasks()) << ",";
        os << "\"deadlines\":" << Storage::serialize_deadlines(app.deadlines()) << ",";
        os << "\"quotes\":" << Storage::serialize_quotes(app.quotes()) << ",";
        os << "\"stats\":" << Storage::serialize_stats(app.stats());
        os << "}";
        return {200, "application/json; charset=utf-8", os.str()};
    }

    if (method == "POST" && path == "/api/config") {
        AppConfig cfg = app.config();
        if (Storage::deserialize_config(body, cfg)) {
            app.update_config(cfg);
            return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
        }
        return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid config\"}"};
    }

    if (method == "POST" && path == "/api/tasks") {
        std::vector<TaskItem> tasks;
        if (Storage::deserialize_tasks(body, tasks)) {
            app.update_tasks(tasks);
            return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
        }
        return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid tasks\"}"};
    }

    if (method == "POST" && path == "/api/deadlines") {
        std::vector<DeadlineItem> dls;
        if (Storage::deserialize_deadlines(body, dls)) {
            app.update_deadlines(dls);
            return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
        }
        return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid deadlines\"}"};
    }

    if (method == "POST" && path == "/api/quotes") {
        std::vector<QuoteItem> quotes;
        if (Storage::deserialize_quotes(body, quotes)) {
            app.update_quotes(quotes);
            return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
        }
        return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"invalid quotes\"}"};
    }

    if (method == "POST" && path == "/api/action") {
        TinyJson::Reader r(body);
        std::string action;
        if (r.consume('{')) {
            while (!r.eof() && r.peek() != '}') {
                std::string k;
                if (!r.read_string(k)) break;
                r.consume(':');
                if (k == "action") r.read_string(action);
                else r.skip_value();
                r.consume(',');
            }
        }
        if (action == "start_focus") app.start_focus();
        else if (action == "start_warmup") app.start_warmup();
        else if (action == "start_flowtime") app.start_flowtime();
        else if (action == "next_quote") app.next_quote();
        else if (action == "sync_now") app.trigger_sync_now();
        else if (action == "reset_stats") app.reset_stats();
        else return {400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"unknown action\"}"};
        return {200, "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    return {404, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"not found\"}"};
}

} // namespace WebApi
