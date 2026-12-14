#pragma once

#include "core/data_model.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

// Zero-dependency RFC 5545 iCalendar (.ics) parser tailored for Apple iCloud webcal:// feeds.
// Extracts upcoming VEVENT items (SUMMARY + DTSTART) sorted chronologically.
namespace IcsParser {

inline std::string normalize_url(const std::string& url) {
    if (url.compare(0, 9, "webcal://") == 0) {
        return "https://" + url.substr(9);
    }
    return url;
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
    // Trim leading/trailing whitespace
    size_t a = 0;
    while (a < out.size() && std::isspace(static_cast<unsigned char>(out[a]))) ++a;
    size_t b = out.size();
    while (b > a && std::isspace(static_cast<unsigned char>(out[b - 1]))) --b;
    return out.substr(a, b - a);
}

inline uint32_t parse_dtstart_day_key(const std::string& val) {
    // Matches YYYYMMDD at start of value (handles 20261223, 20261223T090000, 20261223T080000Z)
    if (val.size() < 8) return 0;
    for (int i = 0; i < 8; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(val[i]))) return 0;
    }
    uint32_t key = static_cast<uint32_t>(std::strtoul(val.substr(0, 8).c_str(), nullptr, 10));
    uint32_t m = (key / 100) % 100;
    uint32_t d = key % 100;
    if (key < 20200101 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
    return key;
}

inline std::vector<DeadlineItem> parse_upcoming(const std::string& ics_raw,
                                                uint32_t today_day_key,
                                                size_t max_items = 16) {
    // 1. Unfold RFC 5545 continuation lines (\r\n + space/tab or \n + space/tab)
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 0; i < ics_raw.size(); ++i) {
        char c = ics_raw[i];
        if (c == '\r') continue;
        if (c == '\n') {
            if (!cur.empty() && (cur[0] == ' ' || cur[0] == '\t') && !lines.empty()) {
                lines.back() += cur.substr(1);
            } else if (!cur.empty()) {
                lines.push_back(cur);
            }
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) {
        if ((cur[0] == ' ' || cur[0] == '\t') && !lines.empty()) lines.back() += cur.substr(1);
        else lines.push_back(cur);
    }

    // 2. Extract VEVENT blocks
    std::vector<DeadlineItem> events;
    bool in_event = false;
    std::string summary;
    uint32_t dt_key = 0;
    uint32_t next_id = 1;

    for (const auto& line : lines) {
        if (line == "BEGIN:VEVENT") {
            in_event = true;
            summary.clear();
            dt_key = 0;
            continue;
        }
        if (line == "END:VEVENT") {
            if (in_event && !summary.empty() && dt_key >= today_day_key) {
                bool dup = false;
                for (const auto& e : events) {
                    if (e.target_day_key == dt_key && e.title == summary) { dup = true; break; }
                }
                if (!dup) {
                    events.push_back({next_id++, summary, dt_key});
                }
            }
            in_event = false;
            continue;
        }
        if (!in_event) continue;

        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string prop = line.substr(0, colon);
        std::string val  = line.substr(colon + 1);

        // Strip parameters (;VALUE=DATE, ;TZID=..., ;LANGUAGE=...)
        size_t semi = prop.find(';');
        if (semi != std::string::npos) prop = prop.substr(0, semi);

        if (prop == "SUMMARY") {
            summary = unescape_ics_text(val);
        } else if (prop == "DTSTART") {
            dt_key = parse_dtstart_day_key(val);
        }
    }

    // 3. Sort chronologically (nearest deadline first) and cap count
    std::sort(events.begin(), events.end(), [](const DeadlineItem& a, const DeadlineItem& b) {
        if (a.target_day_key != b.target_day_key) return a.target_day_key < b.target_day_key;
        return a.title < b.title;
    });
    if (events.size() > max_items) events.resize(max_items);
    return events;
}

} // namespace IcsParser
