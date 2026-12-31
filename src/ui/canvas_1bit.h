#pragma once

#include "config_pins.h"
#include <cstdint>
#include <string>
#include <vector>

enum class FontStyle : uint8_t {
    UI = 0,       // Proportional Verdana 9.5pt (secondary metadata, counters, footers)
    UI_BOLD = 1,  // Proportional Verdana Bold 9.5pt (compact badges, key-caps, top-bar headers)
    QUOTE = 2,    // Proportional Verdana Bold 12px (9px cap, 2px stems: quotes, rows, tips)
    UI_LG = 3     // Proportional Verdana Bold 15px (11px cap / 2.13mm, 2px stems: tasks, headlines)
};

// Ultra-lightweight 1-bit monochrome canvas (250x122 -> 3,904 bytes RAM)
// Row-major, byte-aligned MSB-first, 1 = white (paper), 0 = black (ink).
class Canvas1Bit {
public:
    static constexpr bool WHITE = true;
    static constexpr bool BLACK = false;

    Canvas1Bit();

    void clear(bool white = WHITE);
    void set_pixel(int x, int y, bool white);
    bool get_pixel(int x, int y) const;

    void draw_hline(int x, int y, int w, bool white = BLACK);
    void draw_vline(int x, int y, int h, bool white = BLACK);
    void draw_rect(int x, int y, int w, int h, bool white = BLACK);
    void fill_rect(int x, int y, int w, int h, bool white = BLACK);
    void draw_round_rect(int x, int y, int w, int h, int r, bool white = BLACK);
    void fill_round_rect(int x, int y, int w, int h, int r, bool white = BLACK);
    void draw_dotted_hline(int x, int y, int w, int step = 3, bool white = BLACK);
    void draw_dashed_hline(int x, int y, int w, int dash = 2, int step = 5, bool white = BLACK);

    // Safe UTF-8 truncation by Unicode codepoint count (never splits multibyte chars)
    static std::string utf8_truncate_chars(const std::string& s, size_t max_chars);

    // Proportional UTF-8 e-Ink text rendering (with Spanish accents & true descenders)
    int measure_text_width(const std::string& text, FontStyle style = FontStyle::UI, int scale = 1) const;
    void draw_text(int x, int y, const std::string& text, FontStyle style = FontStyle::UI, bool white = BLACK, int scale = 1);
    void draw_text_centered(int center_x, int y, const std::string& text, FontStyle style = FontStyle::UI, bool white = BLACK, int scale = 1);
    void draw_text_right(int right_x, int y, const std::string& text, FontStyle style = FontStyle::UI, bool white = BLACK, int scale = 1);

    // Word-wrapped text block, returns number of lines drawn
    int draw_text_wrapped(int x, int y, int max_w, int max_lines, int line_height,
                          const std::string& text, FontStyle style = FontStyle::UI,
                          bool centered = false, bool white = BLACK);

    // Crisp geometric bold digits for Pomodoro/Flowtime countdown
    void draw_big_digit(int x, int y, char ch, int w, int h, int thick, bool white = BLACK);
    void draw_big_string_centered(int center_x, int y, const std::string& str,
                                  int digit_w, int digit_h, int thick, int gap, bool white = BLACK);

    // Small crisp icons
    void draw_battery_icon(int x, int y, int pct, bool charging, bool white = BLACK);
    void draw_wifi_icon(int x, int y, bool white = BLACK);
    void draw_checkbox(int x, int y, bool checked, bool white = BLACK);
    void draw_progress_bar(int x, int y, int w, int h, float ratio, bool white = BLACK);

    const uint8_t* data() const { return buf_; }
    uint8_t* mutable_data() { return buf_; }

private:
    static std::vector<uint32_t> decode_utf8(const std::string& s);
    void draw_prop_glyph(int x, int y, uint32_t cp, FontStyle style, int scale, bool white);

    uint8_t buf_[DisplaySpec::BUFFER_BYTES];
};
