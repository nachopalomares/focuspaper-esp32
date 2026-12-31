#include "ui/canvas_1bit.h"
#include "ui/font_eink.h"
#include <algorithm>
#include <cstring>

namespace {
const EinkFonts::Font& font_for(FontStyle style) {
    switch (style) {
        case FontStyle::UI_LG:   return EinkFonts::UI_LG;
        case FontStyle::QUOTE:   return EinkFonts::QUOTE_MD;
        case FontStyle::UI_BOLD:
        case FontStyle::UI:
        default:                 return EinkFonts::UI_SM;
    }
}

void pop_utf8_char(std::string& s) {
    if (s.empty()) return;
    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) {
        s.pop_back();
    }
    if (!s.empty()) s.pop_back();
}

size_t utf8_char_count(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++n;
    }
    return n;
}
} // namespace

Canvas1Bit::Canvas1Bit() {
    clear(WHITE);
}

void Canvas1Bit::clear(bool white) {
    std::memset(buf_, white ? 0xFF : 0x00, sizeof(buf_));
}

void Canvas1Bit::set_pixel(int x, int y, bool white) {
    if (x < 0 || x >= DisplaySpec::WIDTH || y < 0 || y >= DisplaySpec::HEIGHT) return;
    int idx = y * DisplaySpec::ROW_BYTES + (x >> 3);
    uint8_t mask = static_cast<uint8_t>(0x80 >> (x & 7));
    if (white) buf_[idx] |= mask;
    else       buf_[idx] &= static_cast<uint8_t>(~mask);
}

bool Canvas1Bit::get_pixel(int x, int y) const {
    if (x < 0 || x >= DisplaySpec::WIDTH || y < 0 || y >= DisplaySpec::HEIGHT) return true;
    int idx = y * DisplaySpec::ROW_BYTES + (x >> 3);
    uint8_t mask = static_cast<uint8_t>(0x80 >> (x & 7));
    return (buf_[idx] & mask) != 0;
}

void Canvas1Bit::draw_hline(int x, int y, int w, bool white) {
    for (int i = 0; i < w; ++i) set_pixel(x + i, y, white);
}

void Canvas1Bit::draw_vline(int x, int y, int h, bool white) {
    for (int i = 0; i < h; ++i) set_pixel(x, y + i, white);
}

void Canvas1Bit::draw_dotted_hline(int x, int y, int w, int step, bool white) {
    if (step < 2) step = 2;
    for (int i = 0; i < w; i += step) set_pixel(x + i, y, white);
}

void Canvas1Bit::draw_dashed_hline(int x, int y, int w, int dash, int step, bool white) {
    if (dash < 1) dash = 1;
    if (step <= dash) step = dash + 1;
    for (int i = 0; i < w; i += step) {
        int seg = std::min(dash, w - i);
        draw_hline(x + i, y, seg, white);
    }
}

void Canvas1Bit::draw_rect(int x, int y, int w, int h, bool white) {
    if (w <= 0 || h <= 0) return;
    draw_hline(x, y, w, white);
    draw_hline(x, y + h - 1, w, white);
    draw_vline(x, y, h, white);
    draw_vline(x + w - 1, y, h, white);
}

void Canvas1Bit::fill_rect(int x, int y, int w, int h, bool white) {
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; ++j) {
        draw_hline(x, y + j, w, white);
    }
}

void Canvas1Bit::draw_round_rect(int x, int y, int w, int h, int r, bool white) {
    if (w <= 2 || h <= 2 || r <= 0) { draw_rect(x, y, w, h, white); return; }
    if (r > 2) r = 2;
    draw_hline(x + r, y, w - 2 * r, white);
    draw_hline(x + r, y + h - 1, w - 2 * r, white);
    draw_vline(x, y + r, h - 2 * r, white);
    draw_vline(x + w - 1, y + r, h - 2 * r, white);
    set_pixel(x + 1, y + 1, white);
    set_pixel(x + w - 2, y + 1, white);
    set_pixel(x + 1, y + h - 2, white);
    set_pixel(x + w - 2, y + h - 2, white);
}

void Canvas1Bit::fill_round_rect(int x, int y, int w, int h, int r, bool white) {
    if (w <= 2 || h <= 2 || r <= 0) { fill_rect(x, y, w, h, white); return; }
    if (r > 2) r = 2;
    draw_hline(x + r, y, w - 2 * r, white);
    if (r >= 2 && h >= 4) {
        draw_hline(x + 1, y + 1, w - 2, white);
        draw_hline(x + 1, y + h - 2, w - 2, white);
    }
    draw_hline(x + r, y + h - 1, w - 2 * r, white);
    for (int j = r; j < h - r; ++j) {
        draw_hline(x, y + j, w, white);
    }
}

std::string Canvas1Bit::utf8_truncate_chars(const std::string& s, size_t max_chars) {
    if (max_chars == 0 || s.empty()) return "";
    size_t i = 0;
    size_t count = 0;
    while (i < s.size() && count < max_chars) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            i += 1;
            count += 1;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80) {
                i += 2;
                count += 1;
            } else {
                i += 1;
            }
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 < s.size() &&
                (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80 &&
                (static_cast<unsigned char>(s[i + 2]) & 0xC0) == 0x80) {
                i += 3;
                count += 1;
            } else {
                i += 1;
            }
        } else if ((c & 0xF8) == 0xF0) {
            if (i + 3 < s.size() &&
                (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80 &&
                (static_cast<unsigned char>(s[i + 2]) & 0xC0) == 0x80 &&
                (static_cast<unsigned char>(s[i + 3]) & 0xC0) == 0x80) {
                i += 4;
                count += 1;
            } else {
                i += 1;
            }
        } else {
            i += 1;
        }
    }
    return s.substr(0, i);
}

std::vector<uint32_t> Canvas1Bit::decode_utf8(const std::string& s) {
    std::vector<uint32_t> out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(c);
            i += 1;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80) {
                uint32_t cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3F);
                if (cp >= 0x80) out.push_back(cp);
                i += 2;
            } else {
                i += 1;
            }
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 < s.size() &&
                (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80 &&
                (static_cast<unsigned char>(s[i + 2]) & 0xC0) == 0x80) {
                uint32_t cp = ((c & 0x0F) << 12) |
                              ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6) |
                              (static_cast<unsigned char>(s[i + 2]) & 0x3F);
                if (cp >= 0x800) out.push_back(cp);
                i += 3;
            } else {
                i += 1;
            }
        } else if ((c & 0xF8) == 0xF0) {
            // Skip valid 4-byte sequences (e.g., emojis) without corrupting neighboring ASCII
            if (i + 3 < s.size() &&
                (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80 &&
                (static_cast<unsigned char>(s[i + 2]) & 0xC0) == 0x80 &&
                (static_cast<unsigned char>(s[i + 3]) & 0xC0) == 0x80) {
                i += 4;
            } else {
                i += 1;
            }
        } else {
            i += 1;
        }
    }
    return out;
}

void Canvas1Bit::draw_prop_glyph(int x, int y, uint32_t cp, FontStyle style, int scale, bool white) {
    const auto& f = font_for(style);
    const auto* g = EinkFonts::find_glyph(f, cp);
    if (!g || g->w == 0 || g->h == 0) return;

    const bool bold = (style == FontStyle::UI_BOLD);
    int row_bytes = (g->w + 7) >> 3;
    const uint8_t* data = f.bitmap + g->data_off;
    int base_x = x + g->x_off * scale;
    int base_y = y + g->y_off * scale;

    for (int gy = 0; gy < g->h; ++gy) {
        for (int gx = 0; gx < g->w; ++gx) {
            if (data[gy * row_bytes + (gx >> 3)] & (0x80 >> (gx & 7))) {
                if (scale == 1) {
                    set_pixel(base_x + gx, base_y + gy, white);
                    if (bold) set_pixel(base_x + gx + 1, base_y + gy, white);
                } else {
                    fill_rect(base_x + gx * scale, base_y + gy * scale,
                              bold ? (scale + 1) : scale, scale, white);
                }
            }
        }
    }
}

int Canvas1Bit::measure_text_width(const std::string& text, FontStyle style, int scale) const {
    const auto& f = font_for(style);
    const bool bold = (style == FontStyle::UI_BOLD);
    auto cps = decode_utf8(text);
    int w = 0;
    for (uint32_t cp : cps) {
        const auto* g = EinkFonts::find_glyph(f, cp);
        if (g) {
            w += g->x_adv * scale;
            if (bold && g->w > 0) w += scale;
        }
    }
    return w;
}

void Canvas1Bit::draw_text(int x, int y, const std::string& text, FontStyle style, bool white, int scale) {
    const auto& f = font_for(style);
    const bool bold = (style == FontStyle::UI_BOLD);
    auto cps = decode_utf8(text);
    int cx = x;
    for (uint32_t cp : cps) {
        draw_prop_glyph(cx, y, cp, style, scale, white);
        const auto* g = EinkFonts::find_glyph(f, cp);
        if (g) {
            cx += g->x_adv * scale;
            if (bold && g->w > 0) cx += scale;
        }
    }
}

void Canvas1Bit::draw_text_centered(int center_x, int y, const std::string& text, FontStyle style, bool white, int scale) {
    int w = measure_text_width(text, style, scale);
    draw_text(center_x - w / 2, y, text, style, white, scale);
}

void Canvas1Bit::draw_text_right(int right_x, int y, const std::string& text, FontStyle style, bool white, int scale) {
    int w = measure_text_width(text, style, scale);
    draw_text(right_x - w, y, text, style, white, scale);
}

int Canvas1Bit::draw_text_wrapped(int x, int y, int max_w, int max_lines, int line_height,
                                  const std::string& text, FontStyle style, bool centered, bool white) {
    if (max_lines <= 0 || max_w <= 0) return 0;
    std::vector<std::string> words;
    std::string cur;
    for (char c : text) {
        if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
            if (!cur.empty()) { words.push_back(cur); cur.clear(); }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) words.push_back(cur);

    std::vector<std::string> lines;
    std::string line;
    bool truncated = false;
    bool last_already_ellipsized = false;
    for (size_t i = 0; i < words.size(); ++i) {
        std::string candidate = line.empty() ? words[i] : (line + " " + words[i]);
        if (measure_text_width(candidate, style) <= max_w) {
            line = candidate;
        } else {
            if (!line.empty()) {
                lines.push_back(line);
                line = words[i];
                last_already_ellipsized = false;
            } else {
                const bool is_last_line = (static_cast<int>(lines.size()) + 1 == max_lines);
                const char* dots = (is_last_line && i + 1 < words.size()) ? "..." : "..";
                std::string trunc = words[i];
                while (utf8_char_count(trunc) > 1 && measure_text_width(trunc + dots, style) > max_w) {
                    pop_utf8_char(trunc);
                }
                lines.push_back(trunc + dots);
                line.clear();
                last_already_ellipsized = true;
            }
            if (static_cast<int>(lines.size()) == max_lines) {
                truncated = !line.empty() || (i + 1 < words.size());
                line.clear();
                break;
            }
        }
    }
    if (!line.empty() && static_cast<int>(lines.size()) < max_lines) {
        lines.push_back(line);
    } else if (truncated && !lines.empty() && !last_already_ellipsized) {
        std::string& last = lines.back();
        while (utf8_char_count(last) > 1 && measure_text_width(last + "...", style) > max_w) {
            pop_utf8_char(last);
        }
        last += "...";
    }

    int cy = y;
    for (const auto& l : lines) {
        if (centered) draw_text_centered(x + max_w / 2, cy, l, style, white);
        else          draw_text(x, cy, l, style, white);
        cy += line_height;
    }
    return static_cast<int>(lines.size());
}

void Canvas1Bit::draw_big_digit(int x, int y, char ch, int w, int h, int t, bool white) {
    if (ch == ':') {
        int dot = std::max(3, t);
        int cx = x + (w - dot) / 2;
        fill_round_rect(cx, y + h / 3 - dot / 2, dot, dot, 1, white);
        fill_round_rect(cx, y + (2 * h) / 3 - dot / 2, dot, dot, 1, white);
        return;
    }
    if (ch < '0' || ch > '9') return;

    if (ch == '1') {
        int cx = x + (w - t) / 2;
        fill_round_rect(cx, y + 1, t, h - 2, 1, white);
        fill_rect(cx - t / 2, y + 2, t / 2, t - 1, white);
        return;
    }

    static const uint8_t SEG[10] = {
        0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
    };
    uint8_t m = SEG[ch - '0'];
    int mid_y = y + (h - t) / 2;
    int half_h = (h - t) / 2;

    if (m & 0x01) fill_round_rect(x + 1, y, w - 2, t, 1, white);
    if (m & 0x02) fill_round_rect(x + w - t, y + 1, t, half_h + t / 2, 1, white);
    if (m & 0x04) fill_round_rect(x + w - t, mid_y, t, h - (mid_y - y) - 1, 1, white);
    if (m & 0x08) fill_round_rect(x + 1, y + h - t, w - 2, t, 1, white);
    if (m & 0x10) fill_round_rect(x, mid_y, t, h - (mid_y - y) - 1, 1, white);
    if (m & 0x20) fill_round_rect(x, y + 1, t, half_h + t / 2, 1, white);
    if (m & 0x40) fill_round_rect(x + 1, mid_y, w - 2, t, 1, white);
}

void Canvas1Bit::draw_big_string_centered(int center_x, int y, const std::string& str,
                                          int digit_w, int digit_h, int thick, int gap, bool white) {
    auto char_w = [&](char ch) {
        if (ch == ':') return digit_w / 2;
        if (ch == '1') return std::max(thick + 4, (digit_w * 2) / 3);
        return digit_w;
    };
    int total_w = 0;
    for (size_t i = 0; i < str.size(); ++i) {
        total_w += char_w(str[i]);
        if (i + 1 < str.size()) total_w += gap;
    }
    int cx = center_x - total_w / 2;
    for (size_t i = 0; i < str.size(); ++i) {
        int cw = char_w(str[i]);
        draw_big_digit(cx, y, str[i], cw, digit_h, thick, white);
        cx += cw + gap;
    }
}

void Canvas1Bit::draw_battery_icon(int x, int y, int pct, bool charging, bool white) {
    // 19x9 body + 2x5 terminal = 21px wide, containing 4 crisp 3x5 segmented bars ("rayitas")
    draw_rect(x, y, 19, 9, white);
    fill_rect(x + 19, y + 2, 2, 5, white);
    int clamped = std::max(0, std::min(100, pct));
    int bars = 0;
    if (clamped >= 76)      bars = 4;
    else if (clamped >= 51) bars = 3;
    else if (clamped >= 26) bars = 2;
    else if (clamped >= 10) bars = 1;
    for (int i = 0; i < bars; ++i) {
        fill_rect(x + 2 + i * 4, y + 2, 3, 5, white);
    }
    if (charging && bars == 0) {
        fill_rect(x + 8, y + 3, 3, 3, white);
    }
}

void Canvas1Bit::draw_wifi_icon(int x, int y, bool white) {
    draw_hline(x + 2, y, 7, white);
    set_pixel(x + 1, y + 1, white); set_pixel(x + 9, y + 1, white);
    draw_hline(x + 3, y + 3, 5, white);
    set_pixel(x + 2, y + 4, white); set_pixel(x + 8, y + 4, white);
    fill_rect(x + 5, y + 6, 2, 2, white);
}

void Canvas1Bit::draw_checkbox(int x, int y, bool checked, bool white) {
    draw_rect(x, y, 10, 10, white);
    if (checked) {
        set_pixel(x + 2, y + 5, white);
        set_pixel(x + 3, y + 6, white);
        set_pixel(x + 4, y + 7, white);
        set_pixel(x + 5, y + 6, white);
        set_pixel(x + 6, y + 5, white);
        set_pixel(x + 7, y + 4, white);
        set_pixel(x + 8, y + 3, white);
        set_pixel(x + 3, y + 5, white);
        set_pixel(x + 4, y + 6, white);
        set_pixel(x + 5, y + 5, white);
        set_pixel(x + 6, y + 4, white);
        set_pixel(x + 7, y + 3, white);
    }
}

void Canvas1Bit::draw_progress_bar(int x, int y, int w, int h, float ratio, bool white) {
    draw_round_rect(x, y, w, h, 2, white);
    float r = std::max(0.0f, std::min(1.0f, ratio));
    int inner_w = static_cast<int>((w - 4) * r);
    if (inner_w > 0) {
        fill_rect(x + 2, y + 2, inner_w, h - 4, white);
    }
}
