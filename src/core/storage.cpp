#include "core/storage.h"
#include "core/json_tiny.h"
#include <cctype>
#include <sstream>
#include <utility>

namespace Storage {

namespace {

constexpr size_t MAX_WIFI_SSID_LEN   = 32;
constexpr size_t MAX_WIFI_PASS_LEN   = 64;
constexpr size_t MAX_ICAL_URL_LEN    = 512;
constexpr size_t MAX_ICAL_FILTER_LEN = 200;
constexpr size_t MAX_TASKS_SYNC_URL_LEN = 512;
constexpr size_t MAX_SYNC_ID_LEN        = 128;
constexpr size_t MAX_NAME_LEN        = 64;
constexpr size_t MAX_TITLE_LEN       = 120;
constexpr size_t MAX_SUBJECT_CHARS   = 8;
constexpr size_t MAX_SUBJECT_BYTES   = 32;
constexpr size_t MAX_QUOTE_LEN       = 240;
constexpr size_t MAX_PROFILES        = 8;
constexpr size_t MAX_TASKS           = 40;
constexpr size_t MAX_DEADLINES       = 40;
constexpr size_t MAX_QUOTES          = 60;
constexpr size_t MAX_HISTORY         = 60;

size_t utf8_char_count(const std::string& s) {
    size_t count = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

bool has_ctrl_chars(const std::string& s) {
    for (unsigned char c : s) {
        if (c < 0x20 || c == 0x7F) return true;
    }
    return false;
}

bool starts_with_ci(const std::string& s, const char* prefix) {
    size_t i = 0;
    while (prefix[i] != '\0') {
        if (i >= s.size()) return false;
        if (std::tolower(static_cast<unsigned char>(s[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
        ++i;
    }
    return true;
}

bool is_valid_ical_url(const std::string& url) {
    if (url.empty()) return true;
    if (url.size() > MAX_ICAL_URL_LEN) return false;
    for (unsigned char c : url) {
        if (c < 0x21 || c == 0x7F) return false;
    }
    size_t scheme_len = 0;
    if (starts_with_ci(url, "https://")) scheme_len = 8;
    else if (starts_with_ci(url, "webcal://")) scheme_len = 9;
    else return false;
    return url.size() > scheme_len;
}

bool is_valid_https_url(const std::string& url, size_t max_len) {
    if (url.empty()) return true;
    if (url.size() > max_len) return false;
    for (unsigned char c : url) {
        if (c < 0x21 || c == 0x7F) return false;
    }
    if (!starts_with_ci(url, "https://")) return false;
    return url.size() > 8;
}

std::string mask_url_host_prefix(const std::string& url) {
    if (url.empty()) return "";
    size_t scheme_end = url.find("://");
    if (scheme_end == std::string::npos) return "***";
    size_t host_start = scheme_end + 3;
    size_t path_start = url.find('/', host_start);
    if (path_start == std::string::npos) {
        return url.substr(0, host_start) + "***";
    }
    return url.substr(0, path_start) + "/***";
}

bool is_masked_url(const std::string& url) {
    return url == "***" || url.find("/***") != std::string::npos;
}

bool is_valid_day_key(uint32_t k) {
    uint32_t year = k / 10000U;
    uint32_t month = (k / 100U) % 100U;
    uint32_t day = k % 100U;
    if (year < 2020U || year > 2100U || month < 1U || month > 12U || day < 1U) {
        return false;
    }
    static const uint8_t DAYS_IN_MONTH[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    uint32_t max_day = DAYS_IN_MONTH[month - 1U];
    if (month == 2U) {
        const bool leap = ((year % 4U == 0U) && (year % 100U != 0U)) || (year % 400U == 0U);
        if (leap) max_day = 29U;
    }
    return day <= max_day;
}

bool consume_next_or_end(TinyJson::Reader& r, char close_char) {
    char next = r.peek();
    if (next == close_char) return true;
    if (next == ',') {
        r.consume(',');
        return true;
    }
    return false;
}

bool fail_err(std::string* err_out, const char* msg) {
    if (err_out) *err_out = msg;
    return false;
}

bool deserialize_config_impl(const std::string& json, AppConfig& cfg, bool preserve_secrets, std::string* err_out) {
    if (err_out) err_out->clear();
    TinyJson::Reader r(json);
    if (!r.consume('{')) return fail_err(err_out, "JSON de configuración inválido");

    const AppConfig prev = cfg;
    AppConfig parsed = cfg;
    bool has_profiles = false;
    bool has_wifi_password = false;
    bool clear_wifi_password = false;
    bool has_ical_url = false;
    bool clear_ical_url = false;
    bool has_tasks_sync_url = false;
    bool clear_tasks_sync_url = false;
    std::vector<PomodoroProfile> parsed_profiles;

    while (!r.eof() && r.peek() != '}') {
        std::string key;
        if (!r.read_string(key)) return fail_err(err_out, "Clave inválida en configuración");
        if (!r.consume(':')) return fail_err(err_out, "JSON de configuración inválido");

        if (key == "active_profile_idx") {
            if (!r.read_int(parsed.active_profile_idx)) return fail_err(err_out, "active_profile_idx inválido");
        } else if (key == "daily_goal_sessions") {
            if (!r.read_int(parsed.daily_goal_sessions)) return fail_err(err_out, "daily_goal_sessions inválido");
        } else if (key == "idle_refresh_min") {
            if (!r.read_int(parsed.idle_refresh_min)) return fail_err(err_out, "idle_refresh_min inválido");
        } else if (key == "web_timeout_min") {
            if (!r.read_int(parsed.web_timeout_min)) return fail_err(err_out, "web_timeout_min inválido");
        } else if (key == "posture_reminder_min") {
            if (!r.read_int(parsed.posture_reminder_min)) return fail_err(err_out, "posture_reminder_min inválido");
        } else if (key == "streak_grace_days") {
            if (!r.read_int(parsed.streak_grace_days)) return fail_err(err_out, "streak_grace_days inválido");
        } else if (key == "auto_hibernate_min") {
            if (!r.read_int(parsed.auto_hibernate_min)) return fail_err(err_out, "auto_hibernate_min inválido");
        } else if (key == "quote_mode") {
            int qm = 0;
            if (!r.read_int(qm)) return fail_err(err_out, "quote_mode inválido");
            if (qm >= 0 && qm <= 2) parsed.quote_mode = static_cast<QuoteMode>(qm);
        } else if (key == "nightly_sync_enabled") {
            if (!r.read_bool(parsed.nightly_sync_enabled)) return fail_err(err_out, "nightly_sync_enabled inválido");
        } else if (key == "nightly_sync_hour") {
            if (!r.read_int(parsed.nightly_sync_hour)) return fail_err(err_out, "nightly_sync_hour inválido");
        } else if (key == "auto_sync_interval_hours") {
            if (!r.read_int(parsed.auto_sync_interval_hours)) return fail_err(err_out, "auto_sync_interval_hours inválido");
        } else if (key == "ical_url") {
            if (!r.read_string(parsed.ical_url)) return fail_err(err_out, "ical_url inválido");
            has_ical_url = true;
        } else if (key == "ical_filter_keywords") {
            if (!r.read_string(parsed.ical_filter_keywords)) return fail_err(err_out, "ical_filter_keywords inválido");
        } else if (key == "tasks_sync_url") {
            if (!r.read_string(parsed.tasks_sync_url)) return fail_err(err_out, "tasks_sync_url inválido");
            has_tasks_sync_url = true;
        } else if (key == "clear_tasks_sync_url") {
            if (!r.read_bool(clear_tasks_sync_url)) return fail_err(err_out, "clear_tasks_sync_url inválido");
        } else if (key == "wifi_ssid") {
            if (!r.read_string(parsed.wifi_ssid)) return fail_err(err_out, "wifi_ssid inválido");
        } else if (key == "wifi_password") {
            if (!r.read_string(parsed.wifi_password)) return fail_err(err_out, "wifi_password inválido");
            has_wifi_password = true;
        } else if (key == "clear_wifi_password") {
            if (!r.read_bool(clear_wifi_password)) return fail_err(err_out, "clear_wifi_password inválido");
        } else if (key == "clear_ical_url") {
            if (!r.read_bool(clear_ical_url)) return fail_err(err_out, "clear_ical_url inválido");
        } else if (key == "profiles") {
            if (!r.consume('[')) return fail_err(err_out, "La lista de perfiles debe ser un array");
            has_profiles = true;
            while (!r.eof() && r.peek() != ']') {
                if (parsed_profiles.size() >= MAX_PROFILES) {
                    return fail_err(err_out, "Número de perfiles inválido (máx. 8)");
                }
                if (!r.consume('{')) return fail_err(err_out, "Perfil inválido");
                PomodoroProfile p;
                while (!r.eof() && r.peek() != '}') {
                    std::string pk;
                    if (!r.read_string(pk)) return fail_err(err_out, "Campo inválido en un perfil");
                    if (!r.consume(':')) return fail_err(err_out, "JSON inválido en un perfil");
                    if (pk == "name") {
                        if (!r.read_string(p.name)) return fail_err(err_out, "Nombre de perfil inválido");
                    } else if (pk == "focus_min") {
                        if (!r.read_int(p.focus_min)) return fail_err(err_out, "focus_min inválido en perfil");
                    } else if (pk == "short_break_min") {
                        if (!r.read_int(p.short_break_min)) return fail_err(err_out, "short_break_min inválido en perfil");
                    } else if (pk == "long_break_min") {
                        if (!r.read_int(p.long_break_min)) return fail_err(err_out, "long_break_min inválido en perfil");
                    } else if (pk == "cycles_before_long") {
                        if (!r.read_int(p.cycles_before_long)) return fail_err(err_out, "cycles_before_long inválido en perfil");
                    } else {
                        if (!r.skip_value()) return fail_err(err_out, "Valor inválido en un perfil");
                    }
                    if (!consume_next_or_end(r, '}')) return fail_err(err_out, "JSON inválido en un perfil");
                }
                if (!r.consume('}')) return fail_err(err_out, "JSON inválido en un perfil");
                if (p.name.size() > MAX_NAME_LEN) {
                    return fail_err(err_out, "Nombre de perfil demasiado largo (máx. 64 bytes)");
                }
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
                if (!consume_next_or_end(r, ']')) return fail_err(err_out, "JSON inválido en lista de perfiles");
            }
            if (!r.consume(']')) return fail_err(err_out, "JSON inválido en lista de perfiles");
        } else {
            if (!r.skip_value()) return fail_err(err_out, "JSON de configuración inválido");
        }
        if (!consume_next_or_end(r, '}')) return fail_err(err_out, "JSON de configuración inválido");
    }
    if (!r.consume('}')) return fail_err(err_out, "JSON de configuración inválido");
    r.skip_ws();
    if (!r.eof()) return fail_err(err_out, "JSON de configuración inválido");

    if (preserve_secrets) {
        if (clear_wifi_password) {
            parsed.wifi_password.clear();
        } else if (!has_wifi_password || parsed.wifi_password.empty()) {
            parsed.wifi_password = prev.wifi_password;
        }

        if (clear_ical_url) {
            parsed.ical_url.clear();
        } else if (!has_ical_url || parsed.ical_url.empty() || is_masked_url(parsed.ical_url)) {
            parsed.ical_url = prev.ical_url;
        }

        if (clear_tasks_sync_url) {
            parsed.tasks_sync_url.clear();
        } else if (!has_tasks_sync_url || parsed.tasks_sync_url.empty() || is_masked_url(parsed.tasks_sync_url)) {
            parsed.tasks_sync_url = prev.tasks_sync_url;
        }
    }

    if (parsed.wifi_ssid.size() > MAX_WIFI_SSID_LEN) {
        return fail_err(err_out, "wifi_ssid demasiado largo (máx. 32 bytes)");
    }
    if (parsed.wifi_password.size() > MAX_WIFI_PASS_LEN) {
        return fail_err(err_out, "wifi_password demasiado larga (máx. 64 bytes)");
    }
    if (!is_valid_ical_url(parsed.ical_url)) {
        if (parsed.ical_url.size() > MAX_ICAL_URL_LEN) {
            return fail_err(err_out, "ical_url demasiado larga (máx. 512 bytes)");
        }
        for (unsigned char c : parsed.ical_url) {
            if (c < 0x21 || c == 0x7F) {
                return fail_err(err_out, "ical_url contiene espacios o caracteres inválidos");
            }
        }
        return fail_err(err_out, "ical_url debe empezar por https:// o webcal://");
    }
    if (parsed.ical_filter_keywords.size() > MAX_ICAL_FILTER_LEN) {
        return fail_err(err_out, "ical_filter_keywords demasiado largo (máx. 200 bytes)");
    }
    if (has_ctrl_chars(parsed.ical_filter_keywords)) {
        return fail_err(err_out, "ical_filter_keywords contiene caracteres de control inválidos");
    }
    if (!is_valid_https_url(parsed.tasks_sync_url, MAX_TASKS_SYNC_URL_LEN)) {
        if (parsed.tasks_sync_url.size() > MAX_TASKS_SYNC_URL_LEN) {
            return fail_err(err_out, "tasks_sync_url demasiado larga (máx. 512 bytes)");
        }
        for (unsigned char c : parsed.tasks_sync_url) {
            if (c < 0x21 || c == 0x7F) {
                return fail_err(err_out, "tasks_sync_url contiene espacios o caracteres inválidos");
            }
        }
        return fail_err(err_out, "tasks_sync_url debe empezar por https://");
    }

    if (has_profiles && !parsed_profiles.empty()) parsed.profiles = parsed_profiles;
    if (parsed.profiles.empty()) parsed.profiles = default_config().profiles;
    if (parsed.active_profile_idx < 0 || parsed.active_profile_idx >= static_cast<int>(parsed.profiles.size())) {
        parsed.active_profile_idx = 0;
    }
    if (parsed.daily_goal_sessions < 1) parsed.daily_goal_sessions = 1;
    if (parsed.daily_goal_sessions > 24) parsed.daily_goal_sessions = 24;
    if (parsed.idle_refresh_min < 1) parsed.idle_refresh_min = 1;
    if (parsed.idle_refresh_min > 60) parsed.idle_refresh_min = 60;
    if (parsed.web_timeout_min < 1) parsed.web_timeout_min = 1;
    if (parsed.web_timeout_min > 30) parsed.web_timeout_min = 30;
    if (parsed.posture_reminder_min < 0) parsed.posture_reminder_min = 0;
    if (parsed.posture_reminder_min > 60) parsed.posture_reminder_min = 60;
    if (parsed.streak_grace_days < 0) parsed.streak_grace_days = 0;
    if (parsed.streak_grace_days > 3) parsed.streak_grace_days = 3;
    if (parsed.auto_hibernate_min < 0) parsed.auto_hibernate_min = 0;
    if (parsed.auto_hibernate_min > 1440) parsed.auto_hibernate_min = 1440;
    if (parsed.nightly_sync_hour < 0 || parsed.nightly_sync_hour > 23) parsed.nightly_sync_hour = 4;
    if (parsed.auto_sync_interval_hours < 0) parsed.auto_sync_interval_hours = 0;
    if (parsed.auto_sync_interval_hours > 24) parsed.auto_sync_interval_hours = 24;

    cfg = parsed;
    return true;
}

std::string serialize_config_common(const AppConfig& cfg, bool redacted) {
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
    os << "  \"auto_sync_interval_hours\": " << cfg.auto_sync_interval_hours << ",\n";
    os << "  \"ical_filter_keywords\": \"" << TinyJson::escape(cfg.ical_filter_keywords) << "\",\n";
    if (redacted) {
        os << "  \"tasks_sync_url\": \"" << TinyJson::escape(mask_url_host_prefix(cfg.tasks_sync_url)) << "\",\n";
        os << "  \"tasks_sync_url_set\": " << (cfg.tasks_sync_url.empty() ? "false" : "true") << ",\n";
        os << "  \"ical_url\": \"" << TinyJson::escape(mask_url_host_prefix(cfg.ical_url)) << "\",\n";
        os << "  \"ical_url_set\": " << (cfg.ical_url.empty() ? "false" : "true") << ",\n";
        os << "  \"wifi_ssid\": \"" << TinyJson::escape(cfg.wifi_ssid) << "\",\n";
        os << "  \"wifi_password_set\": " << (cfg.wifi_password.empty() ? "false" : "true") << ",\n";
    } else {
        os << "  \"tasks_sync_url\": \"" << TinyJson::escape(cfg.tasks_sync_url) << "\",\n";
        os << "  \"ical_url\": \"" << TinyJson::escape(cfg.ical_url) << "\",\n";
        os << "  \"wifi_ssid\": \"" << TinyJson::escape(cfg.wifi_ssid) << "\",\n";
        os << "  \"wifi_password\": \"" << TinyJson::escape(cfg.wifi_password) << "\",\n";
    }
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

} // namespace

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
    cfg.auto_sync_interval_hours = 3;
    return cfg;
}

std::vector<TaskItem> default_tasks() {
    return {
        {1, "Resumir tema 4 y apuntes", false, 0, "", 0, ""},
        {2, "Resolver 10 ejercicios clave", false, 0, "", 0, ""},
        {3, "Repasar tarjetas de memoria", false, 0, "", 0, ""},
        {4, "Planificar sesión de mañana", false, 0, "", 0, ""}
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
        {"Cada asignatura que suspendas es dinero tirado en segunda matrícula y un año perdido.", "Realidad", QuoteTone::TOUGH},
        {"Si no estudias ahora, pagarás esta asignatura dos veces: en euros y en tiempo.", "Tu bolsillo", QuoteTone::TOUGH},
        {"La segunda matrícula cuesta el doble. El móvil es gratis hoy y carísimo en julio.", "Realidad", QuoteTone::TOUGH},
        {"Otro rato perdido es otra convocatoria que te va a costar dinero y meses de vida.", "Sin excusas", QuoteTone::TOUGH},
        {"¿De verdad vas a regalarle horas al scroll y pagar créditos repetidos otra vez?", "Realidad", QuoteTone::TOUGH},
        {"El tiempo que quemas hoy no vuelve, y el suspenso se paga de tu bolsillo.", "Tu futuro", QuoteTone::TOUGH},
        {"Un suspenso no es solo una nota: es dinero perdido, beca en riesgo y meses tirados.", "Realidad", QuoteTone::TOUGH},
        {"Mientras pierdes la tarde, el precio de repetir esta asignatura sigue ahí esperándote.", "Sin excusas", QuoteTone::TOUGH},
        {"Estudia ahora 40 minutos o paga cientos de euros y otro cuatrimestre por lo mismo.", "Realidad", QuoteTone::TOUGH},
        {"Cada hora que tiras hoy te la cobra el examen con intereses en dinero y estrés.", "Realidad", QuoteTone::TOUGH},
        {"No tienes tiempo que regalar ni dinero que quemar en matrículas repetidas. Arranca.", "Sin excusas", QuoteTone::TOUGH},
        {"Si suspendes por vago, pierdes la tarde de hoy, el verano entero y el dinero de la matrícula.", "Realidad", QuoteTone::TOUGH},
        {"El algoritmo del móvil gana dinero con tu atención mientras tú pierdes tiempo y carrera.", "Realidad", QuoteTone::TOUGH},
        {"Repetir asignatura es pagar dos veces por hacer lo que hoy te da pereza empezar.", "Tu bolsillo", QuoteTone::TOUGH},
        {"No estás descansando: estás tirando tiempo y comprando papeletas para pagar otra matrícula.", "Sin excusas", QuoteTone::TOUGH},
        {"Nadie te va a devolver los euros ni los meses que pierdas por no sentarte hoy.", "Realidad", QuoteTone::TOUGH},
        {"Aprobar a la primera es ahorrar dinero, verano y años de vida. Pulsa y empieza ya.", "Realidad", QuoteTone::TOUGH},
        {"Cada día en blanco te acerca a la extraordinaria y te cuesta tiempo y dinero real.", "Sin excusas", QuoteTone::TOUGH},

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
    return serialize_config_common(cfg, false);
}

std::string serialize_config_redacted(const AppConfig& cfg) {
    return serialize_config_common(cfg, true);
}

bool deserialize_config(const std::string& json, AppConfig& cfg, std::string* err_out) {
    return deserialize_config_impl(json, cfg, false, err_out);
}

bool deserialize_config_preserve_secrets(const std::string& json, AppConfig& cfg, std::string* err_out) {
    return deserialize_config_impl(json, cfg, true, err_out);
}

std::string serialize_tasks(const std::vector<TaskItem>& tasks) {
    std::ostringstream os;
    os << "[\n";
    for (size_t i = 0; i < tasks.size(); ++i) {
        const auto& t = tasks[i];
        os << "  {\"id\":" << t.id
           << ",\"title\":\"" << TinyJson::escape(t.title)
           << "\",\"subject\":\"" << TinyJson::escape(t.subject)
           << "\",\"done\":" << (t.done ? "true" : "false")
           << ",\"completed_pomodoros\":" << t.completed_pomodoros
           << ",\"target_pomodoros\":" << t.target_pomodoros;
        if (!t.sync_id.empty()) {
            os << ",\"sync_id\":\"" << TinyJson::escape(t.sync_id) << "\"";
        }
        os << "}";
        if (i + 1 < tasks.size()) os << ",";
        os << "\n";
    }
    os << "]\n";
    return os.str();
}

bool deserialize_tasks(const std::string& json, std::vector<TaskItem>& tasks, std::string* err_out) {
    if (err_out) err_out->clear();
    TinyJson::Reader r(json);
    if (!r.consume('[')) return fail_err(err_out, "JSON de tareas inválido");
    std::vector<TaskItem> out;
    uint32_t next_id = 1;
    while (!r.eof() && r.peek() != ']') {
        if (out.size() >= MAX_TASKS) return fail_err(err_out, "Demasiadas tareas (máx. 40)");
        if (!r.consume('{')) return fail_err(err_out, "JSON de tareas inválido");
        TaskItem t;
        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) return fail_err(err_out, "Campo inválido en una tarea");
            if (!r.consume(':')) return fail_err(err_out, "JSON de tareas inválido");
            if (k == "id") {
                if (!r.read_uint32(t.id)) return fail_err(err_out, "id de tarea inválido");
            } else if (k == "title") {
                if (!r.read_string(t.title)) return fail_err(err_out, "Título de tarea inválido");
            } else if (k == "subject") {
                if (!r.read_string(t.subject)) return fail_err(err_out, "Asignatura de tarea inválida");
            } else if (k == "done") {
                if (!r.read_bool(t.done)) return fail_err(err_out, "Campo done de tarea inválido");
            } else if (k == "completed_pomodoros") {
                if (!r.read_int(t.completed_pomodoros)) return fail_err(err_out, "completed_pomodoros inválido");
            } else if (k == "target_pomodoros") {
                if (!r.read_int(t.target_pomodoros)) return fail_err(err_out, "target_pomodoros inválido");
            } else if (k == "sync_id") {
                if (!r.read_string(t.sync_id)) return fail_err(err_out, "sync_id de tarea inválido");
            } else {
                if (!r.skip_value()) return fail_err(err_out, "JSON de tareas inválido");
            }
            if (!consume_next_or_end(r, '}')) return fail_err(err_out, "JSON de tareas inválido");
        }
        if (!r.consume('}')) return fail_err(err_out, "JSON de tareas inválido");
        if (t.title.size() > MAX_TITLE_LEN) {
            return fail_err(err_out, "Título de tarea demasiado largo (máx. 120 bytes)");
        }
        if (t.subject.size() > MAX_SUBJECT_BYTES || utf8_char_count(t.subject) > MAX_SUBJECT_CHARS ||
            has_ctrl_chars(t.subject)) {
            return fail_err(err_out, "Asignatura inválida (máx. 8 caracteres / 32 bytes)");
        }
        if (t.sync_id.size() > MAX_SYNC_ID_LEN || has_ctrl_chars(t.sync_id)) {
            return fail_err(err_out, "sync_id de tarea inválido (máx. 128 bytes)");
        }
        if (t.completed_pomodoros < 0) t.completed_pomodoros = 0;
        if (t.target_pomodoros < 0) t.target_pomodoros = 0;
        if (t.target_pomodoros > 20) t.target_pomodoros = 20;
        if (t.id == 0) t.id = next_id;
        if (t.id >= next_id) next_id = t.id + 1;
        if (!t.title.empty()) out.push_back(t);
        if (!consume_next_or_end(r, ']')) return fail_err(err_out, "JSON de tareas inválido");
    }
    if (!r.consume(']')) return fail_err(err_out, "JSON de tareas inválido");
    r.skip_ws();
    if (!r.eof()) return fail_err(err_out, "JSON de tareas inválido");
    tasks = std::move(out);
    return true;
}

std::string serialize_deadlines(const std::vector<DeadlineItem>& deadlines) {
    std::ostringstream os;
    os << "[\n";
    for (size_t i = 0; i < deadlines.size(); ++i) {
        const auto& d = deadlines[i];
        os << "  {\"id\":" << d.id
           << ",\"title\":\"" << TinyJson::escape(d.title)
           << "\",\"target_day_key\":" << d.target_day_key;
        if (d.from_ics) os << ",\"from_ics\":true";
        os << "}";
        if (i + 1 < deadlines.size()) os << ",";
        os << "\n";
    }
    os << "]\n";
    return os.str();
}

bool deserialize_deadlines(const std::string& json, std::vector<DeadlineItem>& deadlines, std::string* err_out) {
    if (err_out) err_out->clear();
    TinyJson::Reader r(json);
    if (!r.consume('[')) return fail_err(err_out, "JSON de entregas inválido");
    std::vector<DeadlineItem> out;
    uint32_t next_id = 1;
    while (!r.eof() && r.peek() != ']') {
        if (out.size() >= MAX_DEADLINES) return fail_err(err_out, "Demasiadas entregas (máx. 40)");
        if (!r.consume('{')) return fail_err(err_out, "JSON de entregas inválido");
        DeadlineItem d;
        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) return fail_err(err_out, "Campo inválido en una entrega");
            if (!r.consume(':')) return fail_err(err_out, "JSON de entregas inválido");
            if (k == "id") {
                if (!r.read_uint32(d.id)) return fail_err(err_out, "id de entrega inválido");
            } else if (k == "title") {
                if (!r.read_string(d.title)) return fail_err(err_out, "Título de entrega inválido");
            } else if (k == "target_day_key") {
                if (!r.read_uint32(d.target_day_key)) return fail_err(err_out, "Fecha de entrega inválida");
            } else if (k == "from_ics") {
                if (!r.read_bool(d.from_ics)) return fail_err(err_out, "Campo from_ics inválido");
            } else {
                if (!r.skip_value()) return fail_err(err_out, "JSON de entregas inválido");
            }
            if (!consume_next_or_end(r, '}')) return fail_err(err_out, "JSON de entregas inválido");
        }
        if (!r.consume('}')) return fail_err(err_out, "JSON de entregas inválido");
        if (d.title.size() > MAX_TITLE_LEN) {
            return fail_err(err_out, "Título de entrega demasiado largo (máx. 120 bytes)");
        }
        if (d.id == 0) d.id = next_id;
        if (d.id >= next_id) next_id = d.id + 1;
        if (!d.title.empty() && is_valid_day_key(d.target_day_key)) {
            out.push_back(d);
        } else if (!d.title.empty()) {
            return fail_err(err_out, "Fecha de entrega inválida");
        }
        if (!consume_next_or_end(r, ']')) return fail_err(err_out, "JSON de entregas inválido");
    }
    if (!r.consume(']')) return fail_err(err_out, "JSON de entregas inválido");
    r.skip_ws();
    if (!r.eof()) return fail_err(err_out, "JSON de entregas inválido");
    deadlines = std::move(out);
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

bool deserialize_quotes(const std::string& json, std::vector<QuoteItem>& quotes, std::string* err_out) {
    if (err_out) err_out->clear();
    TinyJson::Reader r(json);
    if (!r.consume('[')) return fail_err(err_out, "JSON de frases inválido");
    std::vector<QuoteItem> out;
    while (!r.eof() && r.peek() != ']') {
        if (out.size() >= MAX_QUOTES) return fail_err(err_out, "Demasiadas frases (máx. 60)");
        if (!r.consume('{')) return fail_err(err_out, "JSON de frases inválido");
        QuoteItem q;
        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) return fail_err(err_out, "Campo inválido en una frase");
            if (!r.consume(':')) return fail_err(err_out, "JSON de frases inválido");
            if (k == "text") {
                if (!r.read_string(q.text)) return fail_err(err_out, "Texto de frase inválido");
            } else if (k == "author") {
                if (!r.read_string(q.author)) return fail_err(err_out, "Autor de frase inválido");
            } else if (k == "tone") {
                std::string t;
                if (!r.read_string(t)) return fail_err(err_out, "Tono de frase inválido");
                q.tone = (t == "tough" || t == "presion" || t == "cana") ? QuoteTone::TOUGH : QuoteTone::MOTIVATE;
            } else {
                if (!r.skip_value()) return fail_err(err_out, "JSON de frases inválido");
            }
            if (!consume_next_or_end(r, '}')) return fail_err(err_out, "JSON de frases inválido");
        }
        if (!r.consume('}')) return fail_err(err_out, "JSON de frases inválido");
        if (q.text.size() > MAX_QUOTE_LEN) {
            return fail_err(err_out, "Texto de frase demasiado largo (máx. 240 bytes)");
        }
        if (q.author.size() > MAX_NAME_LEN) {
            return fail_err(err_out, "Autor de frase demasiado largo (máx. 64 bytes)");
        }
        if (!q.text.empty()) out.push_back(q);
        if (!consume_next_or_end(r, ']')) return fail_err(err_out, "JSON de frases inválido");
    }
    if (!r.consume(']')) return fail_err(err_out, "JSON de frases inválido");
    r.skip_ws();
    if (!r.eof()) return fail_err(err_out, "JSON de frases inválido");
    if (out.empty()) return fail_err(err_out, "Debe haber al menos una frase válida");
    quotes = std::move(out);
    return true;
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
    os << "  \"bonsai_completed_trees\": " << stats.bonsai_completed_trees << ",\n";
    os << "  \"bonsai_species\": " << stats.bonsai_species << ",\n";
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
    bool has_history = false;
    std::vector<DailyRecord> parsed_history;

    while (!r.eof() && r.peek() != '}') {
        std::string k;
        if (!r.read_string(k)) return false;
        if (!r.consume(':')) return false;
        if (k == "current_streak_days") {
            if (!r.read_int(out.current_streak_days)) return false;
        } else if (k == "best_streak_days") {
            if (!r.read_int(out.best_streak_days)) return false;
        } else if (k == "last_active_day_key") {
            if (!r.read_uint32(out.last_active_day_key)) return false;
        } else if (k == "total_sessions") {
            if (!r.read_int(out.total_sessions)) return false;
        } else if (k == "total_minutes") {
            if (!r.read_int(out.total_minutes)) return false;
        } else if (k == "total_abandoned") {
            if (!r.read_int(out.total_abandoned)) return false;
        } else if (k == "bonsai_xp") {
            if (!r.read_int(out.bonsai_xp)) return false;
        } else if (k == "bonsai_vitality") {
            if (!r.read_int(out.bonsai_vitality)) return false;
        } else if (k == "bonsai_completed_trees") {
            if (!r.read_int(out.bonsai_completed_trees)) return false;
        } else if (k == "bonsai_species") {
            if (!r.read_int(out.bonsai_species)) return false;
        } else if (k == "badges_mask" || k == "challenges_won" || k == "crates_opened") {
            if (!r.skip_value()) return false;
        } else if (k == "history") {
            if (!r.consume('[')) return false;
            has_history = true;
            while (!r.eof() && r.peek() != ']') {
                if (parsed_history.size() >= MAX_HISTORY) return false;
                if (!r.consume('{')) return false;
                DailyRecord rec;
                while (!r.eof() && r.peek() != '}') {
                    std::string hk;
                    if (!r.read_string(hk)) return false;
                    if (!r.consume(':')) return false;
                    if (hk == "day_key") {
                        if (!r.read_uint32(rec.day_key)) return false;
                    } else if (hk == "weekday") {
                        if (!r.read_int(rec.weekday)) return false;
                    } else if (hk == "sessions") {
                        if (!r.read_int(rec.sessions)) return false;
                    } else if (hk == "focus_minutes") {
                        if (!r.read_int(rec.focus_minutes)) return false;
                    } else if (hk == "abandoned") {
                        if (!r.read_int(rec.abandoned)) return false;
                    } else {
                        if (!r.skip_value()) return false;
                    }
                    if (!consume_next_or_end(r, '}')) return false;
                }
                if (!r.consume('}')) return false;
                if (rec.weekday < 0) rec.weekday = 0;
                if (rec.weekday > 6) rec.weekday = 6;
                if (rec.sessions < 0) rec.sessions = 0;
                if (rec.focus_minutes < 0) rec.focus_minutes = 0;
                if (rec.abandoned < 0) rec.abandoned = 0;
                if (is_valid_day_key(rec.day_key)) parsed_history.push_back(rec);
                if (!consume_next_or_end(r, ']')) return false;
            }
            if (!r.consume(']')) return false;
        } else {
            if (!r.skip_value()) return false;
        }
        if (!consume_next_or_end(r, '}')) return false;
    }
    if (!r.consume('}')) return false;
    r.skip_ws();
    if (!r.eof()) return false;

    if (out.current_streak_days < 0) out.current_streak_days = 0;
    if (out.best_streak_days < 0) out.best_streak_days = 0;
    if (out.total_sessions < 0) out.total_sessions = 0;
    if (out.total_minutes < 0) out.total_minutes = 0;
    if (out.total_abandoned < 0) out.total_abandoned = 0;
    if (out.bonsai_xp < 0) out.bonsai_xp = 0;
    if (out.bonsai_vitality < 0) out.bonsai_vitality = 0;
    if (out.bonsai_vitality > 3) out.bonsai_vitality = 3;
    if (out.bonsai_completed_trees < 0) out.bonsai_completed_trees = 0;
    if (out.bonsai_species < 0) out.bonsai_species = 0;
    if (out.bonsai_species > 2) out.bonsai_species = 2;
    if (has_history) out.history = std::move(parsed_history);

    stats = std::move(out);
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
    if (hal.read_file("config.json", raw)) {
        AppConfig tmp = cfg;
        if (deserialize_config(raw, tmp)) cfg = std::move(tmp);
    } else {
        save_config(hal, cfg);
    }

    if (hal.read_file("tasks.json", raw)) {
        std::vector<TaskItem> tmp;
        if (deserialize_tasks(raw, tmp)) tasks = std::move(tmp);
    } else {
        save_tasks(hal, tasks);
    }

    if (hal.read_file("deadlines.json", raw)) {
        std::vector<DeadlineItem> tmp;
        if (deserialize_deadlines(raw, tmp)) deadlines = std::move(tmp);
    } else {
        save_deadlines(hal, deadlines);
    }

    if (hal.read_file("quotes.json", raw)) {
        std::vector<QuoteItem> tmp;
        if (deserialize_quotes(raw, tmp)) quotes = std::move(tmp);
    } else {
        save_quotes(hal, quotes);
    }

    if (hal.read_file("stats.json", raw)) {
        AppStats tmp = stats;
        if (deserialize_stats(raw, tmp)) stats = std::move(tmp);
    } else {
        save_stats(hal, stats);
    }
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
