#include "ui/ui_renderer.h"
#include "ui/pixel_art.h"
#include "ui/qr_tiny.h"
#include <algorithm>
#include <cstdio>
#include <string>

namespace {

constexpr int W = DisplaySpec::WIDTH; // 250

const char* bonsai_species_name(int species) {
    static const char* NAMES[3] = {"Pino", "Cerezo", "Arce"};
    if (species < 0 || species > 2) return NAMES[0];
    return NAMES[species];
}

std::string format_task_label(const TaskItem& t) {
    if (!t.subject.empty()) return "[" + t.subject + "] " + t.title;
    return t.title;
}

std::string format_task_progress(const TaskItem& t) {
    char buf[16];
    if (t.target_pomodoros > 0) {
        std::snprintf(buf, sizeof(buf), "%d/%dp", t.completed_pomodoros, t.target_pomodoros);
        return buf;
    }
    if (t.completed_pomodoros > 0) {
        std::snprintf(buf, sizeof(buf), "%dp", t.completed_pomodoros);
        return buf;
    }
    return "";
}

std::string strip_http_prefix(const std::string& url) {
    if (url.rfind("http://", 0) == 0) return url.substr(7);
    if (url.rfind("https://", 0) == 0) return url.substr(8);
    return url;
}

void draw_dashed_vline(Canvas1Bit& c, int x, int y, int h, int dash = 2, int step = 5) {
    if (dash < 1) dash = 1;
    if (step <= dash) step = dash + 1;
    for (int i = 0; i < h; i += step) {
        int seg = std::min(dash, h - i);
        c.draw_vline(x, y + i, seg, Canvas1Bit::BLACK);
    }
}

// Paper-first clean white top bar (y=0..15): battery icon is ALWAYS rendered;
// exact % is shown ONLY when <= 25% so the header stays spacious and crisp.
void draw_top_bar(Canvas1Bit& c, const std::string& left, const std::string& right_mid,
                  const SensorData& s, const std::string& left_pill = "", int left_x_start = 6) {
    c.draw_hline(0, 15, W, Canvas1Bit::BLACK);

    int text_x = left_x_start;
    if (!left_pill.empty()) {
        int pw = c.measure_text_width(left_pill, FontStyle::UI_BOLD) + 8;
        c.fill_round_rect(4, 2, pw, 12, 2, Canvas1Bit::BLACK);
        c.draw_text(8, 0, left_pill, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        text_x = 4 + pw + 5;
    }

    int shown_pct = s.display_battery_pct();
    const int bat_x = 225; // 21px wide (225..245) -> always visible!
    c.draw_battery_icon(bat_x, 3, shown_pct, s.usb_powered, Canvas1Bit::BLACK);

    int right_cursor = bat_x - 4;
    int left_end = text_x;
    if (!left.empty()) {
        int avail_left = std::max(30, right_cursor - text_x - 4);
        int lw = c.measure_text_width(left, FontStyle::UI_BOLD);
        if (lw <= avail_left) {
            c.draw_text(text_x, 0, left, FontStyle::UI_BOLD, Canvas1Bit::BLACK);
            left_end = text_x + lw;
        } else {
            c.draw_text_wrapped(text_x, 0, avail_left, 1, 12, left, FontStyle::UI_BOLD, false, Canvas1Bit::BLACK);
            left_end = text_x + avail_left;
        }
    }

    // Show % text ONLY when battery is low (<= 25%) and space permits
    if (shown_pct <= 25) {
        char pct_buf[8];
        std::snprintf(pct_buf, sizeof(pct_buf), "%d%%", shown_pct);
        int pct_w = c.measure_text_width(pct_buf, FontStyle::UI_BOLD);
        if (right_cursor - pct_w >= left_end + 5) {
            c.draw_text_right(right_cursor, 0, pct_buf, FontStyle::UI_BOLD, Canvas1Bit::BLACK);
            right_cursor -= (pct_w + 6);
        }
    }

    if (!right_mid.empty()) {
        int mid_w = c.measure_text_width(right_mid, FontStyle::UI);
        if (right_cursor - mid_w >= left_end + 5) {
            c.draw_text_right(right_cursor, 0, right_mid, FontStyle::UI, Canvas1Bit::BLACK);
        }
    }
}

// High-contrast 20px selectable row:
// Selected = 10px solid black left [>] chevron block + crisp 2px outer border.
// Unselected = clean paper row with subtle bottom dashed rule for maximum figure-ground separation.
void draw_selectable_row(Canvas1Bit& c, int x, int y, int w, int h, bool selected) {
    if (selected) {
        c.fill_round_rect(x, y, w, h, 2, Canvas1Bit::WHITE);
        c.draw_round_rect(x, y, w, h, 2, Canvas1Bit::BLACK);
        c.draw_rect(x + 1, y + 1, w - 2, h - 2, Canvas1Bit::BLACK);
        c.fill_rect(x + 1, y + 1, 10, h - 2, Canvas1Bit::BLACK);

        // Crisp 4x7 white '>' chevron centered inside the 10px black block
        const int cx = x + 4;
        const int cy = y + (h - 7) / 2;
        static const char* const CHEV[7] = {
            "#...",
            "##..",
            ".##.",
            "..##",
            ".##.",
            "##..",
            "#..."
        };
        PixelArt::draw_sprite(c, cx, cy, CHEV, 7, 1, Canvas1Bit::WHITE);
    } else {
        c.draw_dashed_hline(x + 14, y + h - 1, std::max(0, w - 18), 2, 5, Canvas1Bit::BLACK);
    }
}

// 6px wide scrollbar with 4px solid black thumb
void draw_scrollbar(Canvas1Bit& c, int x, int y, int h, int total, int visible, int start_idx) {
    if (total <= visible || total <= 0) return;
    c.draw_rect(x, y, 6, h, Canvas1Bit::BLACK);
    int thumb_h = std::max(14, (h * visible) / total);
    int max_start = total - visible;
    int thumb_y = y + 1 + (((h - 2) - thumb_h) * start_idx) / std::max(1, max_start);
    if (thumb_y + thumb_h > y + h - 1) thumb_y = y + h - 1 - thumb_h;
    c.fill_rect(x + 1, thumb_y, 4, thumb_h, Canvas1Bit::BLACK);
}

// Unified key-cap primitive: [1x] [L] [2x]
int measure_key_chip(const Canvas1Bit& c, const char* key, const std::string& label) {
    int kw = c.measure_text_width(key, FontStyle::UI_BOLD) + 6;
    if (label.empty()) return kw;
    return kw + 4 + c.measure_text_width(label, FontStyle::UI);
}

int draw_key_chip(Canvas1Bit& c, int x, int y, const char* key, const std::string& label) {
    int kw = c.measure_text_width(key, FontStyle::UI_BOLD) + 6;
    c.fill_round_rect(x, y, kw, 14, 2, Canvas1Bit::BLACK);
    c.draw_text(x + 3, y - 1, key, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    if (!label.empty()) {
        c.draw_text(x + kw + 4, y - 1, label, FontStyle::UI, Canvas1Bit::BLACK);
        return kw + 4 + c.measure_text_width(label, FontStyle::UI);
    }
    return kw;
}

void draw_dock_bar(Canvas1Bit& c, const char* k_left, const std::string& l_left,
                   const char* k_right, const std::string& l_right) {
    c.draw_hline(0, 103, W, Canvas1Bit::BLACK);
    const bool has_left = (k_left != nullptr && k_left[0] != '\0');
    const bool has_right = (k_right != nullptr && k_right[0] != '\0');
    if (has_left && !has_right) {
        int cw = measure_key_chip(c, k_left, l_left);
        draw_key_chip(c, (W - cw) / 2, 106, k_left, l_left);
    } else if (!has_left && has_right) {
        int cw = measure_key_chip(c, k_right, l_right);
        draw_key_chip(c, (W - cw) / 2, 106, k_right, l_right);
    } else {
        if (has_left) {
            draw_key_chip(c, 6, 106, k_left, l_left);
        }
        if (has_right) {
            int rw = measure_key_chip(c, k_right, l_right);
            draw_key_chip(c, W - 6 - rw, 106, k_right, l_right);
        }
    }
}

void draw_cycle_dots(Canvas1Bit& c, int center_x, int y, int current_cycle, int total_cycles) {
    int total_c = std::min(8, std::max(1, total_cycles));
    int step = (total_c > 6) ? 10 : 12;
    int dots_w = (total_c - 1) * step + 8;
    int dx = center_x - dots_w / 2;
    for (int i = 1; i <= total_c; ++i) {
        if (i <= current_cycle) {
            c.fill_round_rect(dx, y, 8, 8, 1, Canvas1Bit::BLACK);
        } else {
            // 8x8 hollow dot with bold 2px outline
            c.draw_rect(dx, y, 8, 8, Canvas1Bit::BLACK);
            c.draw_rect(dx + 1, y + 1, 6, 6, Canvas1Bit::BLACK);
        }
        dx += step;
    }
}

void draw_posture_card(Canvas1Bit& c, int x, int y, int w, int h, int tip_idx) {
    struct PostureHeadline { const char* line1; const char* line2; };
    static const PostureHeadline TIPS[4] = {
        {"SUELTA",  "HOMBROS"},
        {"RELAJA",  "MANDÍBULA"},
        {"ESPALDA", "RECTA"},
        {"BAJA",    "HOMBROS"}
    };
    const auto& tip = TIPS[tip_idx & 3];
    // High-contrast inverted black card with 2 huge white UI_LG words (instant 0.5s desk glance)
    c.fill_round_rect(x, y, w, h, 3, Canvas1Bit::BLACK);
    int cx = x + w / 2;
    int y1 = y + (h - 42) / 2;
    c.draw_text_centered(cx, y1, tip.line1, FontStyle::UI_LG, Canvas1Bit::WHITE);
    c.draw_text_centered(cx, y1 + 24, tip.line2, FontStyle::UI_LG, Canvas1Bit::WHITE);
}

void draw_pause_dock(const AppController& app, Canvas1Bit& c, bool is_flowtime) {
    c.draw_hline(0, 103, W, Canvas1Bit::BLACK);
    const auto& st = app.state();
    int count = app.pause_action_count();
    int sel = static_cast<int>(st.pause_action_idx);
    if (sel < 0 || sel >= count) sel = 0;

    int cx = 6;
    for (int i = 0; i < count; ++i) {
        PauseAction act = app.pause_action_at(i);
        char lbl[24];
        if (act == PauseAction::RESUME) {
            std::snprintf(lbl, sizeof(lbl), "Reanudar");
        } else if (act == PauseAction::COMPLETE_TASK) {
            std::snprintf(lbl, sizeof(lbl), "Hecha");
        } else {
            if (is_flowtime && st.flow_elapsed_seconds >= 300) {
                std::snprintf(lbl, sizeof(lbl), "Desc.%dm", app.flowtime_suggested_break_min());
            } else {
                std::snprintf(lbl, sizeof(lbl), "Salir");
            }
        }
        bool is_sel = (i == sel);
        FontStyle fstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;
        int tw = c.measure_text_width(lbl, fstyle);
        int pw = tw + 10;
        if (is_sel) {
            c.fill_round_rect(cx, 105, pw, 15, 2, Canvas1Bit::BLACK);
            c.draw_text_centered(cx + pw / 2, 105, lbl, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        } else {
            c.draw_round_rect(cx, 105, pw, 15, 2, Canvas1Bit::BLACK);
            c.draw_text_centered(cx + pw / 2, 105, lbl, FontStyle::UI, Canvas1Bit::BLACK);
        }
        cx += pw + 4;
    }

    // Concise [1x/L] hint right-aligned
    c.draw_text_right(W - 6, 105, "1x/L", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
}

void render_idle(const AppController& app, Canvas1Bit& c) {
    const auto& prof = app.config().current_profile();
    int today_s = app.today_sessions();
    bool zero_today = (today_s == 0);

    // y=0..15: Clean white top bar ("0 HOY" compact inverted pill if zero_today)
    int days_left = -1;
    const DeadlineItem* dl = app.nearest_deadline(days_left);
    char left_hdr[48];
    char right_hdr[16];
    std::snprintf(right_hdr, sizeof(right_hdr), "%d/%d", today_s, app.config().daily_goal_sessions);

    if (dl) {
        std::string stitle = Canvas1Bit::utf8_truncate_chars(dl->title, zero_today ? 10 : 14);
        bool time_ok = (app.last_datetime().year >= 2020);
        if (!time_ok) {
            std::snprintf(left_hdr, sizeof(left_hdr), "Ex: %s --d", stitle.c_str());
        } else if (days_left == 0) {
            std::snprintf(left_hdr, sizeof(left_hdr), "Ex: %s ¡HOY!", stitle.c_str());
        } else if (days_left == 1) {
            std::snprintf(left_hdr, sizeof(left_hdr), "Ex: %s Mañ.", stitle.c_str());
        } else {
            std::snprintf(left_hdr, sizeof(left_hdr), "Ex: %s %dd", stitle.c_str(), days_left);
        }
    } else if (zero_today && app.streak_broken()) {
        std::snprintf(left_hdr, sizeof(left_hdr), "Racha rota");
    } else if (zero_today) {
        std::snprintf(left_hdr, sizeof(left_hdr), "Sin empezar");
    } else {
        std::snprintf(left_hdr, sizeof(left_hdr), "Hoy %d/%d · %dm",
                      today_s, app.config().daily_goal_sessions, app.today_minutes());
        right_hdr[0] = '\0';
    }

    const char* top_pill = !app.storage_ok() ? "ERROR MEMORIA" : (zero_today ? "0 HOY" : "");
    draw_top_bar(c, left_hdr, right_hdr, app.last_sensors(), top_pill);

    // y=17..46: Primary Active Task in UI_LG (2.13mm cap height) + checkbox + progress
    const TaskItem* t = app.active_task();
    c.draw_checkbox(6, 27, false, Canvas1Bit::BLACK);
    int right_limit = W - 6;
    if (t && !t->done) {
        std::string pstr = format_task_progress(*t);
        if (!pstr.empty()) {
            int pw = c.measure_text_width(pstr, FontStyle::UI_BOLD);
            c.draw_text_right(W - 6, 25, pstr, FontStyle::UI_BOLD, Canvas1Bit::BLACK);
            right_limit = W - 6 - pw - 6;
        }
        int max_task_w = std::max(60, right_limit - 21);
        c.draw_text_wrapped(21, 23, max_task_w, 1, 18, format_task_label(*t),
                            FontStyle::UI_LG, false, Canvas1Bit::BLACK);
    } else {
        c.draw_text(21, 23, "Sesión libre", FontStyle::UI_LG, Canvas1Bit::BLACK);
    }

    c.draw_dashed_hline(6, 47, W - 12, 2, 5, Canvas1Bit::BLACK);

    // y=48..100: Quote in bold QUOTE_MD (up to 3 wrapped lines)
    const auto& q = app.active_quote();
    std::string quoted = "“" + q.text + "”";
    int est_w = c.measure_text_width(quoted, FontStyle::QUOTE);
    int approx_lines = std::max(1, std::min(3, (est_w + 233) / 234));
    bool show_author = (approx_lines <= 2) && !q.author.empty() &&
                       q.author != "Realidad" && q.author != "Sin excusas";
    int block_h = approx_lines * 16 + (show_author ? 12 : 0);
    int qy = 49 + std::max(0, (50 - block_h) / 2);

    int drawn_lines = c.draw_text_wrapped(8, qy, W - 16, 3, 16, quoted,
                                          FontStyle::QUOTE, true, Canvas1Bit::BLACK);
    if (show_author && drawn_lines <= 2) {
        int ay = std::min(88, qy + drawn_lines * 16 + 1);
        c.draw_text_right(W - 8, ay, "— " + q.author, FontStyle::UI, Canvas1Bit::BLACK);
    }

    // y=102..122: Bottom action strip ([1x] Menú left + solid black [L] Empezar Xm CTA pill right)
    c.draw_hline(0, 102, W, Canvas1Bit::BLACK);
    const auto& sens = app.last_sensors();
    int bat_shown = sens.display_battery_pct();
    if (bat_shown <= 15 && !sens.usb_powered) {
        char low_buf[40];
        std::snprintf(low_buf, sizeof(low_buf), "BATERÍA BAJA (%d%%) · USB-C", bat_shown);
        c.fill_round_rect(6, 104, W - 12, 16, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 105, low_buf, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else {
        draw_key_chip(c, 6, 105, "1x", "Menú");

        char cta_buf[28];
        std::snprintf(cta_buf, sizeof(cta_buf), "[L] Empezar %dm", prof.focus_min);
        int cta_w = c.measure_text_width(cta_buf, FontStyle::UI_BOLD) + 12;
        int cta_x = W - 6 - cta_w;
        c.fill_round_rect(cta_x, 104, cta_w, 16, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(cta_x + cta_w / 2, 105, cta_buf, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    }
}

void render_menu(const AppController& app, Canvas1Bit& c) {
    const bool secondary = app.state().menu_secondary;
    const int count = app.menu_item_count();
    int sel = app.state().menu_idx;
    if (sel < 0) sel = 0;
    if (sel >= count) sel = count - 1;

    char cnt[12];
    std::snprintf(cnt, sizeof(cnt), "%d/%d", sel + 1, count);
    draw_top_bar(c, secondary ? "AJUSTES Y WEB" : "MENÚ PRINCIPAL", cnt, app.last_sensors());

    const auto& prof = app.config().current_profile();
    char b_prof[16], b_tasks[16], b_dl[16], b_stats[16];
    std::snprintf(b_prof, sizeof(b_prof), "%d/%d", prof.focus_min, prof.short_break_min);
    int done_t = 0;
    for (const auto& t : app.tasks()) if (t.done) done_t++;
    std::snprintf(b_tasks, sizeof(b_tasks), "%d/%zu", done_t, app.tasks().size());
    int dleft = -1;
    app.nearest_deadline(dleft);
    bool time_ok = (app.last_datetime().year >= 2020);
    if (time_ok && dleft >= 0) std::snprintf(b_dl, sizeof(b_dl), "%dd", dleft);
    else                       std::snprintf(b_dl, sizeof(b_dl), "%zu", app.deadlines().size());
    std::snprintf(b_stats, sizeof(b_stats), "R:%dd", app.effective_streak_days());

    std::string prof_label = "Perfil: " + Canvas1Bit::utf8_truncate_chars(prof.name, 14);

    struct MenuRow { std::string label; std::string badge; };
    MenuRow primary_rows[7] = {
        {"Warmup 5m",       "5m!"},
        {"Flowtime",        "00+"},
        {"Tareas",          b_tasks},
        {"Entregas",        b_dl},
        {"Fin de jornada",  "Zzz"},
        {"Ajustes y Web >", "4"},
        {"← Inicio",        ""}
    };
    MenuRow secondary_rows[5] = {
        {prof_label,          b_prof},
        {"Sincronizar ahora", "WiFi"},
        {"Estadísticas",      b_stats},
        {"Portal Web",        "QR"},
        {"← Volver",          ""}
    };
    const MenuRow* rows = secondary ? secondary_rows : primary_rows;

    // y=18..98: 4 visible 20px rows + 6px scrollbar when count > 4
    const int visible = 4;
    int start = 0;
    if (sel >= visible) start = sel - visible + 1;
    int row_w = (count > visible) ? 232 : (W - 12);

    int y = 18;
    for (int i = start; i < count && i < start + visible; ++i) {
        bool is_sel = (i == sel);
        draw_selectable_row(c, 6, y, row_w, 20, is_sel);

        FontStyle bstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;
        int bw = rows[i].badge.empty() ? 0 : c.measure_text_width(rows[i].badge, bstyle);
        int label_max_w = std::max(40, row_w - 22 - (bw > 0 ? (bw + 6) : 0));
        c.draw_text_wrapped(21, y + 1, label_max_w, 1, 16, rows[i].label,
                            FontStyle::QUOTE, false, Canvas1Bit::BLACK);
        if (!rows[i].badge.empty()) {
            c.draw_text_right(6 + row_w - 6, y + 2, rows[i].badge, bstyle, Canvas1Bit::BLACK);
        }
        y += 20;
    }

    draw_scrollbar(c, 242, 18, 80, count, visible, start);

    // y=103..122: Micro-dock
    const char* l_action = "Abrir";
    if (secondary && sel == 0) {
        l_action = "Cambiar";
    } else if (sel == count - 1) {
        l_action = "Volver";
    }
    draw_dock_bar(c, "1x", "Siguiente", "L", l_action);
}

void render_focus(const AppController& app, Canvas1Bit& c, bool paused) {
    const auto& st = app.state();
    const auto& prof = app.config().current_profile();

    char hdr[32];
    if (st.is_warmup) {
        std::snprintf(hdr, sizeof(hdr), "%s", paused ? "WARMUP · PAUSA" : "WARMUP 5m");
    } else {
        std::snprintf(hdr, sizeof(hdr), "%s %d/%d",
                      paused ? "PAUSA" : "ENFOQUE",
                      st.current_cycle, prof.cycles_before_long);
    }
    draw_top_bar(c, hdr, "", app.last_sensors());

    // Left (x=0..96): Huge 44px digits + min / PAUSA pill + 8x8 cycle dots (kept visible when paused!)
    int rem_min = (st.remaining_seconds + 59) / 60;
    if (rem_min < 0) rem_min = 0;
    char num_buf[8];
    std::snprintf(num_buf, sizeof(num_buf), "%02d", rem_min);

    if (rem_min >= 100) c.draw_big_string_centered(49, 20, num_buf, 20, 42, 4, 4, Canvas1Bit::BLACK);
    else                c.draw_big_string_centered(49, 20, num_buf, 24, 44, 5, 6, Canvas1Bit::BLACK);

    if (paused) {
        c.fill_round_rect(21, 67, 56, 14, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(49, 66, "PAUSA", FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else {
        c.draw_text_centered(49, 66, "min", FontStyle::UI, Canvas1Bit::BLACK);
    }

    int total_c = st.is_warmup ? 1 : prof.cycles_before_long;
    draw_cycle_dots(c, 49, 86, st.current_cycle, total_c);

    // Right (x=102..244): Posture alert (solid black 2-word UI_LG) OR full-height UI_LG task card + 6px bar
    float elapsed_ratio = 0.0f;
    if (st.total_block_seconds > 0) {
        elapsed_ratio = 1.0f - (static_cast<float>(st.remaining_seconds) /
                                static_cast<float>(st.total_block_seconds));
    }

    if (st.posture_alert_active && !paused) {
        draw_posture_card(c, 102, 20, 142, 78, st.posture_tip_idx);
    } else {
        c.draw_round_rect(102, 20, 142, 68, 2, Canvas1Bit::BLACK);
        const TaskItem* task = app.active_task();
        if (task) {
            std::string lbl = format_task_label(*task);
            int drawn = c.draw_text_wrapped(108, 24, 130, 3, 18, lbl,
                                            FontStyle::UI_LG, false, Canvas1Bit::BLACK);
            std::string pstr = format_task_progress(*task);
            if (!pstr.empty() && drawn <= 2) {
                c.draw_text_right(239, 72, pstr, FontStyle::UI, Canvas1Bit::BLACK);
            }
        } else {
            c.draw_text_centered(173, 45, "Sesión libre", FontStyle::UI_LG, Canvas1Bit::BLACK);
        }
        c.draw_progress_bar(102, 92, 142, 6, elapsed_ratio, Canvas1Bit::BLACK);
    }

    // y=103..122 Dock
    if (paused) {
        draw_pause_dock(app, c, false);
    } else {
        draw_dock_bar(c, "1x", "Pausar", nullptr, "");
    }
}

void render_flowtime(const AppController& app, Canvas1Bit& c, bool paused) {
    const auto& st = app.state();
    int elapsed_min = st.flow_elapsed_seconds / 60;
    int sug_break = app.flowtime_suggested_break_min();

    char right_tag[20];
    if (st.flow_elapsed_seconds >= 300) {
        std::snprintf(right_tag, sizeof(right_tag), "Desc. %dm", sug_break);
    } else {
        std::snprintf(right_tag, sizeof(right_tag), "Hoy %d/%d",
                      app.today_sessions(), app.config().daily_goal_sessions);
    }
    draw_top_bar(c, paused ? "FLOWTIME · PAUSA" : "FLOWTIME", right_tag, app.last_sensors());

    // Left (x=0..96): Huge 44px elapsed digits + min/PAUSA + status badge
    char num_buf[8];
    std::snprintf(num_buf, sizeof(num_buf), "%02d", elapsed_min);
    if (elapsed_min >= 100) c.draw_big_string_centered(49, 20, num_buf, 20, 42, 4, 4, Canvas1Bit::BLACK);
    else                    c.draw_big_string_centered(49, 20, num_buf, 24, 44, 5, 6, Canvas1Bit::BLACK);

    if (paused) {
        c.fill_round_rect(21, 67, 56, 14, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(49, 66, "PAUSA", FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else {
        c.draw_text_centered(49, 66, "min", FontStyle::UI, Canvas1Bit::BLACK);
    }

    char sub_badge[20];
    if (st.flow_elapsed_seconds >= 300) {
        std::snprintf(sub_badge, sizeof(sub_badge), "Desc: %dm", sug_break);
    } else {
        std::snprintf(sub_badge, sizeof(sub_badge), "Sin límite");
    }
    c.draw_round_rect(12, 84, 74, 14, 2, Canvas1Bit::BLACK);
    c.draw_text_centered(49, 83, sub_badge, FontStyle::UI, Canvas1Bit::BLACK);

    // Right (x=102..244): Posture alert OR full-height UI_LG task card
    if (st.posture_alert_active && !paused) {
        draw_posture_card(c, 102, 20, 142, 78, st.posture_tip_idx);
    } else {
        c.draw_round_rect(102, 20, 142, 78, 2, Canvas1Bit::BLACK);
        const TaskItem* task = app.active_task();
        if (task) {
            std::string lbl = format_task_label(*task);
            int drawn = c.draw_text_wrapped(108, 25, 130, 3, 18, lbl,
                                            FontStyle::UI_LG, false, Canvas1Bit::BLACK);
            std::string pstr = format_task_progress(*task);
            if (!pstr.empty() && drawn <= 2) {
                c.draw_text_right(239, 82, pstr, FontStyle::UI, Canvas1Bit::BLACK);
            }
        } else {
            c.draw_text_centered(173, 50, "Flujo libre", FontStyle::UI_LG, Canvas1Bit::BLACK);
        }
    }

    // y=103..122 Dock
    if (paused) {
        draw_pause_dock(app, c, true);
    } else {
        draw_dock_bar(c, "1x", "Pausar", nullptr, "");
    }
}

void render_confirm_abandon(const AppController& app, Canvas1Bit& c) {
    const auto& st = app.state();
    const bool is_flowtime = (st.abandon_return_screen == ScreenMode::FLOWTIME_FOCUS ||
                              st.abandon_return_screen == ScreenMode::FLOWTIME_PAUSED);
    if (is_flowtime) {
        int elapsed_min = std::max(0, st.flow_elapsed_seconds / 60);
        char tag[20];
        std::snprintf(tag, sizeof(tag), "%dm", elapsed_min);
        draw_top_bar(c, "¿SALIR DE FLOWTIME?", tag, app.last_sensors());

        char msg[120];
        std::snprintf(msg, sizeof(msg),
                      "Llevas %d min enfocado. ¿Seguro que quieres salir?",
                      elapsed_min);
        c.draw_text_wrapped(10, 22, W - 20, 3, 16, msg, FontStyle::QUOTE, true, Canvas1Bit::BLACK);
    } else {
        int rem_min = (st.remaining_seconds + 59) / 60;
        if (rem_min < 1) rem_min = 1;
        char rem_tag[20];
        std::snprintf(rem_tag, sizeof(rem_tag), "Quedan %dm", rem_min);
        draw_top_bar(c, "¿ABANDONAR BLOQUE?", rem_tag, app.last_sensors());

        char msg[120];
        std::snprintf(msg, sizeof(msg),
                      "Solo faltan %d min. Si abandonas quedará registrado.",
                      rem_min);
        c.draw_text_wrapped(10, 22, W - 20, 3, 16, msg, FontStyle::QUOTE, true, Canvas1Bit::BLACK);
    }

    // Properly vertically centered counter box
    char ab_buf[44];
    std::snprintf(ab_buf, sizeof(ab_buf), "Abandonos hoy: %d · Total: %d",
                  app.today_abandoned(), app.stats().total_abandoned);
    c.draw_round_rect(20, 76, W - 40, 20, 2, Canvas1Bit::BLACK);
    c.draw_text_centered(W / 2, 78, ab_buf, FontStyle::UI_BOLD, Canvas1Bit::BLACK);

    draw_dock_bar(c, "1x", "Volver", "L", "Abandonar");
}

void render_warmup_done(const AppController& app, Canvas1Bit& c) {
    const auto& p = app.config().current_profile();
    int ext_min = (p.focus_min > 5) ? (p.focus_min - 5) : p.focus_min;
    int sel = static_cast<int>(app.state().warmup_action_idx);
    if (sel < 0 || sel > 2) sel = 0;

    draw_top_bar(c, "WARMUP 5m", "¡Hecho!", app.last_sensors());

    c.draw_text_centered(W / 2, 18, "Inercia rota. ¿Cómo sigues?", FontStyle::UI, Canvas1Bit::BLACK);

    char ext_lbl[28];
    std::snprintf(ext_lbl, sizeof(ext_lbl), "Seguir +%dm", ext_min);

    struct WarmupRow { const char* label; const char* badge; };
    WarmupRow rows[3] = {
        {ext_lbl,    "Bloque"},
        {"Flowtime", "Sin límite"},
        {"Terminar", "Inicio"}
    };

    int y = 36;
    for (int i = 0; i < 3; ++i) {
        bool is_sel = (i == sel);
        draw_selectable_row(c, 6, y, W - 12, 20, is_sel);
        c.draw_text(21, y + 1, rows[i].label, FontStyle::QUOTE, Canvas1Bit::BLACK);
        c.draw_text_right(W - 12, y + 2, rows[i].badge,
                          is_sel ? FontStyle::UI_BOLD : FontStyle::UI, Canvas1Bit::BLACK);
        y += 21;
    }

    draw_dock_bar(c, "1x", "Elegir", "L", "Ok");
}

void render_break(const AppController& app, Canvas1Bit& c) {
    const auto& st = app.state();
    int rem_min = (st.remaining_seconds + 59) / 60;
    if (rem_min < 0) rem_min = 0;

    char right_hdr[20];
    std::snprintf(right_hdr, sizeof(right_hdr), "Hoy %d/%d",
                  app.today_sessions(), app.config().daily_goal_sessions);
    draw_top_bar(c, st.is_long_break ? "DESC. LARGO" : "DESCANSO", right_hdr, app.last_sensors());

    // Left: clean "¡HECHO!" / "RESPIRA" pill + enlarged 20x36 break timer + 6px progress bar
    const char* badge = st.just_completed_block ? "¡HECHO!" : "RESPIRA";
    c.fill_round_rect(8, 20, 82, 16, 2, Canvas1Bit::BLACK);
    c.draw_text_centered(49, 20, badge, FontStyle::UI_BOLD, Canvas1Bit::WHITE);

    char num_buf[8];
    std::snprintf(num_buf, sizeof(num_buf), "%02d", rem_min);
    c.draw_big_string_centered(49, 41, num_buf, 20, 36, 4, 4, Canvas1Bit::BLACK);
    c.draw_text_centered(49, 77, "min", FontStyle::UI, Canvas1Bit::BLACK);

    float elapsed_ratio = 0.0f;
    if (st.total_block_seconds > 0) {
        elapsed_ratio = 1.0f - (static_cast<float>(st.remaining_seconds) /
                                static_cast<float>(st.total_block_seconds));
    }
    c.draw_progress_bar(8, 93, 82, 6, elapsed_ratio, Canvas1Bit::BLACK);

    draw_dashed_vline(c, 99, 20, 78, 2, 5);

    // Right: current_break_tip() wrapped in bold QUOTE_MD
    const char* tip_ptr = app.current_break_tip();
    std::string tip = (tip_ptr && tip_ptr[0] != '\0') ? tip_ptr : "Respira profundo y descansa la vista.";
    int est_w = c.measure_text_width(tip, FontStyle::QUOTE);
    int approx_lines = std::max(1, std::min(4, (est_w + 137) / 138));
    int tip_y = 21 + std::max(0, (76 - approx_lines * 16) / 2);
    c.draw_text_wrapped(105, tip_y, 139, 4, 16, tip, FontStyle::QUOTE, false, Canvas1Bit::BLACK);

    // 2-option selectable dock ([Saltar] · [Inicio]) highlighting break_action_idx
    c.draw_hline(0, 103, W, Canvas1Bit::BLACK);
    int b_sel = (st.break_action_idx == 0) ? 0 : 1;
    const char* opts[2] = {"Saltar", "Inicio"};
    int ox = 6;
    for (int i = 0; i < 2; ++i) {
        bool is_sel = (i == b_sel);
        FontStyle fstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;
        int pw = c.measure_text_width(opts[i], fstyle) + 12;
        if (is_sel) {
            c.fill_round_rect(ox, 105, pw, 15, 2, Canvas1Bit::BLACK);
            c.draw_text_centered(ox + pw / 2, 105, opts[i], FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        } else {
            c.draw_round_rect(ox, 105, pw, 15, 2, Canvas1Bit::BLACK);
            c.draw_text_centered(ox + pw / 2, 105, opts[i], FontStyle::UI, Canvas1Bit::BLACK);
        }
        ox += pw + 6;
    }

    int r_ok = measure_key_chip(c, "L", "Ok");
    int r_sw = measure_key_chip(c, "1x", "Elegir");
    int rx = W - 6 - r_ok;
    draw_key_chip(c, rx, 106, "L", "Ok");
    draw_key_chip(c, rx - 6 - r_sw, 106, "1x", "Elegir");
}

void render_zen_break(const AppController& app, Canvas1Bit& c) {
    // Legacy screen fallback: redirect visually to calm break view
    render_break(app, c);
}

void render_bonsai_view(const AppController& app, Canvas1Bit& c) {
    const auto& stats = app.stats();
    char title_hdr[28];
    if (stats.bonsai_completed_trees > 0) {
        std::snprintf(title_hdr, sizeof(title_hdr), "MI BONSÁI x%d", stats.bonsai_completed_trees);
    } else {
        std::snprintf(title_hdr, sizeof(title_hdr), "MI BONSÁI");
    }
    char right_hdr[16];
    std::snprintf(right_hdr, sizeof(right_hdr), "Nv.%d/5", app.bonsai_stage() + 1);
    draw_top_bar(c, title_hdr, right_hdr, app.last_sensors());

    c.draw_round_rect(10, 20, 64, 62, 3, Canvas1Bit::BLACK);
    PixelArt::draw_bonsai_stage(c, 18, 27, app.bonsai_stage(), 2, Canvas1Bit::BLACK);

    int hx = 24;
    for (int i = 0; i < 3; ++i) {
        PixelArt::draw_heart(c, hx + i * 13, 87, i < stats.bonsai_vitality, Canvas1Bit::BLACK);
    }

    int floor_xp = 0, next_xp = 50;
    app.bonsai_stage_bounds(floor_xp, next_xp);
    c.draw_text(84, 20, app.bonsai_stage_name(), FontStyle::UI_LG, Canvas1Bit::BLACK);

    float ratio = 1.0f;
    char xp_buf[32];
    if (app.bonsai_stage() < 4 && next_xp > floor_xp) {
        ratio = static_cast<float>(stats.bonsai_xp - floor_xp) /
                static_cast<float>(next_xp - floor_xp);
        std::snprintf(xp_buf, sizeof(xp_buf), "%d / %d XP", stats.bonsai_xp, next_xp);
    } else {
        std::snprintf(xp_buf, sizeof(xp_buf), "%d XP · MÁX", stats.bonsai_xp);
    }
    c.draw_progress_bar(84, 42, 156, 8, ratio, Canvas1Bit::BLACK);
    c.draw_text(84, 54, xp_buf, FontStyle::UI, Canvas1Bit::BLACK);

    char sp_buf[32];
    std::snprintf(sp_buf, sizeof(sp_buf), "Especie: %s", bonsai_species_name(stats.bonsai_species));
    c.draw_text(84, 69, sp_buf, FontStyle::UI, Canvas1Bit::BLACK);

    char st_buf[36];
    std::snprintf(st_buf, sizeof(st_buf), "Sesiones: %d · Racha: %dd",
                  stats.total_sessions, app.effective_streak_days());
    c.draw_text(84, 83, st_buf, FontStyle::UI, Canvas1Bit::BLACK);

    draw_dock_bar(c, "1x", "Volver", app.can_replant_bonsai() ? "L" : nullptr,
                  app.can_replant_bonsai() ? "Replantar" : "");
}

void render_tasks(const AppController& app, Canvas1Bit& c) {
    const auto& tasks = app.tasks();
    const int n_tasks = static_cast<int>(tasks.size());
    const int total_rows = app.tasks_row_count();
    int done_cnt = 0;
    for (const auto& t : tasks) if (t.done) done_cnt++;

    char cnt[16];
    std::snprintf(cnt, sizeof(cnt), "%d/%d", done_cnt, n_tasks);
    draw_top_bar(c, "TAREAS", cnt, app.last_sensors());

    int sel = app.state().selected_task_idx;
    if (sel < 0) sel = 0;
    if (sel >= total_rows) sel = std::max(0, total_rows - 1);

    if (tasks.empty()) {
        c.draw_text_centered(W / 2, 27, "Sin tareas todavía", FontStyle::QUOTE, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 48, "Añádelas en el Portal Web", FontStyle::UI, Canvas1Bit::BLACK);
        draw_selectable_row(c, 6, 74, W - 12, 20, true);
        c.draw_text(21, 75, "← Volver", FontStyle::QUOTE, Canvas1Bit::BLACK);
        draw_dock_bar(c, nullptr, "", "L", "Volver");
        return;
    }

    const int visible = 4;
    int start = 0;
    if (sel >= visible) start = sel - visible + 1;
    int row_w = (total_rows > visible) ? 232 : (W - 12);

    int y = 18;
    for (int i = start; i < total_rows && i < start + visible; ++i) {
        bool is_sel = (i == sel);
        draw_selectable_row(c, 6, y, row_w, 20, is_sel);

        if (i < n_tasks) {
            const auto& t = tasks[i];
            c.draw_checkbox(21, y + 5, t.done, Canvas1Bit::BLACK);
            FontStyle pstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;
            std::string pstr = format_task_progress(t);
            int pw = pstr.empty() ? 0 : c.measure_text_width(pstr, pstyle);
            int text_x = 35;
            int max_w = std::max(40, (6 + row_w - 6) - text_x - (pw > 0 ? (pw + 5) : 0));
            c.draw_text_wrapped(text_x, y + 1, max_w, 1, 16, format_task_label(t),
                                FontStyle::QUOTE, false, Canvas1Bit::BLACK);
            if (!pstr.empty()) {
                c.draw_text_right(6 + row_w - 6, y + 2, pstr, pstyle, Canvas1Bit::BLACK);
            }
        } else if (i == n_tasks) {
            c.draw_text(21, y + 1, "▶ Estudiar", FontStyle::QUOTE, Canvas1Bit::BLACK);
            c.draw_text_right(6 + row_w - 6, y + 2, "Foco",
                              is_sel ? FontStyle::UI_BOLD : FontStyle::UI, Canvas1Bit::BLACK);
        } else {
            c.draw_text(21, y + 1, "← Volver", FontStyle::QUOTE, Canvas1Bit::BLACK);
        }
        y += 20;
    }

    draw_scrollbar(c, 242, 18, 80, total_rows, visible, start);

    const char* l_lbl = "Volver";
    if (sel < n_tasks) {
        l_lbl = tasks[sel].done ? "Desmarcar" : "Hecha";
    } else if (sel == n_tasks) {
        l_lbl = "Empezar";
    }
    draw_dock_bar(c, "1x", "Siguiente", "L", l_lbl);
}

void render_pomodoro_edit(const AppController& app, Canvas1Bit& c) {
    const auto& p = app.config().current_profile();
    int sel = app.state().edit_field_idx;
    draw_top_bar(c, "AJUSTAR POMODORO", "", app.last_sensors());

    bool prof_sel = (sel == 4);
    draw_selectable_row(c, 6, 19, W - 12, 20, prof_sel);
    char prof_line[56];
    std::string pname = Canvas1Bit::utf8_truncate_chars(p.name, 14);
    std::snprintf(prof_line, sizeof(prof_line), "Perfil: %s (%d/%zu)",
                  pname.c_str(),
                  app.config().active_profile_idx + 1,
                  app.config().profiles.size());
    c.draw_text(21, 20, prof_line, FontStyle::QUOTE, Canvas1Bit::BLACK);

    struct CardSpec { const char* title; int val; const char* unit; };
    CardSpec cards[4] = {
        {"FOCO",   p.focus_min,          "min"},
        {"CORTO",  p.short_break_min,    "min"},
        {"LARGO",  p.long_break_min,     "min"},
        {"CICLOS", p.cycles_before_long, "bloq."}
    };

    for (int i = 0; i < 4; ++i) {
        int cx = 6 + i * 60;
        int cw = 56;
        bool is_sel = (sel == i);
        if (is_sel) {
            c.fill_round_rect(cx, 43, cw, 56, 2, Canvas1Bit::WHITE);
            c.draw_round_rect(cx, 43, cw, 56, 2, Canvas1Bit::BLACK);
            c.draw_rect(cx + 1, 44, cw - 2, 54, Canvas1Bit::BLACK);
            c.fill_rect(cx, 43, cw, 14, Canvas1Bit::BLACK);
            c.draw_text_centered(cx + cw / 2, 42, cards[i].title, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        } else {
            c.draw_round_rect(cx, 43, cw, 56, 2, Canvas1Bit::BLACK);
            c.draw_text_centered(cx + cw / 2, 42, cards[i].title, FontStyle::UI, Canvas1Bit::BLACK);
        }

        char vbuf[12];
        std::snprintf(vbuf, sizeof(vbuf), "%d", cards[i].val);
        if (cards[i].val >= 100) {
            c.draw_big_string_centered(cx + cw / 2, 62, vbuf, 11, 20, 3, 2, Canvas1Bit::BLACK);
        } else {
            c.draw_big_string_centered(cx + cw / 2, 61, vbuf, 12, 22, 3, 4, Canvas1Bit::BLACK);
        }
        c.draw_text_centered(cx + cw / 2, 84, cards[i].unit, FontStyle::UI, Canvas1Bit::BLACK);
    }

    draw_dock_bar(c, "1x", "+Valor", "L", sel == 3 ? "Empezar" : "Siguiente");
}

void render_deadlines(const AppController& app, Canvas1Bit& c) {
    const auto& dls = app.deadlines();
    const int n_dls = static_cast<int>(dls.size());
    const int total_rows = app.deadlines_row_count();

    char cnt[12];
    std::snprintf(cnt, sizeof(cnt), "%d", n_dls);
    draw_top_bar(c, "ENTREGAS", cnt, app.last_sensors());

    int sel = app.state().selected_deadline_idx;
    if (sel < 0) sel = 0;
    if (sel >= total_rows) sel = std::max(0, total_rows - 1);

    if (dls.empty()) {
        c.draw_text_centered(W / 2, 27, "Sin entregas configuradas", FontStyle::QUOTE, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 48, "Sincroniza tu Calendario en Web", FontStyle::UI, Canvas1Bit::BLACK);
        draw_selectable_row(c, 6, 74, W - 12, 20, true);
        c.draw_text(21, 75, "← Volver", FontStyle::QUOTE, Canvas1Bit::BLACK);
        draw_dock_bar(c, nullptr, "", "L", "Volver");
        return;
    }

    const int visible = 4;
    int start = 0;
    if (sel >= visible) start = sel - visible + 1;
    int row_w = (total_rows > visible) ? 232 : (W - 12);

    int y = 18;
    for (int i = start; i < total_rows && i < start + visible; ++i) {
        bool is_sel = (i == sel);
        draw_selectable_row(c, 6, y, row_w, 20, is_sel);

        if (i < n_dls) {
            const auto& d = dls[i];
            int diff = app.days_until(d.target_day_key);
            char badge[16];
            if (app.last_datetime().year < 2020) {
                std::snprintf(badge, sizeof(badge), "--d");
            } else if (diff < 0) {
                std::snprintf(badge, sizeof(badge), "Pasada");
            } else if (diff == 0) {
                std::snprintf(badge, sizeof(badge), "¡HOY!");
            } else if (diff == 1) {
                std::snprintf(badge, sizeof(badge), "Mañana");
            } else {
                std::snprintf(badge, sizeof(badge), "%dd", diff);
            }

            FontStyle bstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;
            int badge_w = c.measure_text_width(badge, bstyle);
            int dl_max_w = std::max(40, (6 + row_w - 6) - 21 - badge_w - 6);
            c.draw_text_wrapped(21, y + 1, dl_max_w, 1, 16, d.title,
                                FontStyle::QUOTE, false, Canvas1Bit::BLACK);
            c.draw_text_right(6 + row_w - 6, y + 2, badge, bstyle, Canvas1Bit::BLACK);
        } else {
            c.draw_text(21, y + 1, "← Volver", FontStyle::QUOTE, Canvas1Bit::BLACK);
        }
        y += 20;
    }

    draw_scrollbar(c, 242, 18, 80, total_rows, visible, start);

    if (sel == n_dls) {
        draw_dock_bar(c, "1x", "Siguiente", "L", "Volver");
    } else {
        draw_dock_bar(c, "1x", "Siguiente", "2x", "Volver");
    }
}

void render_stats(const AppController& app, Canvas1Bit& c) {
    const auto& st = app.state();
    const auto& stats = app.stats();

    char streak[20];
    std::snprintf(streak, sizeof(streak), "Racha %dd", app.effective_streak_days());
    draw_top_bar(c, "ESTADÍSTICAS", streak, app.last_sensors());

    // Left column (x=4..75): HOY & TOTAL cards with generous vertical padding (zero border collision)
    c.draw_round_rect(4, 18, 72, 40, 2, Canvas1Bit::BLACK);
    c.draw_text(9, 20, "HOY", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
    if (app.today_abandoned() > 0) {
        char ab[12];
        std::snprintf(ab, sizeof(ab), "x%d", app.today_abandoned());
        c.draw_text_right(71, 20, ab, FontStyle::UI, Canvas1Bit::BLACK);
    }
    char today_buf[24];
    std::snprintf(today_buf, sizeof(today_buf), "%d (%dm)", app.today_sessions(), app.today_minutes());
    c.draw_text(9, 36, today_buf, FontStyle::UI_BOLD, Canvas1Bit::BLACK);

    c.draw_round_rect(4, 61, 72, 40, 2, Canvas1Bit::BLACK);
    c.draw_text(9, 63, "TOTAL", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
    char tot_buf[24];
    float hrs = static_cast<float>(stats.total_minutes) / 60.0f;
    std::snprintf(tot_buf, sizeof(tot_buf), "%d (%.1fh)", stats.total_sessions, hrs);
    c.draw_text(9, 79, tot_buf, FontStyle::UI_BOLD, Canvas1Bit::BLACK);

    // Middle column (x=79..158): "Meta X" cleanly ABOVE chart area + 7-day bars (zero overlap!)
    int bars[7] = {0, 0, 0, 0, 0, 0, 0};
    int max_val = std::max(app.config().daily_goal_sessions, 4);
    for (const auto& h : stats.history) {
        int ago = app.days_ago(h.day_key);
        if (ago >= 0 && ago < 7 && h.weekday >= 0 && h.weekday < 7) {
            bars[h.weekday] = h.sessions;
            if (bars[h.weekday] > max_val) max_val = bars[h.weekday];
        }
    }

    char gbuf[16];
    std::snprintf(gbuf, sizeof(gbuf), "Meta %d", app.config().daily_goal_sessions);
    c.draw_text_centered(119, 16, gbuf, FontStyle::UI, Canvas1Bit::BLACK);

    const int chart_x = 80;
    const int chart_y = 31;
    const int chart_h = 54;
    const int chart_w = 78;
    c.draw_hline(chart_x, chart_y + chart_h, chart_w, Canvas1Bit::BLACK);

    int goal_h = (app.config().daily_goal_sessions * (chart_h - 4)) / max_val;
    int goal_y = chart_y + chart_h - goal_h;
    c.draw_dashed_hline(chart_x, goal_y, chart_w, 2, 5, Canvas1Bit::BLACK);

    static const char* DAYS[7] = {"L", "M", "X", "J", "V", "S", "D"};
    for (int d = 0; d < 7; ++d) {
        int bx = chart_x + 2 + d * 11;
        int bh = (bars[d] * (chart_h - 4)) / max_val;
        if (bh > 0) c.fill_rect(bx, chart_y + chart_h - bh, 8, bh, Canvas1Bit::BLACK);
        else        c.draw_hline(bx, chart_y + chart_h - 1, 8, Canvas1Bit::BLACK);

        bool is_today = (d == app.last_datetime().weekday);
        if (is_today) {
            c.fill_rect(bx - 1, chart_y + chart_h + 2, 10, 13, Canvas1Bit::BLACK);
            c.draw_text_centered(bx + 4, chart_y + chart_h + 1, DAYS[d], FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        } else {
            c.draw_text_centered(bx + 4, chart_y + chart_h + 2, DAYS[d], FontStyle::UI, Canvas1Bit::BLACK);
        }
    }

    // Right column (x=162..246): Compact Bonsai sprite + 9x8 hearts + species & XP/700 bar
    c.draw_round_rect(162, 18, 84, 83, 2, Canvas1Bit::BLACK);
    PixelArt::draw_bonsai_stage(c, 166, 20, app.bonsai_stage(), 2, Canvas1Bit::BLACK);

    // 3 vertical 9x8 vitality hearts beside the Bonsai
    for (int i = 0; i < 3; ++i) {
        PixelArt::draw_heart(c, 224, 24 + i * 14, i < stats.bonsai_vitality, Canvas1Bit::BLACK);
    }

    // Species left + XP/700 right
    char sp_lbl[16];
    if (stats.bonsai_completed_trees > 0) {
        std::snprintf(sp_lbl, sizeof(sp_lbl), "%s·x%d",
                      bonsai_species_name(stats.bonsai_species), stats.bonsai_completed_trees);
    } else {
        std::snprintf(sp_lbl, sizeof(sp_lbl), "%s", bonsai_species_name(stats.bonsai_species));
    }
    char xp_lbl[16];
    if (stats.bonsai_xp >= 700) {
        std::snprintf(xp_lbl, sizeof(xp_lbl), "700+");
    } else {
        std::snprintf(xp_lbl, sizeof(xp_lbl), "%d/700", stats.bonsai_xp);
    }
    c.draw_text(166, 71, sp_lbl, FontStyle::UI, Canvas1Bit::BLACK);
    c.draw_text_right(242, 71, xp_lbl, FontStyle::UI_BOLD, Canvas1Bit::BLACK);

    float xp_ratio = std::min(1.0f, static_cast<float>(stats.bonsai_xp) / 700.0f);
    c.draw_progress_bar(166, 87, 76, 8, xp_ratio, Canvas1Bit::BLACK);

    // Bottom bar (y=103..122): confirm replant / selectable [← Volver] [Replantar] / [1x/L] Volver
    if (st.stats_confirm_replant) {
        c.fill_rect(0, 103, W, 19, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 105, "¿Replantar? [1x] No · [L] Sí",
                             FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else if (app.can_replant_bonsai()) {
        c.draw_hline(0, 103, W, Canvas1Bit::BLACK);
        int sel = (st.stats_action_idx == 1) ? 1 : 0;
        const char* opts[2] = {"← Volver", "Replantar"};
        int ox = 6;
        for (int i = 0; i < 2; ++i) {
            bool is_sel = (i == sel);
            FontStyle fstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;
            int pw = c.measure_text_width(opts[i], fstyle) + 12;
            if (is_sel) {
                c.fill_round_rect(ox, 105, pw, 15, 2, Canvas1Bit::BLACK);
                c.draw_text_centered(ox + pw / 2, 105, opts[i], FontStyle::UI_BOLD, Canvas1Bit::WHITE);
            } else {
                c.draw_round_rect(ox, 105, pw, 15, 2, Canvas1Bit::BLACK);
                c.draw_text_centered(ox + pw / 2, 105, opts[i], FontStyle::UI, Canvas1Bit::BLACK);
            }
            ox += pw + 6;
        }
        c.draw_text_right(W - 6, 105, "1x/L", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
    } else {
        draw_dock_bar(c, "1x/L", "Volver", nullptr, "");
    }
}

void render_web_config(const AppController& app, Canvas1Bit& c) {
    const auto& st = app.state();
    const auto& net = app.network_info();

    const char* mode_tag = st.web_connecting ? "Wi-Fi" : (net.active ? (net.ap_mode ? "AP" : "LAN") : "");
    draw_top_bar(c, "PORTAL WEB", mode_tag, app.last_sensors(), "", 20);
    c.draw_wifi_icon(6, 4, Canvas1Bit::BLACK);

    // State 1: Pre-render connecting card while Wi-Fi / AP starts
    if (st.web_connecting) {
        c.draw_round_rect(12, 22, W - 24, 74, 3, Canvas1Bit::BLACK);
        PixelArt::draw_sync_icon(c, 22, 39, 0, 2, Canvas1Bit::BLACK);
        draw_dashed_vline(c, 70, 30, 58, 2, 5);
        c.draw_text(78, 34, "CONECTANDO WI-FI...", FontStyle::QUOTE, Canvas1Bit::BLACK);
        std::string sub = app.config().wifi_ssid.empty()
            ? "Iniciando punto de acceso..."
            : Canvas1Bit::utf8_truncate_chars(app.config().wifi_ssid, 22);
        c.draw_text(78, 57, sub, FontStyle::UI, Canvas1Bit::BLACK);
        c.draw_hline(0, 103, W, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 105, "Un momento...", FontStyle::UI, Canvas1Bit::BLACK);
        return;
    }

    // State 2: Low battery refused Wi-Fi
    if (!net.active) {
        c.draw_round_rect(12, 22, W - 24, 74, 3, Canvas1Bit::BLACK);
        c.fill_rect(12, 22, W - 24, 20, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 24, "BATERÍA BAJA", FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        c.draw_text_centered(W / 2, 48, "Conecta USB-C para abrir", FontStyle::QUOTE, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 67, "el Portal Web.", FontStyle::QUOTE, Canvas1Bit::BLACK);
        draw_dock_bar(c, "1x/L", "Volver", nullptr, "");
        return;
    }

    // State 3: Active Web Portal with high-contrast QR (V2 @ scale 3 = 75x75px, V3 @ scale 2 = 58x58px)
    const bool has_ap_pw = (net.ap_mode && !net.ap_password.empty());
    const bool wifi_qr = has_ap_pw && st.web_qr_wifi_mode;
    const bool sta_local_qr = (!net.ap_mode) && st.web_qr_wifi_mode;

    std::string ip_url = !net.url.empty()
        ? net.url
        : (!net.ip.empty() ? ("http://" + net.ip) : "http://focuspaper.local");
    std::string local_url = "http://focuspaper.local";
    std::string shown_url = net.ap_mode
        ? (net.url.empty() ? "http://192.168.4.1" : net.url)
        : (sta_local_qr ? local_url : ip_url);

    std::string qr_payload = wifi_qr
        ? ("WIFI:T:WPA;S:" + net.ssid + ";P:" + net.ap_password + ";;")
        : shown_url;

    // Left info card (x=4..147, y=19..100) leaves clean white >=13px quiet zone on right (148..250)
    c.draw_round_rect(4, 19, 144, 82, 2, Canvas1Bit::BLACK);
    char tbuf[28];
    std::snprintf(tbuf, sizeof(tbuf), "Auto-apagado: %dm", app.config().web_timeout_min);

    if (wifi_qr) {
        c.draw_text(9, 21, "1. Conecta al Wi-Fi:", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
        c.draw_text_wrapped(9, 36, 134, 1, 12, "Red: " + net.ssid,
                            FontStyle::UI, false, Canvas1Bit::BLACK);
        c.draw_text(9, 50, "Clave:", FontStyle::UI, Canvas1Bit::BLACK);
        c.draw_text_wrapped(9, 62, 134, 1, 16, net.ap_password,
                            FontStyle::QUOTE, false, Canvas1Bit::BLACK);
        c.draw_text(9, 84, tbuf, FontStyle::UI, Canvas1Bit::BLACK);
    } else if (net.ap_mode) {
        c.draw_text(9, 21, "2. Abre el Portal:", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
        c.draw_text_wrapped(9, 37, 134, 1, 16, strip_http_prefix(shown_url),
                            FontStyle::QUOTE, false, Canvas1Bit::BLACK);
        if (!net.ssid.empty()) {
            c.draw_text_wrapped(9, 60, 134, 1, 12, "Red: " + net.ssid,
                                FontStyle::UI, false, Canvas1Bit::BLACK);
        }
        c.draw_text(9, 84, tbuf, FontStyle::UI, Canvas1Bit::BLACK);
    } else {
        c.draw_text(9, 21, sta_local_qr ? "Portal (.local):" : "Portal Web (IP):",
                    FontStyle::UI_BOLD, Canvas1Bit::BLACK);
        c.draw_text_wrapped(9, 36, 134, 1, 16, strip_http_prefix(shown_url),
                            FontStyle::QUOTE, false, Canvas1Bit::BLACK);
        if (!net.portal_pin.empty()) {
            c.fill_round_rect(9, 55, 134, 20, 2, Canvas1Bit::BLACK);
            c.draw_text_centered(76, 56, "PIN: " + net.portal_pin,
                                 FontStyle::QUOTE, Canvas1Bit::WHITE);
        } else if (sta_local_qr && !net.ip.empty()) {
            c.draw_text_wrapped(9, 61, 134, 1, 12, "IP: " + net.ip,
                                FontStyle::UI, false, Canvas1Bit::BLACK);
        } else {
            c.draw_text(9, 61, "o focuspaper.local", FontStyle::UI, Canvas1Bit::BLACK);
        }
        c.draw_text(9, 84, tbuf, FontStyle::UI, Canvas1Bit::BLACK);
    }

    // Left-only dock below card (x=4..148) so the right QR area keeps a pure ISO quiet zone!
    const char* toggle_lbl = nullptr;
    if (net.ap_mode) {
        if (has_ap_pw) toggle_lbl = wifi_qr ? "Portal" : "Wi-Fi";
    } else {
        toggle_lbl = sta_local_qr ? "IP" : ".local";
    }
    if (toggle_lbl) {
        draw_key_chip(c, 4, 105, "1x", toggle_lbl);
    }
    int close_w = measure_key_chip(c, "L", "Cerrar");
    draw_key_chip(c, 148 - close_w, 105, "L", "Cerrar");

    // Render QR in pure white right area (x=148..250, y=16..122):
    // V2 (25x25) @ scale=3 => 75x75px (13-14px L/R quiet zone, 15-16px T/B quiet zone > 12px ISO!)
    // V3 (29x29) @ scale=2 => 58x58px (22px L/R quiet zone, 24px T/B quiet zone > 8px ISO!)
    TinyQR::Matrix qr;
    if (TinyQR::encode(qr_payload, qr)) {
        const int scale = (qr.size <= 25) ? 3 : 2;
        const int qpix = qr.size * scale;
        const int qx = 148 + std::max(0, (W - 148 - qpix) / 2);
        const int qy = 16 + std::max(0, (DisplaySpec::HEIGHT - 16 - qpix) / 2);
        for (int y = 0; y < qr.size; ++y) {
            for (int x = 0; x < qr.size; ++x) {
                if (qr.get(x, y)) {
                    c.fill_rect(qx + x * scale, qy + y * scale, scale, scale, Canvas1Bit::BLACK);
                }
            }
        }
    } else {
        c.draw_round_rect(162, 34, 78, 68, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(201, 52, "QR no", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
        c.draw_text_centered(201, 66, "disponible", FontStyle::UI, Canvas1Bit::BLACK);
    }
}

void render_hibernate(const AppController& app, Canvas1Bit& c) {
    char right_hdr[20];
    std::snprintf(right_hdr, sizeof(right_hdr), "Racha %dd", app.effective_streak_days());
    draw_top_bar(c, "JORNADA CERRADA", right_hdr, app.last_sensors());

    // Left: peaceful 48x48 Bonsai + 9x8 vitality hearts
    c.draw_round_rect(8, 20, 64, 62, 3, Canvas1Bit::BLACK);
    PixelArt::draw_bonsai_stage(c, 16, 27, app.bonsai_stage(), 2, Canvas1Bit::BLACK);
    for (int i = 0; i < 3; ++i) {
        PixelArt::draw_heart(c, 22 + i * 13, 87, i < app.stats().bonsai_vitality, Canvas1Bit::BLACK);
    }

    // Right: today's summary + right-aligned countdown badge (NEVER truncated!) + next pending task
    int today_s = app.today_sessions();
    int today_m = app.today_minutes();
    char sum_buf[36];
    if (today_s > 0) {
        if (today_m >= 60) {
            std::snprintf(sum_buf, sizeof(sum_buf), "Hoy: %d ses · %dh %02dm",
                          today_s, today_m / 60, today_m % 60);
        } else {
            std::snprintf(sum_buf, sizeof(sum_buf), "Hoy: %d ses · %d min", today_s, today_m);
        }
    } else {
        std::snprintf(sum_buf, sizeof(sum_buf), "Descansa. Mañana más.");
    }
    c.draw_text(82, 21, sum_buf, FontStyle::QUOTE, Canvas1Bit::BLACK);

    int dleft = -1;
    const DeadlineItem* dl = app.nearest_deadline(dleft);
    if (dl) {
        char badge[18];
        if (app.last_datetime().year < 2020) {
            std::snprintf(badge, sizeof(badge), "· --d");
        } else if (dleft == 0) {
            std::snprintf(badge, sizeof(badge), "· ¡HOY!");
        } else if (dleft == 1) {
            std::snprintf(badge, sizeof(badge), "· Mañana");
        } else {
            std::snprintf(badge, sizeof(badge), "· %dd", dleft);
        }
        int badge_w = c.measure_text_width(badge, FontStyle::UI_BOLD);
        c.draw_text_right(W - 6, 42, badge, FontStyle::UI_BOLD, Canvas1Bit::BLACK);

        int title_max_w = std::max(40, (W - 6) - 82 - badge_w - 4);
        std::string prefix_title = "Próx: " + dl->title;
        c.draw_text_wrapped(82, 42, title_max_w, 1, 12, prefix_title,
                            FontStyle::UI, false, Canvas1Bit::BLACK);
    } else {
        char b_buf[36];
        std::snprintf(b_buf, sizeof(b_buf), "Bonsái: %s · %d XP",
                      app.bonsai_stage_name(), app.stats().bonsai_xp);
        c.draw_text(82, 42, b_buf, FontStyle::UI, Canvas1Bit::BLACK);
    }

    const TaskItem* next_pending = nullptr;
    for (const auto& item : app.tasks()) {
        if (!item.done) { next_pending = &item; break; }
    }
    if (next_pending) {
        std::string tomorrow_lbl = "Mañana: " + format_task_label(*next_pending);
        c.draw_text_wrapped(82, 59, W - 88, 2, 13, tomorrow_lbl, FontStyle::UI, false, Canvas1Bit::BLACK);
    } else {
        c.draw_text(82, 60, "Sin tareas pendientes", FontStyle::UI, Canvas1Bit::BLACK);
    }

    const auto& sens = app.last_sensors();
    int bat_shown = sens.display_battery_pct();
    if (bat_shown <= 15 && !sens.usb_powered) {
        c.draw_hline(0, 102, W, Canvas1Bit::BLACK);
        char low_buf[40];
        std::snprintf(low_buf, sizeof(low_buf), "BATERÍA BAJA (%d%%) · USB-C", bat_shown);
        c.fill_round_rect(6, 104, W - 12, 16, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 105, low_buf, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else {
        draw_dock_bar(c, "1x", "Inicio", "L", "Estudiar");
    }
}

void render_sync_overlay(const AppController& app, Canvas1Bit& c) {
    SyncStage st = app.sync_stage();
    const char* hdr = "SINCRONIZANDO";
    const char* title = "Conectando Wi-Fi...";
    std::string subtitle;
    const char* footer = "Paso 1/3 · Wi-Fi";
    int frame = 0;
    int pct = 25;
    bool is_error = false;
    bool is_done = false;

    if (st == SyncStage::WIFI) {
        hdr = "SINCRONIZANDO";
        title = "Conectando Wi-Fi...";
        subtitle = app.config().wifi_ssid.empty()
            ? "Sin red Wi-Fi"
            : Canvas1Bit::utf8_truncate_chars(app.config().wifi_ssid, 22);
        footer = "Paso 1/3 · Wi-Fi";
        frame = 0;
        pct = 25;
    } else if (st == SyncStage::NTP) {
        hdr = "SINCRONIZANDO";
        title = "Ajustando reloj...";
        subtitle = "Sincronizando hora NTP";
        footer = "Paso 2/3 · Hora";
        frame = 1;
        pct = 55;
    } else if (st == SyncStage::FETCHING) {
        hdr = "SINCRONIZANDO";
        title = "Bajando datos...";
        subtitle = "Calendario + Google Tasks";
        footer = "Paso 3/3 · Nube";
        frame = 2;
        pct = 80;
    } else if (st == SyncStage::DONE_OK) {
        hdr = "SINCRONIZADO";
        title = "¡Todo actualizado!";
        int pending_tasks = 0;
        for (const auto& t : app.tasks()) {
            if (!t.done) pending_tasks++;
        }
        char sub_buf[48];
        std::snprintf(sub_buf, sizeof(sub_buf), "%u entregas · %d tareas",
                      static_cast<unsigned>(app.deadlines().size()), pending_tasks);
        subtitle = sub_buf;
        static char ok_foot[32];
        if (app.last_datetime().year >= 2020) {
            std::snprintf(ok_foot, sizeof(ok_foot), "Actualizado %02d:%02d",
                          app.last_datetime().hour, app.last_datetime().minute);
            footer = ok_foot;
        } else {
            footer = "Listo";
        }
        frame = 3;
        pct = 100;
        is_done = true;
    } else {
        hdr = "ERROR SYNC";
        title = app.last_sync_error().empty() ? "No se pudo sincronizar" : app.last_sync_error().c_str();
        subtitle = "Revisa Wi-Fi o URLs";
        footer = "Ajustes > Sincronizar";
        frame = 4;
        pct = 0;
        is_error = true;
        is_done = true;
    }

    draw_top_bar(c, hdr, "", app.last_sensors());

    const int card_h = is_done ? 80 : 94;
    c.draw_round_rect(6, 20, W - 12, card_h, 3, Canvas1Bit::BLACK);
    PixelArt::draw_sync_icon(c, 16, 20 + (card_h - 40) / 2, frame, 2, Canvas1Bit::BLACK);
    draw_dashed_vline(c, 64, 28, card_h - 16, 2, 5);

    c.draw_text_wrapped(72, 24, 166, 1, 16, title, FontStyle::QUOTE, false, Canvas1Bit::BLACK);
    c.draw_text_wrapped(72, 43, 166, 1, 12, subtitle, FontStyle::UI, false, Canvas1Bit::BLACK);

    // Progress bar
    const int bx = 72;
    const int by = 60;
    const int bw = 162;
    const int bh = 10;
    c.draw_round_rect(bx, by, bw, bh, 2, Canvas1Bit::BLACK);
    if (is_error) {
        c.draw_dashed_hline(bx + 4, by + bh / 2, bw - 8, 2, 5, Canvas1Bit::BLACK);
    } else if (pct > 0) {
        int fw = ((bw - 4) * pct) / 100;
        if (fw > 0) c.fill_round_rect(bx + 2, by + 2, fw, bh - 4, 1, Canvas1Bit::BLACK);
    }

    c.draw_text(72, 76, footer, FontStyle::UI, Canvas1Bit::BLACK);

    if (is_done) {
        draw_dock_bar(c, "1x", "Continuar", nullptr, "");
    }
}

} // namespace

namespace UiRenderer {

void render(const AppController& app, Canvas1Bit& canvas) {
    canvas.clear(Canvas1Bit::WHITE);
    if (app.sync_stage() != SyncStage::NONE) {
        render_sync_overlay(app, canvas);
        return;
    }
    switch (app.state().screen) {
        case ScreenMode::IDLE:            render_idle(app, canvas); break;
        case ScreenMode::MENU:            render_menu(app, canvas); break;
        case ScreenMode::POMODORO_FOCUS:  render_focus(app, canvas, false); break;
        case ScreenMode::POMODORO_PAUSED: render_focus(app, canvas, true); break;
        case ScreenMode::CONFIRM_ABANDON: render_confirm_abandon(app, canvas); break;
        case ScreenMode::WARMUP_DONE:     render_warmup_done(app, canvas); break;
        case ScreenMode::POMODORO_BREAK:  render_break(app, canvas); break;
        case ScreenMode::ZEN_BREAK:       render_zen_break(app, canvas); break;
        case ScreenMode::BONSAI_VIEW:     render_bonsai_view(app, canvas); break;
        case ScreenMode::FLOWTIME_FOCUS:  render_flowtime(app, canvas, false); break;
        case ScreenMode::FLOWTIME_PAUSED: render_flowtime(app, canvas, true); break;
        case ScreenMode::TASKS:           render_tasks(app, canvas); break;
        case ScreenMode::POMODORO_EDIT:   render_pomodoro_edit(app, canvas); break;
        case ScreenMode::DEADLINES:       render_deadlines(app, canvas); break;
        case ScreenMode::STATS:           render_stats(app, canvas); break;
        case ScreenMode::WEB_CONFIG:      render_web_config(app, canvas); break;
        case ScreenMode::HIBERNATE:       render_hibernate(app, canvas); break;
    }
}

} // namespace UiRenderer
