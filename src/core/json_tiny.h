#pragma once

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <string>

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
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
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

inline void append_utf8(std::string& out, uint32_t cp) {
    if (cp <= 0x7Fu) {
        out += static_cast<char>(cp);
    } else if (cp <= 0x7FFu) {
        out += static_cast<char>(0xC0u | (cp >> 6));
        out += static_cast<char>(0x80u | (cp & 0x3Fu));
    } else if (cp <= 0xFFFFu) {
        out += static_cast<char>(0xE0u | (cp >> 12));
        out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
        out += static_cast<char>(0x80u | (cp & 0x3Fu));
    } else if (cp <= 0x10FFFFu) {
        out += static_cast<char>(0xF0u | (cp >> 18));
        out += static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
        out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
        out += static_cast<char>(0x80u | (cp & 0x3Fu));
    }
}

inline int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

class Reader {
public:
    static constexpr int MAX_SKIP_DEPTH = 16;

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
            if (c == '\\') {
                if (pos_ >= s_.size()) return false;
                char e = s_[pos_++];
                switch (e) {
                    case '"':  out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/':  out += '/'; break;
                    case 'b':  out += '\b'; break;
                    case 'f':  out += '\f'; break;
                    case 'n':  out += '\n'; break;
                    case 'r':  out += '\r'; break;
                    case 't':  out += '\t'; break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!read_hex4(cp)) return false;
                        if (cp >= 0xD800u && cp <= 0xDBFFu) {
                            // Surrogate pair
                            if (pos_ + 6 <= s_.size() && s_[pos_] == '\\' && s_[pos_ + 1] == 'u') {
                                pos_ += 2;
                                uint32_t low = 0;
                                if (!read_hex4(low) || low < 0xDC00u || low > 0xDFFFu) return false;
                                cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
                            } else {
                                return false;
                            }
                        } else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
                            return false;
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        out += e;
                        break;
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
        size_t digits_start = pos_;
        while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        if (pos_ == digits_start) {
            pos_ = start;
            return false;
        }

        const char* begin_ptr = s_.c_str() + start;
        char* end_ptr = nullptr;
        errno = 0;
        long long val = std::strtoll(begin_ptr, &end_ptr, 10);
        if (errno == ERANGE || val < INT_MIN || val > INT_MAX || end_ptr != s_.c_str() + pos_) {
            pos_ = start;
            return false;
        }

        // Skip optional fractional part if a float was passed
        if (pos_ < s_.size() && s_[pos_] == '.') {
            ++pos_;
            size_t frac_start = pos_;
            while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
            if (pos_ == frac_start) {
                pos_ = start;
                return false;
            }
        }
        // Reject scientific notation exponent leftovers by validating token end
        if (!at_token_end()) {
            pos_ = start;
            return false;
        }

        out = static_cast<int>(val);
        return true;
    }

    bool read_uint32(uint32_t& out) {
        skip_ws();
        size_t start = pos_;
        while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        if (pos_ == start) return false;

        const char* begin_ptr = s_.c_str() + start;
        char* end_ptr = nullptr;
        errno = 0;
        unsigned long long val = std::strtoull(begin_ptr, &end_ptr, 10);
        if (errno == ERANGE || val > UINT32_MAX || end_ptr != s_.c_str() + pos_) {
            pos_ = start;
            return false;
        }
        if (!at_token_end()) {
            pos_ = start;
            return false;
        }

        out = static_cast<uint32_t>(val);
        return true;
    }

    bool read_bool(bool& out) {
        skip_ws();
        if (s_.compare(pos_, 4, "true") == 0) {
            size_t next = pos_ + 4;
            if (is_token_end_at(next)) {
                pos_ = next;
                out = true;
                return true;
            }
            return false;
        }
        if (s_.compare(pos_, 5, "false") == 0) {
            size_t next = pos_ + 5;
            if (is_token_end_at(next)) {
                pos_ = next;
                out = false;
                return true;
            }
            return false;
        }
        return false;
    }

    bool skip_value(int depth = 0) {
        if (depth > MAX_SKIP_DEPTH) return false;
        char c = peek();
        if (c == '\0') return false;
        if (c == '"') {
            std::string tmp;
            return read_string(tmp);
        }
        if (c == '{') {
            consume('{');
            while (!eof() && peek() != '}') {
                std::string k;
                if (!read_string(k)) return false;
                if (!consume(':')) return false;
                if (!skip_value(depth + 1)) return false;
                if (peek() == ',') {
                    consume(',');
                } else if (peek() != '}') {
                    return false;
                }
            }
            return consume('}');
        }
        if (c == '[') {
            consume('[');
            while (!eof() && peek() != ']') {
                if (!skip_value(depth + 1)) return false;
                if (peek() == ',') {
                    consume(',');
                } else if (peek() != ']') {
                    return false;
                }
            }
            return consume(']');
        }
        size_t start = pos_;
        while (!eof()) {
            char ch = s_[pos_];
            if (ch == ',' || ch == '}' || ch == ']' || std::isspace(static_cast<unsigned char>(ch))) break;
            ++pos_;
        }
        return pos_ > start;
    }

private:
    bool read_hex4(uint32_t& out) {
        if (pos_ + 4 > s_.size()) return false;
        uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            int h = hex_val(s_[pos_ + i]);
            if (h < 0) return false;
            val = (val << 4) | static_cast<uint32_t>(h);
        }
        pos_ += 4;
        out = val;
        return true;
    }

    bool is_token_end_at(size_t idx) const {
        if (idx >= s_.size()) return true;
        char ch = s_[idx];
        return ch == ',' || ch == '}' || ch == ']' ||
               std::isspace(static_cast<unsigned char>(ch));
    }

    bool at_token_end() const {
        return is_token_end_at(pos_);
    }

    const std::string& s_;
    size_t pos_;
};

} // namespace TinyJson
