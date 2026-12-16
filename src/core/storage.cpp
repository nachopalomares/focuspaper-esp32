#include "core/storage.h"
#include "core/json_tiny.h"
#include <sstream>

namespace Storage {

AppConfig default_config() {
    AppConfig cfg;
    cfg.profiles = {
        {"Clásico",   25, 5,  15, 4},
        {"Profundo",  50, 10, 20, 3},
        {"Maratón",   90, 20, 30, 2},
        {"Sprint",    15, 3,  10, 4}
    };
    cfg.active_profile_idx = 0;
    cfg.daily_goal_sessions = 6;
    cfg.idle_refresh_min = 30; // No clock -> rotates motivational/tough quotes every 30 min (months of battery!)
    cfg.web_timeout_min = 5;
    cfg.posture_reminder_min = 10;
    cfg.quote_mode = QuoteMode::AUTO;
    cfg.nightly_sync_enabled = true;
    cfg.nightly_sync_hour = 4;
    return cfg;
}

std::vector<TaskItem> default_tasks() {
    return {
        {1, "Resumir tema 4 y apuntes", false, 0},
        {2, "Resolver 10 ejercicios clave", false, 0},
        {3, "Repasar tarjetas de memoria", false, 0},
        {4, "Planificar sesión de mañana", false, 0}
    };
}

std::vector<DeadlineItem> default_deadlines() {
    return {
        {1, "Examen Sistemas", 20261223},
        {2, "Entrega Proyecto", 20270112},
        {3, "Parcial Redes", 20270128}
    };
}

std::vector<QuoteItem> default_quotes() {
    return {
        // Frases de presión / "caña" para arrancarte cuando llevas 0 sesiones hoy
        {"Cero sesiones hoy. El examen sigue acercándose mientras miras otra cosa.", "Realidad", QuoteTone::TOUGH},
        {"¿Otra vez diciéndote que empiezas en cinco minutos? Pulsa y arranca ya.", "Realidad", QuoteTone::TOUGH},
        {"Nadie va a estudiar ni sacar tus objetivos por ti. Deja el móvil.", "Sin excusas", QuoteTone::TOUGH},
        {"El tiempo que estás perdiendo ahora es el agobio que tendrás la noche antes.", "Realidad", QuoteTone::TOUGH},
        {"Tener planes sin sentarte a cumplirlos es solo una forma bonita de fallar.", "Sin excusas", QuoteTone::TOUGH},
        {"Cada minuto que procrastinas te aleja de lo que dices que quieres.", "Realidad", QuoteTone::TOUGH},
        {"Si hoy tampoco haces un solo bloque, mañana te costará el doble empezar.", "Sin excusas", QuoteTone::TOUGH},
        {"Menos pensar en empezar y más empezar. Solo son 25 minutos.", "Realidad", QuoteTone::TOUGH},

        // Frases motivadoras / disciplina para mantener el ritmo y descansar bien
        {"La disciplina pesa gramos; el arrepentimiento, toneladas.", "Jim Rohn", QuoteTone::MOTIVATE},
        {"Un paso pequeño cada día vence a la perfección postergada.", "Anónimo", QuoteTone::MOTIVATE},
        {"Ya tienes inercia: un bloque más y hoy habrás ganado el día.", "FocusPaper", QuoteTone::MOTIVATE},
        {"Enfócate en el proceso, los resultados llegarán solos.", "James Clear", QuoteTone::MOTIVATE},
        {"Haz menos cosas, pero hazlas con atención completa.", "Cal Newport", QuoteTone::MOTIVATE},
        {"Cada bloque terminado construye el hábito que quieres.", "FocusPaper", QuoteTone::MOTIVATE},
        {"Descansar a tiempo también es parte de rendir al máximo.", "FocusPaper", QuoteTone::MOTIVATE},
        {"Protege tu atención como tu recurso más valioso.", "Séneca", QuoteTone::MOTIVATE}
    };
}

AppStats default_stats() {
    AppStats s;
    return s;
}

std::string serialize_config(const AppConfig& cfg) {
    std::ostringstream os;
    os << "{\n";
    os << "  \"active_profile_idx\": " << cfg.active_profile_idx << ",\n";
    os << "  \"daily_goal_sessions\": " << cfg.daily_goal_sessions << ",\n";
    os << "  \"idle_refresh_min\": " << cfg.idle_refresh_min << ",\n";
    os << "  \"web_timeout_min\": " << cfg.web_timeout_min << ",\n";
    os << "  \"posture_reminder_min\": " << cfg.posture_reminder_min << ",\n";
    os << "  \"streak_grace_days\": " << cfg.streak_grace_days << ",\n";
    os << "  \"auto_hibernate_min\": " << cfg.auto_hibernate_min << ",\n";
    os << "  \"quote_mode\": " << static_cast<int>(cfg.quote_mode) << ",\n";
    os << "  \"nightly_sync_enabled\": " << (cfg.nightly_sync_enabled ? "true" : "false") << ",\n";
    os << "  \"nightly_sync_hour\": " << cfg.nightly_sync_hour << ",\n";
    os << "  \"ical_url\": \"" << TinyJson::escape(cfg.ical_url) << "\",\n";
    os << "  \"wifi_ssid\": \"" << TinyJson::escape(cfg.wifi_ssid) << "\",\n";
    os << "  \"wifi_password\": \"" << TinyJson::escape(cfg.wifi_password) << "\",\n";
    os << "  \"profiles\": [\n";
    for (size_t i = 0; i < cfg.profiles.size(); ++i) {
        const auto& p = cfg.profiles[i];
        os << "    {\"name\":\"" << TinyJson::escape(p.name)
           << "\",\"focus_min\":" << p.focus_min
           << ",\"short_break_min\":" << p.short_break_min
           << ",\"long_break_min\":" << p.long_break_min
           << ",\"cycles_before_long\":" << p.cycles_before_long << "}";
        if (i + 1 < cfg.profiles.size()) os << ",";
        os << "\n";
    }
    os << "  ]\n}\n";
    return os.str();
}

bool deserialize_config(const std::string& json, AppConfig& cfg) {
    TinyJson::Reader r(json);
    if (!r.consume('{')) return false;
    AppConfig parsed = cfg;
    bool has_profiles = false;
    std::vector<PomodoroProfile> parsed_profiles;

    while (!r.eof() && r.peek() != '}') {
        std::string key;
        if (!r.read_string(key)) return false;
        if (!r.consume(':')) return false;

        if (key == "active_profile_idx") r.read_int(parsed.active_profile_idx);
        else if (key == "daily_goal_sessions") r.read_int(parsed.daily_goal_sessions);
        else if (key == "idle_refresh_min") r.read_int(parsed.idle_refresh_min);
        else if (key == "web_timeout_min") r.read_int(parsed.web_timeout_min);
        else if (key == "posture_reminder_min") r.read_int(parsed.posture_reminder_min);
        else if (key == "streak_grace_days") r.read_int(parsed.streak_grace_days);
        else if (key == "auto_hibernate_min") r.read_int(parsed.auto_hibernate_min);
        else if (key == "quote_mode") {
            int qm = 0;
            if (r.read_int(qm) && qm >= 0 && qm <= 2) parsed.quote_mode = static_cast<QuoteMode>(qm);
        }
        else if (key == "nightly_sync_enabled") r.read_bool(parsed.nightly_sync_enabled);
        else if (key == "nightly_sync_hour") r.read_int(parsed.nightly_sync_hour);
        else if (key == "ical_url") r.read_string(parsed.ical_url);
        else if (key == "wifi_ssid") r.read_string(parsed.wifi_ssid);
        else if (key == "wifi_password") r.read_string(parsed.wifi_password);
        else if (key == "profiles" && r.consume('[')) {
            has_profiles = true;
            while (!r.eof() && r.peek() != ']') {
                if (!r.consume('{')) break;
                PomodoroProfile p;
                while (!r.eof() && r.peek() != '}') {
                    std::string pk;
                    if (!r.read_string(pk)) break;
                    r.consume(':');
                    if (pk == "name") r.read_string(p.name);
                    else if (pk == "focus_min") r.read_int(p.focus_min);
                    else if (pk == "short_break_min") r.read_int(p.short_break_min);
                    else if (pk == "long_break_min") r.read_int(p.long_break_min);
                    else if (pk == "cycles_before_long") r.read_int(p.cycles_before_long);
                    else r.skip_value();
                    r.consume(',');
                }
                r.consume('}');
                if (p.focus_min < 1) p.focus_min = 1;
                if (p.focus_min > 180) p.focus_min = 180;
                if (p.short_break_min < 1) p.short_break_min = 1;
                if (p.short_break_min > 60) p.short_break_min = 60;
                if (p.long_break_min < 1) p.long_break_min = 5;
                if (p.long_break_min > 90) p.long_break_min = 90;
                if (p.cycles_before_long < 1) p.cycles_before_long = 1;
                if (p.cycles_before_long > 12) p.cycles_before_long = 12;
                if (p.name.empty()) p.name = "Perfil";
                parsed_profiles.push_back(p);
                r.consume(',');
            }
            r.consume(']');
        } else {
            r.skip_value();
        }
        r.consume(',');
    }
    r.consume('}');

    if (has_profiles && !parsed_profiles.empty()) parsed.profiles = parsed_profiles;
    if (parsed.profiles.empty()) parsed.profiles = default_config().profiles;
    if (parsed.active_profile_idx < 0 || parsed.active_profile_idx >= static_cast<int>(parsed.profiles.size())) {
        parsed.active_profile_idx = 0;
    }
    if (parsed.daily_goal_sessions < 1) parsed.daily_goal_sessions = 1;
    if (parsed.idle_refresh_min < 1) parsed.idle_refresh_min = 1;
    if (parsed.idle_refresh_min > 60) parsed.idle_refresh_min = 60;
    if (parsed.web_timeout_min < 1) parsed.web_timeout_min = 5;
    if (parsed.posture_reminder_min < 0) parsed.posture_reminder_min = 0;
    if (parsed.posture_reminder_min > 60) parsed.posture_reminder_min = 60;
    if (parsed.streak_grace_days < 0) parsed.streak_grace_days = 0;
    if (parsed.streak_grace_days > 3) parsed.streak_grace_days = 3;
    if (parsed.auto_hibernate_min < 0) parsed.auto_hibernate_min = 0;
    if (parsed.auto_hibernate_min > 1440) parsed.auto_hibernate_min = 1440;
    if (parsed.nightly_sync_hour < 0 || parsed.nightly_sync_hour > 23) parsed.nightly_sync_hour = 4;
    cfg = parsed;
    return true;
}

std::string serialize_tasks(const std::vector<TaskItem>& tasks) {
    std::ostringstream os;
    os << "[\n";
    for (size_t i = 0; i < tasks.size(); ++i) {
        const auto& t = tasks[i];
        os << "  {\"id\":" << t.id
           << ",\"title\":\"" << TinyJson::escape(t.title)
           << "\",\"done\":" << (t.done ? "true" : "false")
           << ",\"completed_pomodoros\":" << t.completed_pomodoros << "}";
        if (i + 1 < tasks.size()) os << ",";
        os << "\n";
    }
    os << "]\n";
    return os.str();
}

bool deserialize_tasks(const std::string& json, std::vector<TaskItem>& tasks) {
    TinyJson::Reader r(json);
    if (!r.consume('[')) return false;
    std::vector<TaskItem> out;
    uint32_t next_id = 1;
    while (!r.eof() && r.peek() != ']') {
        if (!r.consume('{')) break;
        TaskItem t;
        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) break;
            r.consume(':');
            if (k == "id") r.read_uint32(t.id);
            else if (k == "title") r.read_string(t.title);
            else if (k == "done") r.read_bool(t.done);
            else if (k == "completed_pomodoros") r.read_int(t.completed_pomodoros);
            else r.skip_value();
            r.consume(',');
        }
        r.consume('}');
        if (t.id == 0) t.id = next_id;
        if (t.id >= next_id) next_id = t.id + 1;
        if (!t.title.empty()) out.push_back(t);
        r.consume(',');
    }
    r.consume(']');
    tasks = out;
    return true;
}

std::string serialize_deadlines(const std::vector<DeadlineItem>& deadlines) {
    std::ostringstream os;
    os << "[\n";
    for (size_t i = 0; i < deadlines.size(); ++i) {
        const auto& d = deadlines[i];
        os << "  {\"id\":" << d.id
           << ",\"title\":\"" << TinyJson::escape(d.title)
           << "\",\"target_day_key\":" << d.target_day_key << "}";
        if (i + 1 < deadlines.size()) os << ",";
        os << "\n";
    }
    os << "]\n";
    return os.str();
}

bool deserialize_deadlines(const std::string& json, std::vector<DeadlineItem>& deadlines) {
    TinyJson::Reader r(json);
    if (!r.consume('[')) return false;
    std::vector<DeadlineItem> out;
    uint32_t next_id = 1;
    while (!r.eof() && r.peek() != ']') {
        if (!r.consume('{')) break;
        DeadlineItem d;
        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) break;
            r.consume(':');
            if (k == "id") r.read_uint32(d.id);
            else if (k == "title") r.read_string(d.title);
            else if (k == "target_day_key") r.read_uint32(d.target_day_key);
            else r.skip_value();
            r.consume(',');
        }
        r.consume('}');
        if (d.id == 0) d.id = next_id;
        if (d.id >= next_id) next_id = d.id + 1;
        if (!d.title.empty() && d.target_day_key >= 20200101) out.push_back(d);
        r.consume(',');
    }
    r.consume(']');
    deadlines = out;
    return true;
}

std::string serialize_quotes(const std::vector<QuoteItem>& quotes) {
    std::ostringstream os;
    os << "[\n";
    for (size_t i = 0; i < quotes.size(); ++i) {
        os << "  {\"text\":\"" << TinyJson::escape(quotes[i].text)
           << "\",\"author\":\"" << TinyJson::escape(quotes[i].author)
           << "\",\"tone\":\"" << (quotes[i].tone == QuoteTone::TOUGH ? "tough" : "motivate") << "\"}";
        if (i + 1 < quotes.size()) os << ",";
        os << "\n";
    }
    os << "]\n";
    return os.str();
}

bool deserialize_quotes(const std::string& json, std::vector<QuoteItem>& quotes) {
    TinyJson::Reader r(json);
    if (!r.consume('[')) return false;
    std::vector<QuoteItem> out;
    while (!r.eof() && r.peek() != ']') {
        if (!r.consume('{')) break;
        QuoteItem q;
        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) break;
            r.consume(':');
            if (k == "text") r.read_string(q.text);
            else if (k == "author") r.read_string(q.author);
            else if (k == "tone") {
                std::string t;
                if (r.read_string(t)) {
                    q.tone = (t == "tough" || t == "presion" || t == "cana") ? QuoteTone::TOUGH : QuoteTone::MOTIVATE;
                }
            }
            else r.skip_value();
            r.consume(',');
        }
        r.consume('}');
        if (!q.text.empty()) out.push_back(q);
        r.consume(',');
    }
    r.consume(']');
    if (!out.empty()) quotes = out;
    return !out.empty();
}

std::string serialize_stats(const AppStats& stats) {
    std::ostringstream os;
    os << "{\n";
    os << "  \"current_streak_days\": " << stats.current_streak_days << ",\n";
    os << "  \"best_streak_days\": " << stats.best_streak_days << ",\n";
    os << "  \"last_active_day_key\": " << stats.last_active_day_key << ",\n";
    os << "  \"total_sessions\": " << stats.total_sessions << ",\n";
    os << "  \"total_minutes\": " << stats.total_minutes << ",\n";
    os << "  \"total_abandoned\": " << stats.total_abandoned << ",\n";
    os << "  \"bonsai_xp\": " << stats.bonsai_xp << ",\n";
    os << "  \"bonsai_vitality\": " << stats.bonsai_vitality << ",\n";
    os << "  \"badges_mask\": " << stats.badges_mask << ",\n";
    os << "  \"challenges_won\": " << stats.challenges_won << ",\n";
    os << "  \"crates_opened\": " << stats.crates_opened << ",\n";
    os << "  \"history\": [\n";
    for (size_t i = 0; i < stats.history.size(); ++i) {
        const auto& h = stats.history[i];
        os << "    {\"day_key\":" << h.day_key
           << ",\"weekday\":" << h.weekday
           << ",\"sessions\":" << h.sessions
           << ",\"focus_minutes\":" << h.focus_minutes
           << ",\"abandoned\":" << h.abandoned << "}";
        if (i + 1 < stats.history.size()) os << ",";
        os << "\n";
    }
    os << "  ]\n}\n";
    return os.str();
}

bool deserialize_stats(const std::string& json, AppStats& stats) {
    TinyJson::Reader r(json);
    if (!r.consume('{')) return false;
    AppStats out = stats;
    out.history.clear();
    while (!r.eof() && r.peek() != '}') {
        std::string k;
        if (!r.read_string(k)) return false;
        r.consume(':');
        if (k == "current_streak_days") r.read_int(out.current_streak_days);
        else if (k == "best_streak_days") r.read_int(out.best_streak_days);
        else if (k == "last_active_day_key") r.read_uint32(out.last_active_day_key);
        else if (k == "total_sessions") r.read_int(out.total_sessions);
        else if (k == "total_minutes") r.read_int(out.total_minutes);
        else if (k == "total_abandoned") r.read_int(out.total_abandoned);
        else if (k == "bonsai_xp") r.read_int(out.bonsai_xp);
        else if (k == "bonsai_vitality") r.read_int(out.bonsai_vitality);
        else if (k == "badges_mask") r.read_uint32(out.badges_mask);
        else if (k == "challenges_won") r.read_int(out.challenges_won);
        else if (k == "crates_opened") r.read_int(out.crates_opened);
        else if (k == "history" && r.consume('[')) {
            while (!r.eof() && r.peek() != ']') {
                if (!r.consume('{')) break;
                DailyRecord rec;
                while (!r.eof() && r.peek() != '}') {
                    std::string hk;
                    if (!r.read_string(hk)) break;
                    r.consume(':');
                    if (hk == "day_key") r.read_uint32(rec.day_key);
                    else if (hk == "weekday") r.read_int(rec.weekday);
                    else if (hk == "sessions") r.read_int(rec.sessions);
                    else if (hk == "focus_minutes") r.read_int(rec.focus_minutes);
                    else if (hk == "abandoned") r.read_int(rec.abandoned);
                    else r.skip_value();
                    r.consume(',');
                }
                r.consume('}');
                if (rec.day_key > 0) out.history.push_back(rec);
                r.consume(',');
            }
            r.consume(']');
        } else {
            r.skip_value();
        }
        r.consume(',');
    }
    r.consume('}');
    if (out.bonsai_xp < 0) out.bonsai_xp = 0;
    if (out.bonsai_vitality < 0) out.bonsai_vitality = 0;
    if (out.bonsai_vitality > 3) out.bonsai_vitality = 3;
    out.badges_mask &= 0x0FFFu;
    stats = out;
    return true;
}

void load_all(IPlatformHAL& hal, AppConfig& cfg, std::vector<TaskItem>& tasks,
              std::vector<DeadlineItem>& deadlines, std::vector<QuoteItem>& quotes,
              AppStats& stats) {
    cfg = default_config();
    tasks = default_tasks();
    deadlines = default_deadlines();
    quotes = default_quotes();
    stats = default_stats();

    std::string raw;
    if (hal.read_file("config.json", raw)) deserialize_config(raw, cfg);
    else save_config(hal, cfg);

    if (hal.read_file("tasks.json", raw)) deserialize_tasks(raw, tasks);
    else save_tasks(hal, tasks);

    if (hal.read_file("deadlines.json", raw)) deserialize_deadlines(raw, deadlines);
    else save_deadlines(hal, deadlines);

    if (hal.read_file("quotes.json", raw)) deserialize_quotes(raw, quotes);
    else save_quotes(hal, quotes);

    if (hal.read_file("stats.json", raw)) deserialize_stats(raw, stats);
    else save_stats(hal, stats);
}

bool save_config(IPlatformHAL& hal, const AppConfig& cfg) {
    return hal.write_file("config.json", serialize_config(cfg));
}
bool save_tasks(IPlatformHAL& hal, const std::vector<TaskItem>& tasks) {
    return hal.write_file("tasks.json", serialize_tasks(tasks));
}
bool save_deadlines(IPlatformHAL& hal, const std::vector<DeadlineItem>& deadlines) {
    return hal.write_file("deadlines.json", serialize_deadlines(deadlines));
}
bool save_quotes(IPlatformHAL& hal, const std::vector<QuoteItem>& quotes) {
    return hal.write_file("quotes.json", serialize_quotes(quotes));
}
bool save_stats(IPlatformHAL& hal, const AppStats& stats) {
    return hal.write_file("stats.json", serialize_stats(stats));
}

} // namespace Storage
