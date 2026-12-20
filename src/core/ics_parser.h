#pragma once

#include "core/data_model.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

// Zero-dependency streaming RFC 5545 iCalendar (.ics) parser tailored for Apple iCloud webcal:// feeds.
// Supports line unfolding without buffering all lines in RAM, VALARM skipping, STATUS:CANCELLED,
// UTC 'Z' -> CET/CEST conversion, keyword filtering, and basic FREQ=WEEKLY RRULE expansion.
namespace IcsParser {

inline bool starts_with_ci(const std::string& s, const char* prefix) {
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

inline bool equals_ci(const std::string& a, const char* b) {
    size_t i = 0;
    while (b[i] != '\0') {
        if (i >= a.size()) return false;
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
        ++i;
    }
    return i == a.size();
}

inline std::string trim_ws(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// Lowercase helper for ASCII and 2-byte UTF-8 Latin-1 uppercase letters (U+00C0..U+00DE -> +0x20).
inline std::string to_lower_utf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80u) {
            out.push_back(static_cast<char>(std::tolower(c)));
            ++i;
        } else if (c == 0xC3u && i + 1 < s.size()) {
            unsigned char c2 = static_cast<unsigned char>(s[i + 1]);
            // U+00C0 (C3 80) .. U+00DE (C3 9E), excluding U+00D7 (multiplication sign)
            if (c2 >= 0x80u && c2 <= 0x9Eu && c2 != 0x97u) {
                out.push_back(static_cast<char>(0xC3u));
                out.push_back(static_cast<char>(c2 + 0x20u));
            } else {
                out.push_back(static_cast<char>(c));
                out.push_back(static_cast<char>(c2));
            }
            i += 2;
        } else {
            out.push_back(static_cast<char>(c));
            ++i;
        }
    }
    return out;
}

inline std::string normalize_url(const std::string& url) {
    std::string trimmed = trim_ws(url);
    if (starts_with_ci(trimmed, "webcal://")) {
        return "https://" + trimmed.substr(9);
    }
    return trimmed;
}

inline std::string unescape_ics_text(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char n = s[++i];
            if (n == 'n' || n == 'N') out += ' ';
            else out += n;
        } else {
            out += s[i];
        }
    }
    return trim_ws(out);
}

inline void utf8_safe_cap(std::string& s, size_t max_bytes) {
    if (s.size() <= max_bytes) return;
    size_t cut = max_bytes;
    while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0u) == 0x80u) {
        --cut;
    }
    s.resize(cut);
}

inline bool is_leap_year(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

inline int days_in_month(int y, int m) {
    static const int DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) return 0;
    if (m == 2 && is_leap_year(y)) return 29;
    return DAYS[m - 1];
}

inline bool is_valid_ymd(int y, int m, int d) {
    if (y < 2020 || y > 2199 || m < 1 || m > 12) return false;
    return d >= 1 && d <= days_in_month(y, m);
}

// Howard Hinnant's civil <-> serial day conversions (1970-01-01 == 0).
inline int64_t ymd_to_serial(int y, int m, int d) {
    y -= (m <= 2) ? 1 : 0;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153u * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2u) / 5u +
                         static_cast<unsigned>(d) - 1u;
    const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return static_cast<int64_t>(era) * 146097 + static_cast<int64_t>(doe) - 719468;
}

inline int64_t day_key_to_serial(uint32_t day_key) {
    int y = static_cast<int>(day_key / 10000u);
    int m = static_cast<int>((day_key / 100u) % 100u);
    int d = static_cast<int>(day_key % 100u);
    return ymd_to_serial(y, m, d);
}

inline uint32_t serial_to_day_key(int64_t z) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    int64_t y = static_cast<int64_t>(yoe) + era * 400;
    const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    const unsigned mp = (5u * doy + 2u) / 153u;
    const unsigned d = doy - (153u * mp + 2u) / 5u + 1u;
    const unsigned m = mp + (mp < 10u ? 3u : static_cast<unsigned>(-9));
    y += (m <= 2u) ? 1 : 0;
    return static_cast<uint32_t>(y * 10000 + static_cast<int64_t>(m) * 100 + static_cast<int64_t>(d));
}

// Returns 0=Mon .. 6=Sun from serial day (1970-01-01 was Thursday == 3).
inline int serial_to_dow_mon0(int64_t z) {
    int64_t w = (z + 3) % 7;
    if (w < 0) w += 7;
    return static_cast<int>(w);
}

// Day of week for Gregorian date: 0=Sun..6=Sat (Sakamoto's algorithm)
inline int dow_sun0(int y, int m, int d) {
    static const int T[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + T[m - 1] + d) % 7;
}

inline int last_sunday_of_month(int y, int m) {
    int dim = days_in_month(y, m);
    int wd = dow_sun0(y, m, dim);
    return dim - wd;
}

// EU (Spain/CET-CEST) offset in hours from UTC: +2 during CEST, +1 during CET.
// DST starts last Sunday of March at 01:00 UTC and ends last Sunday of October at 01:00 UTC.
inline int cet_cest_offset_hours(int y, int m, int d, int hour) {
    if (m < 3 || m > 10) return 1;
    if (m > 3 && m < 10) return 2;
    int ls = last_sunday_of_month(y, m);
    if (m == 3) {
        if (d < ls) return 1;
        if (d > ls) return 2;
        return (hour >= 1) ? 2 : 1;
    }
    // October
    if (d < ls) return 2;
    if (d > ls) return 1;
    return (hour >= 1) ? 1 : 2;
}

inline void add_one_day(int& y, int& m, int& d) {
    ++d;
    if (d > days_in_month(y, m)) {
        d = 1;
        ++m;
        if (m > 12) {
            m = 1;
            ++y;
        }
    }
}

inline uint32_t parse_dtstart_day_key(const std::string& val) {
    // Matches YYYYMMDD at start of value; converts trailing 'Z' UTC timestamps to CET/CEST local date.
    if (val.size() < 8) return 0;
    for (int i = 0; i < 8; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(val[i]))) return 0;
    }
    int y = (val[0] - '0') * 1000 + (val[1] - '0') * 100 + (val[2] - '0') * 10 + (val[3] - '0');
    int m = (val[4] - '0') * 10 + (val[5] - '0');
    int d = (val[6] - '0') * 10 + (val[7] - '0');
    if (!is_valid_ymd(y, m, d)) return 0;

    // Handle UTC timestamp format: YYYYMMDDTHHMMSSZ (or YYYYMMDDTHHMMZ)
    if (val.size() >= 14 && (val[8] == 'T' || val[8] == 't')) {
        size_t zpos = val.find_first_of("Zz", 9);
        bool is_utc = (zpos != std::string::npos && zpos == val.size() - 1);
        if (is_utc &&
            std::isdigit(static_cast<unsigned char>(val[9])) &&
            std::isdigit(static_cast<unsigned char>(val[10])) &&
            std::isdigit(static_cast<unsigned char>(val[11])) &&
            std::isdigit(static_cast<unsigned char>(val[12]))) {
            int hh = (val[9] - '0') * 10 + (val[10] - '0');
            if (hh >= 0 && hh <= 23) {
                int local_h = hh + cet_cest_offset_hours(y, m, d, hh);
                if (local_h >= 24) {
                    add_one_day(y, m, d);
                }
            }
        }
    }

    return static_cast<uint32_t>(y * 10000 + m * 100 + d);
}

// Finds the first ':' outside double-quoted parameter values (handles ALTREP="http://...").
inline size_t find_prop_value_colon(const std::string& line) {
    bool in_quotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            in_quotes = !in_quotes;
        } else if (c == ':' && !in_quotes) {
            return i;
        }
    }
    return std::string::npos;
}

inline std::vector<std::string> split_keywords(const std::string& filter_csv) {
    std::vector<std::string> keys;
    size_t i = 0;
    while (i < filter_csv.size()) {
        size_t comma = filter_csv.find(',', i);
        std::string tok = (comma == std::string::npos)
                              ? filter_csv.substr(i)
                              : filter_csv.substr(i, comma - i);
        tok = to_lower_utf8(trim_ws(tok));
        if (!tok.empty()) keys.push_back(std::move(tok));
        if (comma == std::string::npos) break;
        i = comma + 1;
    }
    return keys;
}

inline bool matches_keywords(const std::string& summary, const std::vector<std::string>& keywords) {
    if (keywords.empty()) return true;
    std::string lower = to_lower_utf8(summary);
    for (const auto& kw : keywords) {
        if (lower.find(kw) != std::string::npos) return true;
    }
    return false;
}

struct WeeklyRule {
    bool valid = false;
    int interval = 1;
    uint8_t byday_mask = 0; // bit 0=MO .. bit 6=SU
    bool has_until = false;
    uint32_t until_key = 0;
    bool has_count = false;
    int count = 0;
};

inline int parse_byday_token(const std::string& tok) {
    if (tok.size() < 2) return -1;
    // Take trailing 2 letters (ignores optional ordinal prefixes if present)
    std::string code = tok.substr(tok.size() - 2);
    if (equals_ci(code, "MO")) return 0;
    if (equals_ci(code, "TU")) return 1;
    if (equals_ci(code, "WE")) return 2;
    if (equals_ci(code, "TH")) return 3;
    if (equals_ci(code, "FR")) return 4;
    if (equals_ci(code, "SA")) return 5;
    if (equals_ci(code, "SU")) return 6;
    return -1;
}

inline WeeklyRule parse_weekly_rrule(const std::string& rrule_val) {
    WeeklyRule rule;
    bool is_weekly = false;
    size_t i = 0;
    while (i < rrule_val.size()) {
        size_t semi = rrule_val.find(';', i);
        std::string part = (semi == std::string::npos)
                               ? rrule_val.substr(i)
                               : rrule_val.substr(i, semi - i);
        size_t eq = part.find('=');
        if (eq != std::string::npos) {
            std::string k = trim_ws(part.substr(0, eq));
            std::string v = trim_ws(part.substr(eq + 1));
            if (equals_ci(k, "FREQ")) {
                is_weekly = equals_ci(v, "WEEKLY");
            } else if (equals_ci(k, "INTERVAL")) {
                int iv = std::atoi(v.c_str());
                if (iv >= 1 && iv <= 52) rule.interval = iv;
            } else if (equals_ci(k, "BYDAY")) {
                size_t j = 0;
                while (j < v.size()) {
                    size_t c = v.find(',', j);
                    std::string day_tok = trim_ws(c == std::string::npos ? v.substr(j) : v.substr(j, c - j));
                    int wd = parse_byday_token(day_tok);
                    if (wd >= 0) rule.byday_mask |= static_cast<uint8_t>(1u << wd);
                    if (c == std::string::npos) break;
                    j = c + 1;
                }
            } else if (equals_ci(k, "UNTIL")) {
                uint32_t uk = parse_dtstart_day_key(v);
                if (uk > 0) {
                    rule.has_until = true;
                    rule.until_key = uk;
                }
            } else if (equals_ci(k, "COUNT")) {
                int cnt = std::atoi(v.c_str());
                if (cnt >= 1 && cnt <= 10000) {
                    rule.has_count = true;
                    rule.count = cnt;
                }
            }
        }
        if (semi == std::string::npos) break;
        i = semi + 1;
    }
    rule.valid = is_weekly;
    return rule;
}

inline void add_event_unique(std::vector<DeadlineItem>& events,
                             uint32_t& next_id,
                             const std::string& summary,
                             uint32_t day_key) {
    for (const auto& e : events) {
        if (e.target_day_key == day_key && e.title == summary) return;
    }
    DeadlineItem item;
    item.id = next_id++;
    item.title = summary;
    item.target_day_key = day_key;
    events.push_back(std::move(item));
}

inline void expand_weekly_event(std::vector<DeadlineItem>& events,
                                uint32_t& next_id,
                                const std::string& summary,
                                uint32_t dt_key,
                                const WeeklyRule& rule,
                                uint32_t today_day_key) {
    constexpr int64_t HORIZON_DAYS = 60;
    constexpr int MAX_OCC_PER_EVENT = 8;
    constexpr int MAX_WEEKS = 520; // Safety bound (~10 years at interval=1)

    const int64_t start_serial = day_key_to_serial(dt_key);
    const int64_t today_serial = day_key_to_serial(today_day_key);
    const int64_t limit_serial = today_serial + HORIZON_DAYS;
    const int64_t until_serial = rule.has_until ? day_key_to_serial(rule.until_key) : limit_serial;
    const int64_t end_serial = std::min(limit_serial, until_serial);

    if (start_serial > end_serial) return;

    uint8_t mask = rule.byday_mask;
    if (mask == 0) {
        mask = static_cast<uint8_t>(1u << serial_to_dow_mon0(start_serial));
    }

    const int64_t monday_serial = start_serial - serial_to_dow_mon0(start_serial);
    const int64_t step_days = static_cast<int64_t>(rule.interval) * 7;

    int total_emitted = 0;
    int future_added = 0;
    for (int w = 0; w < MAX_WEEKS; ++w) {
        int64_t week_base = monday_serial + static_cast<int64_t>(w) * step_days;
        if (week_base > end_serial) break;

        for (int wd = 0; wd < 7; ++wd) {
            if ((mask & (1u << wd)) == 0) continue;
            int64_t occ = week_base + wd;
            if (occ < start_serial) continue;
            if (occ > end_serial) return;

            ++total_emitted;
            if (rule.has_count && total_emitted > rule.count) return;

            if (occ >= today_serial) {
                add_event_unique(events, next_id, summary, serial_to_day_key(occ));
                ++future_added;
                if (future_added >= MAX_OCC_PER_EVENT) return;
            }
        }
    }
}

inline std::vector<DeadlineItem> parse_upcoming(const std::string& ics_raw,
                                                uint32_t today_day_key,
                                                size_t max_items = 16,
                                                const std::string& filter_keywords = "") {
    const std::vector<std::string> keywords = split_keywords(filter_keywords);

    std::vector<DeadlineItem> events;
    bool in_event = false;
    int valarm_depth = 0;
    bool cancelled = false;
    std::string summary;
    std::string rrule_val;
    uint32_t dt_key = 0;
    uint32_t next_id = 1;

    auto process_line = [&](const std::string& line) {
        if (line.empty()) return;

        if (equals_ci(line, "BEGIN:VEVENT")) {
            in_event = true;
            valarm_depth = 0;
            cancelled = false;
            summary.clear();
            rrule_val.clear();
            dt_key = 0;
            return;
        }
        if (equals_ci(line, "END:VEVENT")) {
            if (in_event && !cancelled && !summary.empty() && dt_key > 0 &&
                matches_keywords(summary, keywords)) {
                if (!rrule_val.empty()) {
                    WeeklyRule rule = parse_weekly_rrule(rrule_val);
                    if (rule.valid) {
                        expand_weekly_event(events, next_id, summary, dt_key, rule, today_day_key);
                    } else if (dt_key >= today_day_key) {
                        add_event_unique(events, next_id, summary, dt_key);
                    }
                } else if (dt_key >= today_day_key) {
                    add_event_unique(events, next_id, summary, dt_key);
                }
            }
            in_event = false;
            valarm_depth = 0;
            cancelled = false;
            summary.clear();
            rrule_val.clear();
            dt_key = 0;
            return;
        }
        if (!in_event) return;

        if (equals_ci(line, "BEGIN:VALARM")) {
            ++valarm_depth;
            return;
        }
        if (equals_ci(line, "END:VALARM")) {
            if (valarm_depth > 0) --valarm_depth;
            return;
        }
        if (valarm_depth > 0) return;

        size_t colon = find_prop_value_colon(line);
        if (colon == std::string::npos) return;
        std::string prop = line.substr(0, colon);
        std::string val  = line.substr(colon + 1);

        // Strip parameters (;VALUE=DATE, ;TZID=..., ;LANGUAGE=...) respecting quotes
        bool in_quotes = false;
        size_t semi = std::string::npos;
        for (size_t i = 0; i < prop.size(); ++i) {
            if (prop[i] == '"') in_quotes = !in_quotes;
            else if (prop[i] == ';' && !in_quotes) { semi = i; break; }
        }
        if (semi != std::string::npos) prop.resize(semi);

        if (equals_ci(prop, "SUMMARY")) {
            summary = unescape_ics_text(val);
            utf8_safe_cap(summary, 160);
        } else if (equals_ci(prop, "DTSTART")) {
            dt_key = parse_dtstart_day_key(trim_ws(val));
        } else if (equals_ci(prop, "RRULE")) {
            rrule_val = trim_ws(val);
        } else if (equals_ci(prop, "STATUS")) {
            if (equals_ci(trim_ws(val), "CANCELLED")) {
                cancelled = true;
            }
        }
    };

    // Streaming RFC 5545 line unfold: keep only a single pending logical line in RAM.
    std::string pending;
    bool has_pending = false;
    bool last_line_blank = true;
    size_t i = 0;
    const size_t n = ics_raw.size();

    while (i <= n) {
        size_t line_start = i;
        while (i < n && ics_raw[i] != '\n' && ics_raw[i] != '\r') ++i;
        size_t line_len = i - line_start;

        // Advance past \r\n, \r, or \n
        if (i < n) {
            if (ics_raw[i] == '\r' && i + 1 < n && ics_raw[i + 1] == '\n') i += 2;
            else ++i;
        } else {
            ++i; // Exit after processing final line
        }

        if (line_len == 0) {
            if (has_pending) {
                process_line(pending);
                pending.clear();
                has_pending = false;
            }
            last_line_blank = true;
            continue;
        }

        char first = ics_raw[line_start];
        if (first == ' ' || first == '\t') {
            // Only unfold when immediately following a non-empty logical line
            if (has_pending && !last_line_blank) {
                if (pending.size() < 2048) {
                    size_t avail = 2048 - pending.size();
                    size_t append_len = std::min(line_len - 1, avail);
                    pending.append(ics_raw, line_start + 1, append_len);
                }
            }
            last_line_blank = false;
        } else {
            if (has_pending) {
                process_line(pending);
            }
            size_t copy_len = std::min(line_len, static_cast<size_t>(2048));
            pending.assign(ics_raw, line_start, copy_len);
            has_pending = true;
            last_line_blank = false;
        }
    }
    if (has_pending) {
        process_line(pending);
    }

    // Sort chronologically (nearest deadline first) and cap count
    std::sort(events.begin(), events.end(), [](const DeadlineItem& a, const DeadlineItem& b) {
        if (a.target_day_key != b.target_day_key) return a.target_day_key < b.target_day_key;
        return a.title < b.title;
    });
    if (events.size() > max_items) events.resize(max_items);
    return events;
}

inline std::vector<DeadlineItem> parse(const std::string& raw,
                                       uint32_t today_day_key,
                                       const std::string& filter_keywords = "") {
    return parse_upcoming(raw, today_day_key, 16, filter_keywords);
}

} // namespace IcsParser
