#pragma once

#include <cctype>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

// Ultra-lightweight, zero-dependency JSON parser/serializer tailored for our small config/task/quote/stats files.
// Works identically on ESP32-S3 and native Mac without pulling megabytes of template headers.
namespace TinyJson {

inline std::string escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c >= 0x20) out += static_cast<char>(c);
                break;
        }
    }
    return out;
}

class Reader {
public:
    explicit Reader(const std::string& src) : s_(src), pos_(0) {}

    void skip_ws() {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) {
            ++pos_;
        }
    }

    bool eof() const { return pos_ >= s_.size(); }
    char peek() { skip_ws(); return eof() ? '\0' : s_[pos_]; }

    bool consume(char expected) {
        skip_ws();
        if (pos_ < s_.size() && s_[pos_] == expected) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool read_string(std::string& out) {
        skip_ws();
        if (pos_ >= s_.size() || s_[pos_] != '"') return false;
        ++pos_;
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\' && pos_ < s_.size()) {
                char e = s_[pos_++];
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    default: out += e; break;
                }
            } else {
                out += c;
            }
        }
        return false;
    }

    bool read_int(int& out) {
        skip_ws();
        size_t start = pos_;
        if (pos_ < s_.size() && (s_[pos_] == '-' || s_[pos_] == '+')) ++pos_;
        while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        if (pos_ == start) return false;
        out = std::atoi(s_.substr(start, pos_ - start).c_str());
        // Skip optional fractional part if float was passed
        if (pos_ < s_.size() && s_[pos_] == '.') {
            ++pos_;
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        }
        return true;
    }

    bool read_uint32(uint32_t& out) {
        skip_ws();
        size_t start = pos_;
        while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        if (pos_ == start) return false;
        out = static_cast<uint32_t>(std::strtoul(s_.substr(start, pos_ - start).c_str(), nullptr, 10));
        return true;
    }

    bool read_bool(bool& out) {
        skip_ws();
        if (s_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out = true;
            return true;
        }
        if (s_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out = false;
            return true;
        }
        return false;
    }

    void skip_value() {
        char c = peek();
        if (c == '"') {
            std::string tmp;
            read_string(tmp);
        } else if (c == '{') {
            consume('{');
            while (!eof() && peek() != '}') {
                std::string k;
                if (!read_string(k)) break;
                consume(':');
                skip_value();
                consume(',');
            }
            consume('}');
        } else if (c == '[') {
            consume('[');
            while (!eof() && peek() != ']') {
                skip_value();
                consume(',');
            }
            consume(']');
        } else {
            while (!eof()) {
                char ch = s_[pos_];
                if (ch == ',' || ch == '}' || ch == ']' || std::isspace(static_cast<unsigned char>(ch))) break;
                ++pos_;
            }
        }
    }

private:
    const std::string& s_;
    size_t pos_;
};

} // namespace TinyJson
