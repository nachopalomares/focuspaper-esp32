#pragma once

#include "core/data_model.h"
#include "core/json_tiny.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

// Zero-dependency JSON task parser for Google Tasks (via Apps Script web app)
// or compatible endpoints. Supports both {"results":[...]} and flat [...] arrays.
namespace TaskSyncParser {

inline std::string utf8_truncate_chars(const std::string& s, size_t max_chars) {
    size_t i = 0;
    size_t chars = 0;
    while (i < s.size() && chars < max_chars) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t len = 1;
        if ((c & 0xE0u) == 0xC0u)      len = 2;
        else if ((c & 0xF0u) == 0xE0u) len = 3;
        else if ((c & 0xF8u) == 0xF0u) len = 4;
        if (i + len > s.size()) break;
        i += len;
        chars++;
    }
    return s.substr(0, i);
}

inline std::string utf8_truncate_bytes(const std::string& s, size_t max_bytes) {
    if (s.size() <= max_bytes) return s;
    size_t end = max_bytes;
    while (end > 0 && (static_cast<unsigned char>(s[end]) & 0xC0u) == 0x80u) {
        --end;
    }
    return s.substr(0, end);
}

inline std::string trim_ws(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

inline std::string strip_ctrl(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c >= 0x20u && c != 0x7Fu) out.push_back(static_cast<char>(c));
        else if (c == '\n' || c == '\r' || c == '\t') out.push_back(' ');
    }
    return trim_ws(out);
}

inline std::string url_encode(const std::string& s) {
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') ||
            (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            char hex[4];
            std::snprintf(hex, sizeof(hex), "%%%02X", static_cast<unsigned>(c));
            out += hex;
        }
    }
    return out;
}

inline bool parse_task_array(TinyJson::Reader& r, std::vector<TaskItem>& out_tasks) {
    struct RankedTask {
        TaskItem item;
        int priority = 1;
        size_t order = 0;
    };
    std::vector<RankedTask> ranked;

    if (!r.consume('[')) return false;
    size_t idx = 0;
    while (!r.eof() && r.peek() != ']') {
        if (!r.consume('{')) return false;
        std::string id;
        std::string content;
        std::string first_label;
        bool completed = false;
        int priority = 1;

        while (!r.eof() && r.peek() != '}') {
            std::string k;
            if (!r.read_string(k)) return false;
            if (!r.consume(':')) return false;
            if (k == "id") {
                if (!r.read_string(id)) return false;
            } else if (k == "content") {
                if (!r.read_string(content)) return false;
            } else if (k == "checked" || k == "is_completed") {
                if (!r.read_bool(completed)) return false;
            } else if (k == "priority") {
                if (!r.read_int(priority)) return false;
            } else if (k == "labels") {
                if (!r.consume('[')) return false;
                while (!r.eof() && r.peek() != ']') {
                    std::string lbl;
                    if (!r.read_string(lbl)) return false;
                    lbl = strip_ctrl(lbl);
                    if (first_label.empty() && !lbl.empty()) {
                        first_label = utf8_truncate_chars(lbl, 8);
                    }
                    char next = r.peek();
                    if (next == ',') r.consume(',');
                    else if (next != ']') return false;
                }
                if (!r.consume(']')) return false;
            } else {
                if (!r.skip_value()) return false;
            }
            char next = r.peek();
            if (next == ',') r.consume(',');
            else if (next != '}') return false;
        }
        if (!r.consume('}')) return false;

        content = utf8_truncate_bytes(strip_ctrl(content), 120);
        if (!completed && !content.empty()) {
            RankedTask rt;
            rt.item.sync_id = utf8_truncate_bytes(strip_ctrl(id), 128);
            rt.item.title = std::move(content);
            rt.item.subject = std::move(first_label);
            rt.item.done = false;
            rt.priority = std::clamp(priority, 1, 4);
            rt.order = idx++;
            ranked.push_back(std::move(rt));
        }

        char next = r.peek();
        if (next == ',') r.consume(',');
        else if (next != ']') return false;
    }
    if (!r.consume(']')) return false;

    std::sort(ranked.begin(), ranked.end(), [](const RankedTask& a, const RankedTask& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        return a.order < b.order;
    });

    out_tasks.clear();
    const size_t limit = std::min<size_t>(ranked.size(), 20);
    out_tasks.reserve(limit);
    for (size_t i = 0; i < limit; ++i) {
        out_tasks.push_back(std::move(ranked[i].item));
    }
    return true;
}

inline bool parse(const std::string& json, std::vector<TaskItem>& out_tasks) {
    out_tasks.clear();
    TinyJson::Reader r(json);
    r.skip_ws();
    char first = r.peek();
    if (first == '[') {
        if (!parse_task_array(r, out_tasks)) return false;
        r.skip_ws();
        return r.eof();
    }
    if (first != '{') return false;
    if (!r.consume('{')) return false;
    bool saw_results = false;
    while (!r.eof() && r.peek() != '}') {
        std::string k;
        if (!r.read_string(k)) return false;
        if (!r.consume(':')) return false;
        if (k == "error") {
            return false;
        } else if (k == "results") {
            if (!parse_task_array(r, out_tasks)) return false;
            saw_results = true;
        } else {
            if (!r.skip_value()) return false;
        }
        char next = r.peek();
        if (next == ',') r.consume(',');
        else if (next != '}') return false;
    }
    if (!r.consume('}')) return false;
    r.skip_ws();
    return r.eof() && saw_results;
}

} // namespace TaskSyncParser
