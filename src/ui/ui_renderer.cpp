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

void draw_top_bar(Canvas1Bit& c, const std::string& left, const std::string& right_mid,
                  const SensorData& s, bool inverted) {
    if (inverted) {
        c.fill_rect(0, 0, W, 16, Canvas1Bit::BLACK);
    } else {
        c.draw_hline(0, 15, W, Canvas1Bit::BLACK);
    }
    bool fg = inverted ? Canvas1Bit::WHITE : Canvas1Bit::BLACK;
    FontStyle right_style = inverted ? FontStyle::UI_BOLD : FontStyle::UI;
    c.draw_text(6, 0, left, FontStyle::UI_BOLD, fg);

    int shown_pct = s.display_battery_pct();
    const int bat_x = 224; // 21px wide (224..244) -> 4 segmented bars
    c.draw_battery_icon(bat_x, 3, shown_pct, s.usb_powered, fg);

    char pct_buf[8];
    std::snprintf(pct_buf, sizeof(pct_buf), "%d%%", shown_pct);
    int left_end = 6 + c.measure_text_width(left, FontStyle::UI_BOLD);
    int pct_w = c.measure_text_width(pct_buf, right_style);
    int mid_w = right_mid.empty() ? 0 : c.measure_text_width(right_mid, right_style);

    int right_cursor = bat_x - 3;
    // Show exact % next to the 4-bar icon ONLY when below 100%
    if (shown_pct < 100) {
        int needed_for_both = pct_w + (mid_w > 0 ? (mid_w + 8) : 0);
        if (right_cursor - needed_for_both >= left_end + 5) {
            c.draw_text_right(right_cursor, 0, pct_buf, right_style, fg);
            right_cursor -= (pct_w + 8);
        }
    }
    if (!right_mid.empty() && right_cursor - mid_w >= left_end + 4) {
        c.draw_text_right(right_cursor, 0, right_mid, right_style, fg);
    }
}

// Paper-first selection primitives: double black border + 4px left bar, zero giant black fills
void draw_selectable_row(Canvas1Bit& c, int x, int y, int w, int h, bool selected) {
    if (selected) {
        c.fill_round_rect(x, y, w, h, 2, Canvas1Bit::WHITE);
        c.draw_round_rect(x, y, w, h, 2, Canvas1Bit::BLACK);
        c.draw_round_rect(x + 1, y + 1, w - 2, h - 2, 1, Canvas1Bit::BLACK);
        c.fill_rect(x, y + 1, 4, h - 2, Canvas1Bit::BLACK);
    } else {
        c.draw_round_rect(x, y, w, h, 2, Canvas1Bit::BLACK);
    }
}

void draw_selectable_card(Canvas1Bit& c, int x, int y, int w, int h, bool selected) {
    draw_selectable_row(c, x, y, w, h, selected);
}

void draw_dotted_vline(Canvas1Bit& c, int x, int y, int h, int step = 3) {
    for (int i = 0; i < h; i += step) c.set_pixel(x, y + i, Canvas1Bit::BLACK);
}

void draw_scrollbar(Canvas1Bit& c, int x, int y, int h, int total, int visible, int start_idx) {
    if (total <= visible || total <= 0) return;
    c.draw_rect(x, y, 4, h, Canvas1Bit::BLACK);
    int thumb_h = std::max(14, (h * visible) / total);
    int max_start = total - visible;
    int thumb_y = y + ((h - thumb_h) * start_idx) / std::max(1, max_start);
    c.fill_rect(x + 1, thumb_y, 2, thumb_h, Canvas1Bit::BLACK);
}

// Shown ONLY on screens with non-standard 1x / L actions (2x is always Back/Exit, never repeated)
void draw_special_dock(Canvas1Bit& c, const std::string& a1, const std::string& aL) {
    c.draw_hline(0, 104, W, Canvas1Bit::BLACK);
    auto chip_width = [&](const char* key, const std::string& label) {
        return c.measure_text_width(key, FontStyle::UI_BOLD) + 6 + 5 + c.measure_text_width(label, FontStyle::UI);
    };
    auto draw_chip = [&](int x, const char* key, const std::string& label) {
        int kw = c.measure_text_width(key, FontStyle::UI_BOLD) + 6;
        c.fill_round_rect(x, 106, kw, 14, 2, Canvas1Bit::BLACK);
        c.draw_text(x + 3, 105, key, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        c.draw_text(x + kw + 5, 105, label, FontStyle::UI, Canvas1Bit::BLACK);
    };
    if (!a1.empty() && aL.empty()) {
        draw_chip((W - chip_width("1x", a1)) / 2, "1x", a1);
    } else if (a1.empty() && !aL.empty()) {
        draw_chip((W - chip_width("L", aL)) / 2, "L", aL);
    } else {
        if (!a1.empty()) draw_chip(8, "1x", a1);
        if (!aL.empty()) draw_chip(W - 8 - chip_width("L", aL), "L", aL);
    }
}

void render_idle(const AppController& app, Canvas1Bit& c) {
    const auto& prof = app.config().current_profile();
    int today_s = app.today_sessions();
    int streak = app.effective_streak_days();
    bool zero_today = (today_s == 0);

    // Top bar: urgency & progress (inverted black when 0 sessions today)
    int days_left = -1;
    const DeadlineItem* dl = app.nearest_deadline(days_left);
    char left_hdr[44];
    if (zero_today && app.streak_broken()) {
        std::snprintf(left_hdr, sizeof(left_hdr), "RACHA ROTA · 0 min hoy");
    } else if (dl) {
        std::string stitle = Canvas1Bit::utf8_truncate_chars(dl->title, 14);
        bool time_ok = (app.last_datetime().year >= 2020);
        if (!time_ok) {
            std::snprintf(left_hdr, sizeof(left_hdr), "%s · --d", stitle.c_str());
        } else if (days_left == 0) {
            std::snprintf(left_hdr, sizeof(left_hdr), "%s · ¡HOY!", stitle.c_str());
        } else if (days_left == 1) {
            std::snprintf(left_hdr, sizeof(left_hdr), "%s · Mañana", stitle.c_str());
        } else {
            std::snprintf(left_hdr, sizeof(left_hdr), "%s · %dd", stitle.c_str(), days_left);
        }
    } else if (zero_today) {
        std::snprintf(left_hdr, sizeof(left_hdr), "SIN EMPEZAR HOY");
    } else {
        std::snprintf(left_hdr, sizeof(left_hdr), "Racha %dd · %d min hoy", streak, app.today_minutes());
    }

    char right_hdr[16];
    std::snprintf(right_hdr, sizeof(right_hdr), "%d/%d", today_s, app.config().daily_goal_sessions);
    draw_top_bar(c, left_hdr, right_hdr, app.last_sensors(), zero_today);

    // Full open paper canvas (y=18..102) — no bottom dock clutter!
    const auto& q = app.active_quote();
    std::string quoted = "“" + q.text + "”";
    int est_w = c.measure_text_width(quoted, FontStyle::QUOTE);
    int approx_lines = std::max(1, std::min(4, (est_w + 225) / 226));
    bool show_author = !q.author.empty() && q.author != "Realidad" && q.author != "Sin excusas";
    int block_h = approx_lines * 16 + (show_author ? 13 : 0);
    int qy = 22 + std::max(0, (74 - block_h) / 2);

    int drawn_lines = c.draw_text_wrapped(10, qy, W - 20, 4, 16, quoted, FontStyle::QUOTE, true, Canvas1Bit::BLACK);
    if (show_author) {
        int ay = std::min(88, qy + drawn_lines * 16 + 2);
        c.draw_text_right(W - 12, ay, "— " + q.author, FontStyle::UI, Canvas1Bit::BLACK);
    }

    // Actionable next-task bar at bottom (y=103..120), or low-battery warning if <=15%
    c.draw_dotted_hline(8, 101, W - 16, 4, Canvas1Bit::BLACK);
    const auto& sens = app.last_sensors();
    int bat_shown = sens.display_battery_pct();
    if (bat_shown <= 15 && !sens.usb_powered) {
        char low_buf[40];
        std::snprintf(low_buf, sizeof(low_buf), "BATERÍA BAJA (%d%%) · USB-C", bat_shown);
        c.fill_round_rect(8, 104, W - 16, 16, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 104, low_buf, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else {
        const TaskItem* t = app.active_task();
        char dur_tag[16];
        std::snprintf(dur_tag, sizeof(dur_tag), "%dm", prof.focus_min);
        int pill_w = c.measure_text_width(dur_tag, FontStyle::UI_BOLD) + 10;
        int pill_x = W - 8 - pill_w;
        int right_limit = pill_x - 6;
        c.draw_checkbox(10, 107, false, Canvas1Bit::BLACK);
        if (t && !t->done) {
            std::string pstr = format_task_progress(*t);
            if (!pstr.empty()) {
                int p_w = c.measure_text_width(pstr, FontStyle::UI);
                c.draw_text_right(right_limit, 104, pstr, FontStyle::UI, Canvas1Bit::BLACK);
                right_limit -= (p_w + 5);
            }
            int task_max_w = std::max(40, right_limit - 23);
            c.draw_text_wrapped(23, 104, task_max_w, 1, 12, format_task_label(*t), FontStyle::UI, false, Canvas1Bit::BLACK);
        } else {
            c.draw_text(23, 104, "Sesión libre de enfoque", FontStyle::UI, Canvas1Bit::BLACK);
        }
        c.fill_round_rect(pill_x, 105, pill_w, 14, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(pill_x + pill_w / 2, 104, dur_tag, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    }
}

void render_menu(const AppController& app, Canvas1Bit& c) {
    const bool secondary = app.state().menu_secondary;
    const int count = secondary ? 5 : 6;
    int sel = app.state().menu_idx;
    if (sel < 0) sel = 0;
    if (sel >= count) sel = count - 1;

    char cnt[12];
    std::snprintf(cnt, sizeof(cnt), "%d/%d", sel + 1, count);
    draw_top_bar(c, secondary ? "MÁS OPCIONES" : "MENÚ PRINCIPAL", cnt, app.last_sensors(), false);

    const auto& prof = app.config().current_profile();
    char b_pomo[16], b_tasks[16], b_dl[16], b_bonsai[16], b_stats[16];
    std::snprintf(b_pomo, sizeof(b_pomo), "%d/%d", prof.focus_min, prof.short_break_min);
    int done_t = 0;
    for (const auto& t : app.tasks()) if (t.done) done_t++;
    std::snprintf(b_tasks, sizeof(b_tasks), "%d/%zu", done_t, app.tasks().size());
    int dleft = -1;
    app.nearest_deadline(dleft);
    bool time_ok = (app.last_datetime().year >= 2020);
    if (time_ok && dleft >= 0) std::snprintf(b_dl, sizeof(b_dl), "%dd", dleft);
    else                       std::snprintf(b_dl, sizeof(b_dl), "%zu", app.deadlines().size());
    if (app.stats().bonsai_completed_trees > 0) {
        std::snprintf(b_bonsai, sizeof(b_bonsai), "Nv.%d·x%d",
                      app.bonsai_stage() + 1, app.stats().bonsai_completed_trees);
    } else {
        std::snprintf(b_bonsai, sizeof(b_bonsai), "Nv.%d", app.bonsai_stage() + 1);
    }
    std::snprintf(b_stats, sizeof(b_stats), "R:%dd", app.effective_streak_days());

    struct MenuRow { const char* label; const char* badge; };
    MenuRow primary_rows[6] = {
        {"Pomodoro",       b_pomo},
        {"Warmup 5m",      "5m!"},
        {"Flowtime",       "00+"},
        {"Tareas",         b_tasks},
        {"Fin de jornada", "Zzz"},
        {"Más opciones >", "5"}
    };
    MenuRow secondary_rows[5] = {
        {"Entregas",         b_dl},
        {"Bonsái",           b_bonsai},
        {"Estadísticas",     b_stats},
        {"Ajustar Pomodoro", b_pomo},
        {"Portal Web",       "QR"}
    };
    const MenuRow* rows = secondary ? secondary_rows : primary_rows;

    // 5 visible rows using full height (standard 1x/L/2x -> no bottom dock needed!)
    const int visible = 5;
    int start = 0;
    if (sel >= visible) start = sel - visible + 1;
    int row_w = (count > visible) ? 232 : (W - 12);

    int y = 20;
    for (int i = start; i < count && i < start + visible; ++i) {
        bool is_sel = (i == sel);
        draw_selectable_row(c, 6, y, row_w, 18, is_sel);

        FontStyle rstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;
        c.draw_text(14, y + 1, rows[i].label, rstyle, Canvas1Bit::BLACK);
        c.draw_text_right(6 + row_w - 6, y + 1, rows[i].badge, rstyle, Canvas1Bit::BLACK);
        y += 20;
    }

    draw_scrollbar(c, 242, 20, 98, count, visible, start);
}

void draw_posture_card(Canvas1Bit& c, int y, int h, int tip_idx) {
    struct PostureTip { const char* title; const char* body; };
    static const PostureTip TIPS[4] = {
        {"SUELTA HOMBROS",   "Baja los hombros, separa los dientes y respira."},
        {"RELAJA MANDÍBULA", "Despega los dientes, lengua suave, cara relajada."},
        {"REVISA POSTURA",   "Espalda recta, cuello largo y hombros abajo."},
        {"BAJA HOMBROS",     "Aléjalos de las orejas. Suelta la mandíbula."}
    };
    const auto& tip = TIPS[tip_idx & 3];
    // White card with double black border: far sharper & lower ghosting on 2.13" e-Paper than inverted fill
    c.fill_round_rect(108, y, 136, h, 2, Canvas1Bit::WHITE);
    c.draw_round_rect(108, y, 136, h, 2, Canvas1Bit::BLACK);
    c.draw_round_rect(109, y + 1, 134, h - 2, 1, Canvas1Bit::BLACK);
    c.draw_text(114, y + 2, tip.title, FontStyle::UI_BOLD, Canvas1Bit::BLACK);
    c.draw_hline(114, y + 15, 124, Canvas1Bit::BLACK);
    c.draw_text_wrapped(114, y + 17, 124, 3, 12, tip.body, FontStyle::UI, false, Canvas1Bit::BLACK);
}

void render_focus(const AppController& app, Canvas1Bit& c, bool paused) {
    const auto& st = app.state();
    const auto& prof = app.config().current_profile();

    char hdr[32];
    if (st.is_warmup) {
        std::snprintf(hdr, sizeof(hdr), "%s", paused ? "ARRANQUE · PAUSA" : "ARRANQUE 5 MIN");
    } else {
        std::snprintf(hdr, sizeof(hdr), "%s %d/%d",
                      paused ? "EN PAUSA" : "ENFOQUE",
                      st.current_cycle, prof.cycles_before_long);
    }
    char prof_tag[28];
    if (st.is_warmup) {
        std::snprintf(prof_tag, sizeof(prof_tag), "Sin excusas");
    } else {
        std::string pname = Canvas1Bit::utf8_truncate_chars(prof.name, 10);
        std::snprintf(prof_tag, sizeof(prof_tag), "%s %d/%d",
                      pname.c_str(), prof.focus_min, prof.short_break_min);
    }
    draw_top_bar(c, hdr, prof_tag, app.last_sensors(), !paused);

    int rem_min = (st.remaining_seconds + 59) / 60;
    if (rem_min < 0) rem_min = 0;
    char num_buf[8];
    std::snprintf(num_buf, sizeof(num_buf), "%02d", rem_min);

    if (rem_min >= 100) c.draw_big_string_centered(52, 23, num_buf, 20, 42, 4, 4, Canvas1Bit::BLACK);
    else                c.draw_big_string_centered(52, 23, num_buf, 24, 44, 5, 6, Canvas1Bit::BLACK);

    if (paused) {
        c.fill_round_rect(18, 72, 68, 15, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(52, 71, "|| PAUSA", FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else {
        c.draw_text_centered(52, 72, "minutos", FontStyle::UI, Canvas1Bit::BLACK);
        int total_c = st.is_warmup ? 1 : std::min(8, std::max(1, prof.cycles_before_long));
        int dots_w = total_c * 10 - 4;
        int dx = 52 - dots_w / 2;
        for (int i = 1; i <= total_c; ++i) {
            if (i <= st.current_cycle) c.fill_round_rect(dx, 88, 6, 6, 1, Canvas1Bit::BLACK);
            else                       c.draw_round_rect(dx, 88, 6, 6, 1, Canvas1Bit::BLACK);
            dx += 10;
        }
    }

    float elapsed_ratio = 0.0f;
    if (st.total_block_seconds > 0) {
        elapsed_ratio = 1.0f - (static_cast<float>(st.remaining_seconds) /
                                static_cast<float>(st.total_block_seconds));
    }
    c.draw_progress_bar(108, 22, 106, 11, elapsed_ratio, Canvas1Bit::BLACK);
    char pct_buf[8];
    std::snprintf(pct_buf, sizeof(pct_buf), "%d%%", static_cast<int>(elapsed_ratio * 100.0f + 0.5f));
    c.draw_text_right(244, 22, pct_buf, FontStyle::UI, Canvas1Bit::BLACK);

    if (st.posture_alert_active && !paused) {
        draw_posture_card(c, 39, 59, st.posture_tip_idx);
    } else {
        c.draw_round_rect(108, 39, 136, 59, 2, Canvas1Bit::BLACK);
        c.draw_text(114, 43, "TAREA ACTUAL", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
        const TaskItem* task = app.active_task();
        if (task) {
            std::string pstr = format_task_progress(*task);
            if (!pstr.empty()) {
                c.draw_text_right(238, 43, pstr, FontStyle::UI, Canvas1Bit::BLACK);
            }
            std::string lbl = format_task_label(*task);
            if (c.measure_text_width(lbl, FontStyle::QUOTE) <= 215) {
                c.draw_text_wrapped(114, 57, 124, 2, 16, lbl, FontStyle::QUOTE, false, Canvas1Bit::BLACK);
            } else {
                c.draw_text_wrapped(114, 57, 124, 3, 13, lbl, FontStyle::UI, false, Canvas1Bit::BLACK);
            }
        } else {
            c.draw_text(114, 60, "Sesión libre", FontStyle::QUOTE, Canvas1Bit::BLACK);
        }
    }

    if (paused) draw_special_dock(c, "Reanudar", "");
    else        draw_special_dock(c, "Pausar", "Tarea hecha");
}

void render_confirm_abandon(const AppController& app, Canvas1Bit& c) {
    int rem_min = (app.state().remaining_seconds + 59) / 60;
    if (rem_min < 1) rem_min = 1;
    char rem_tag[20];
    std::snprintf(rem_tag, sizeof(rem_tag), "Quedan %dm", rem_min);
    draw_top_bar(c, "¿TE RINDES YA?", rem_tag, app.last_sensors(), true);

    char msg[120];
    std::snprintf(msg, sizeof(msg),
                  "Solo faltan %d min para terminar. Si abandonas quedará registrado.",
                  rem_min);
    c.draw_text_wrapped(10, 24, W - 20, 3, 15, msg, FontStyle::QUOTE, true, Canvas1Bit::BLACK);

    char ab_buf[40];
    std::snprintf(ab_buf, sizeof(ab_buf), "Abandonos hoy: %d · Total: %d",
                  app.today_abandoned(), app.stats().total_abandoned);
    c.draw_round_rect(26, 77, W - 52, 18, 2, Canvas1Bit::BLACK);
    c.draw_text_centered(W / 2, 80, ab_buf, FontStyle::UI, Canvas1Bit::BLACK);

    draw_special_dock(c, "Seguir", "Rendirme");
}

void render_warmup_done(const AppController& app, Canvas1Bit& c) {
    const auto& p = app.config().current_profile();
    int ext_min = (p.focus_min > 5) ? (p.focus_min - 5) : p.focus_min;
    draw_top_bar(c, "¡PEREZA ROTA! +5m", "Buen inicio", app.last_sensors(), true);

    c.draw_text_centered(W / 2, 24, "Ya llevas 5 minutos enfocado.", FontStyle::QUOTE, Canvas1Bit::BLACK);
    c.draw_text_centered(W / 2, 43, "Lo más difícil ya está hecho.", FontStyle::UI, Canvas1Bit::BLACK);

    char cta[44];
    std::snprintf(cta, sizeof(cta), "Seguir +%d min (bloque completo)", ext_min);
    c.fill_round_rect(18, 64, W - 36, 24, 2, Canvas1Bit::BLACK);
    c.draw_text_centered(W / 2, 68, cta, FontStyle::UI_BOLD, Canvas1Bit::WHITE);

    char l_lbl[16];
    std::snprintf(l_lbl, sizeof(l_lbl), "Seguir +%dm", ext_min);
    draw_special_dock(c, "Flowtime", l_lbl);
}

void render_flowtime(const AppController& app, Canvas1Bit& c, bool paused) {
    const auto& st = app.state();
    int elapsed_min = st.flow_elapsed_seconds / 60;
    int sug_break = app.flowtime_suggested_break_min();

    char hdr[28];
    std::snprintf(hdr, sizeof(hdr), "%s", paused ? "FLOWTIME · PAUSA" : "MODO FLOWTIME");
    char today_tag[24];
    std::snprintf(today_tag, sizeof(today_tag), "Hoy %d/%d · %dm",
                  app.today_sessions(), app.config().daily_goal_sessions,
                  app.today_minutes() + elapsed_min);
    draw_top_bar(c, hdr, today_tag, app.last_sensors(), !paused);

    char num_buf[8];
    std::snprintf(num_buf, sizeof(num_buf), "%02d", elapsed_min);
    if (elapsed_min >= 100) c.draw_big_string_centered(52, 23, num_buf, 20, 42, 4, 4, Canvas1Bit::BLACK);
    else                    c.draw_big_string_centered(52, 23, num_buf, 24, 44, 5, 6, Canvas1Bit::BLACK);

    if (paused) {
        c.fill_round_rect(18, 72, 68, 15, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(52, 71, "|| PAUSA", FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else {
        c.draw_text_centered(52, 71, "min enfocado", FontStyle::UI, Canvas1Bit::BLACK);
        c.draw_round_rect(14, 85, 76, 14, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(52, 86, "Sin límite", FontStyle::UI, Canvas1Bit::BLACK);
    }

    draw_selectable_card(c, 108, 20, 136, 16, true);
    char sug_buf[32];
    std::snprintf(sug_buf, sizeof(sug_buf), "Desc. (1/5): %dm", sug_break);
    c.draw_text_centered(178, 20, sug_buf, FontStyle::UI_BOLD, Canvas1Bit::BLACK);

    if (st.posture_alert_active && !paused) {
        draw_posture_card(c, 41, 58, st.posture_tip_idx);
    } else {
        c.draw_round_rect(108, 41, 136, 58, 2, Canvas1Bit::BLACK);
        c.draw_text(114, 45, "TAREA ACTUAL", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
        const TaskItem* task = app.active_task();
        if (task) {
            std::string pstr = format_task_progress(*task);
            if (!pstr.empty()) {
                c.draw_text_right(238, 45, pstr, FontStyle::UI, Canvas1Bit::BLACK);
            }
            std::string lbl = format_task_label(*task);
            if (c.measure_text_width(lbl, FontStyle::QUOTE) <= 215) {
                c.draw_text_wrapped(114, 59, 124, 2, 16, lbl, FontStyle::QUOTE, false, Canvas1Bit::BLACK);
            } else {
                c.draw_text_wrapped(114, 59, 124, 3, 13, lbl, FontStyle::UI, false, Canvas1Bit::BLACK);
            }
        } else {
            c.draw_text(114, 62, "Flujo libre", FontStyle::QUOTE, Canvas1Bit::BLACK);
        }
    }

    draw_special_dock(c, paused ? "Reanudar" : "Pausar", "Ir a descanso");
}

void render_break(const AppController& app, Canvas1Bit& c) {
    const auto& st = app.state();
    int rem_min = (st.remaining_seconds + 59) / 60;
    if (rem_min < 0) rem_min = 0;

    char hdr[32];
    std::snprintf(hdr, sizeof(hdr), "%s · %d min",
                  st.is_long_break ? "DESC. LARGO" : "DESCANSO", rem_min);
    char right_hdr[20];
    std::snprintf(right_hdr, sizeof(right_hdr), "Hoy %d/%d",
                  app.today_sessions(), app.config().daily_goal_sessions);
    draw_top_bar(c, hdr, right_hdr, app.last_sensors(), false);

    std::string badge = st.just_completed_block ? "¡COMPLETADO!" : "RESPIRA";
    c.fill_round_rect(4, 21, 92, 16, 2, Canvas1Bit::BLACK);
    c.draw_text_centered(50, 21, badge, FontStyle::UI_BOLD, Canvas1Bit::WHITE);

    char num_buf[8];
    std::snprintf(num_buf, sizeof(num_buf), "%02d", rem_min);
    c.draw_big_string_centered(50, 43, num_buf, 16, 28, 4, 4, Canvas1Bit::BLACK);
    c.draw_text_centered(50, 72, "min descanso", FontStyle::UI, Canvas1Bit::BLACK);

    float elapsed_ratio = 0.0f;
    if (st.total_block_seconds > 0) {
        elapsed_ratio = 1.0f - (static_cast<float>(st.remaining_seconds) /
                                static_cast<float>(st.total_block_seconds));
    }
    c.draw_progress_bar(4, 88, 92, 10, elapsed_ratio, Canvas1Bit::BLACK);

    draw_dotted_vline(c, 99, 20, 80, 3);

    const auto& q = app.active_quote();
    std::string quoted = "“" + q.text + "”";
    int lines = c.draw_text_wrapped(104, 21, 140, 4, 15, quoted, FontStyle::QUOTE, false, Canvas1Bit::BLACK);
    if (!q.author.empty()) {
        int ay = std::min(88, 21 + lines * 15 + 2);
        c.draw_text_right(244, ay, "— " + q.author, FontStyle::UI, Canvas1Bit::BLACK);
    }
    draw_special_dock(c, "Pausa Zen", "Saltar");
}

void render_zen_break(const AppController& app, Canvas1Bit& c) {
    struct ZenStep { const char* title; const char* body; };
    static const ZenStep STEPS[3] = {
        {"Respiración 4-4-4",  "Inhala 4 s, mantén 4 s y exhala despacio 4 s."},
        {"Vista 20-20-20",     "Mira un punto lejano (6 m) durante 20 segundos."},
        {"Cuello y mandíbula", "Baja hombros, despega dientes y relaja la cara."}
    };

    const auto& st = app.state();
    int step = st.zen_step;
    if (step < 0) step = 0;
    if (step > 2) step = 2;

    char step_hdr[12];
    std::snprintf(step_hdr, sizeof(step_hdr), "%d/3", step + 1);
    draw_top_bar(c, "PAUSA ZEN", step_hdr, app.last_sensors(), false);

    // Calm white card with thin rounded frame
    c.draw_round_rect(12, 22, W - 24, 64, 3, Canvas1Bit::BLACK);
    c.draw_text_centered(W / 2, 30, STEPS[step].title, FontStyle::QUOTE, Canvas1Bit::BLACK);
    c.draw_hline(34, 49, W - 68, Canvas1Bit::BLACK);
    c.draw_text_wrapped(22, 54, W - 44, 2, 13, STEPS[step].body, FontStyle::UI, true, Canvas1Bit::BLACK);

    // 3 progress dots
    const int dx0 = W / 2 - 14;
    for (int i = 0; i < 3; ++i) {
        int dx = dx0 + i * 11;
        if (i <= step) c.fill_round_rect(dx, 92, 6, 6, 2, Canvas1Bit::BLACK);
        else           c.draw_round_rect(dx, 92, 6, 6, 2, Canvas1Bit::BLACK);
    }

    draw_special_dock(c, "Siguiente", step == 2 ? "Volver" : "Siguiente");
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
    draw_top_bar(c, title_hdr, right_hdr, app.last_sensors(), false);

    // Left: 48x48 pixel-art Bonsai + 3 vitality hearts below
    c.draw_round_rect(10, 21, 64, 62, 3, Canvas1Bit::BLACK);
    PixelArt::draw_bonsai_stage(c, 18, 28, app.bonsai_stage(), 2, Canvas1Bit::BLACK);

    int hx = 28;
    for (int i = 0; i < 3; ++i) {
        PixelArt::draw_heart(c, hx + i * 11, 88, i < stats.bonsai_vitality, Canvas1Bit::BLACK);
    }

    // Right: stage name, XP bar, species, study stats (100% passive companion)
    int floor_xp = 0, next_xp = 50;
    app.bonsai_stage_bounds(floor_xp, next_xp);
    c.draw_text(84, 21, app.bonsai_stage_name(), FontStyle::QUOTE, Canvas1Bit::BLACK);

    float ratio = 1.0f;
    char xp_buf[32];
    if (app.bonsai_stage() < 4 && next_xp > floor_xp) {
        ratio = static_cast<float>(stats.bonsai_xp - floor_xp) /
                static_cast<float>(next_xp - floor_xp);
        std::snprintf(xp_buf, sizeof(xp_buf), "%d / %d XP", stats.bonsai_xp, next_xp);
    } else {
        std::snprintf(xp_buf, sizeof(xp_buf), "%d XP · MÁX", stats.bonsai_xp);
    }
    c.draw_progress_bar(84, 41, 156, 11, ratio, Canvas1Bit::BLACK);
    c.draw_text(84, 55, xp_buf, FontStyle::UI, Canvas1Bit::BLACK);

    char sp_buf[32];
    std::snprintf(sp_buf, sizeof(sp_buf), "Especie: %s", bonsai_species_name(stats.bonsai_species));
    c.draw_text(84, 70, sp_buf, FontStyle::UI, Canvas1Bit::BLACK);

    char st_buf[36];
    std::snprintf(st_buf, sizeof(st_buf), "Sesiones: %d · Racha: %dd",
                  stats.total_sessions, app.effective_streak_days());
    c.draw_text(84, 84, st_buf, FontStyle::UI, Canvas1Bit::BLACK);

    if (stats.bonsai_xp >= 700) {
        draw_special_dock(c, "", "Nuevo Bonsái");
    }
}

void render_tasks(const AppController& app, Canvas1Bit& c) {
    const auto& tasks = app.tasks();
    int done_cnt = 0;
    for (const auto& t : tasks) if (t.done) done_cnt++;

    char cnt[16];
    std::snprintf(cnt, sizeof(cnt), "%d/%zu hechas", done_cnt, tasks.size());
    draw_top_bar(c, "TAREAS DE HOY", cnt, app.last_sensors(), false);

    // 4 visible rows + bottom dock ("L: Marcar hecha")
    if (tasks.empty()) {
        c.draw_text_centered(W / 2, 48, "Sin tareas todavía", FontStyle::QUOTE, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 70, "Añádelas desde el Portal Web Local", FontStyle::UI, Canvas1Bit::BLACK);
    } else {
        int sel = app.state().selected_task_idx;
        const int visible = 4;
        int start = 0;
        if (sel >= visible) start = sel - visible + 1;
        bool has_scroll = static_cast<int>(tasks.size()) > visible;
        int row_w = has_scroll ? 232 : (W - 12);

        int y = 20;
        for (int i = start; i < static_cast<int>(tasks.size()) && i < start + visible; ++i) {
            const auto& t = tasks[i];
            bool is_sel = (i == sel);
            draw_selectable_row(c, 6, y, row_w, 18, is_sel);
            FontStyle rstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;
            c.draw_checkbox(13, y + 4, t.done, Canvas1Bit::BLACK);
            std::string pstr = format_task_progress(t);
            int p_w = pstr.empty() ? 0 : c.measure_text_width(pstr, rstyle);
            int task_max_w = std::max(40, !pstr.empty() ? (row_w - 33 - p_w) : (row_w - 27));
            c.draw_text_wrapped(27, y + 1, task_max_w, 1, 11, format_task_label(t), rstyle, false, Canvas1Bit::BLACK);
            if (!pstr.empty()) {
                c.draw_text_right(6 + row_w - 6, y + 1, pstr, rstyle, Canvas1Bit::BLACK);
            }
            y += 20;
        }
        draw_scrollbar(c, 242, 20, 78, static_cast<int>(tasks.size()), visible, start);
        draw_special_dock(c, "", "Marcar hecha");
    }
}

void render_pomodoro_edit(const AppController& app, Canvas1Bit& c) {
    const auto& p = app.config().current_profile();
    int sel = app.state().edit_field_idx;

    char summary[24];
    std::snprintf(summary, sizeof(summary), "%d/%d/%d x%d",
                  p.focus_min, p.short_break_min, p.long_break_min, p.cycles_before_long);
    draw_top_bar(c, "AJUSTAR POMODORO", summary, app.last_sensors(), false);

    // Standard 1x (+value) / L (next/start) / 2x (exit) -> full height for spacious cards!
    bool prof_sel = (sel == 4);
    draw_selectable_row(c, 6, 21, W - 12, 18, prof_sel);
    char prof_line[56];
    std::string pname = Canvas1Bit::utf8_truncate_chars(p.name, 16);
    std::snprintf(prof_line, sizeof(prof_line), "%sPerfil: %s (%d/%zu)%s",
                  prof_sel ? "> " : "",
                  pname.c_str(),
                  app.config().active_profile_idx + 1,
                  app.config().profiles.size(),
                  prof_sel ? " <" : "");
    c.draw_text_centered(W / 2, 22, prof_line,
                         prof_sel ? FontStyle::UI_BOLD : FontStyle::UI, Canvas1Bit::BLACK);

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
            // Paper-first selected card: double black border + 14px black header strip + black digits
            c.fill_round_rect(cx, 44, cw, 72, 2, Canvas1Bit::WHITE);
            c.draw_round_rect(cx, 44, cw, 72, 2, Canvas1Bit::BLACK);
            c.draw_round_rect(cx + 1, 45, cw - 2, 70, 1, Canvas1Bit::BLACK);
            c.fill_rect(cx, 44, cw, 14, Canvas1Bit::BLACK);
            c.draw_text_centered(cx + cw / 2, 43, cards[i].title, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        } else {
            c.draw_round_rect(cx, 44, cw, 72, 2, Canvas1Bit::BLACK);
            c.draw_text_centered(cx + cw / 2, 46, cards[i].title, FontStyle::UI, Canvas1Bit::BLACK);
        }

        char vbuf[12];
        std::snprintf(vbuf, sizeof(vbuf), "%d", cards[i].val);
        if (cards[i].val >= 100) {
            c.draw_big_string_centered(cx + cw / 2, 68, vbuf, 11, 22, 3, 2, Canvas1Bit::BLACK);
        } else {
            c.draw_big_string_centered(cx + cw / 2, 66, vbuf, 13, 24, 3, 4, Canvas1Bit::BLACK);
        }
        c.draw_text_centered(cx + cw / 2, 98, cards[i].unit, FontStyle::UI, Canvas1Bit::BLACK);
    }
}

void render_deadlines(const AppController& app, Canvas1Bit& c) {
    const auto& dls = app.deadlines();
    draw_top_bar(c, "PRÓX. ENTREGAS", "3x:Sync", app.last_sensors(), false);

    // Standard 1x/L/2x -> full height (5 visible deadlines!)
    if (dls.empty()) {
        c.draw_text_centered(W / 2, 48, "Sin entregas configuradas", FontStyle::QUOTE, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 70, "Sincroniza tu Calendario de Apple en Web", FontStyle::UI, Canvas1Bit::BLACK);
    } else {
        int sel = app.state().selected_deadline_idx;
        const int visible = 5;
        int start = 0;
        if (sel >= visible) start = sel - visible + 1;
        bool has_scroll = static_cast<int>(dls.size()) > visible;
        int row_w = has_scroll ? 232 : (W - 12);

        int y = 20;
        for (int i = start; i < static_cast<int>(dls.size()) && i < start + visible; ++i) {
            const auto& d = dls[i];
            bool is_sel = (i == sel);
            draw_selectable_row(c, 6, y, row_w, 18, is_sel);
            FontStyle rstyle = is_sel ? FontStyle::UI_BOLD : FontStyle::UI;

            int diff = app.days_until(d.target_day_key);
            char badge[20];
            if (app.last_datetime().year < 2020) {
                std::snprintf(badge, sizeof(badge), "Sin hora");
            } else if (diff < 0) {
                std::snprintf(badge, sizeof(badge), "Pasada");
            } else if (diff == 0) {
                std::snprintf(badge, sizeof(badge), "¡HOY!");
            } else if (diff == 1) {
                std::snprintf(badge, sizeof(badge), "Mañana");
            } else {
                std::snprintf(badge, sizeof(badge), "Faltan %dd", diff);
            }

            int badge_w = c.measure_text_width(badge, rstyle);
            int dl_max_w = std::max(40, row_w - 20 - badge_w);
            c.draw_text_wrapped(14, y + 1, dl_max_w, 1, 11, d.title, rstyle, false, Canvas1Bit::BLACK);
            c.draw_text_right(6 + row_w - 6, y + 1, badge, rstyle, Canvas1Bit::BLACK);
            y += 20;
        }
        draw_scrollbar(c, 242, 20, 98, static_cast<int>(dls.size()), visible, start);
    }
}

void render_stats(const AppController& app, Canvas1Bit& c) {
    char streak[20];
    std::snprintf(streak, sizeof(streak), "Racha %dd", app.effective_streak_days());
    draw_top_bar(c, "ESTADÍSTICAS", streak, app.last_sensors(), false);

    c.draw_round_rect(6, 20, 98, 29, 2, Canvas1Bit::BLACK);
    c.draw_text(11, 21, "HOY", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
    if (app.today_abandoned() > 0) {
        char ab[12];
        std::snprintf(ab, sizeof(ab), "x%d", app.today_abandoned());
        c.draw_text_right(99, 21, ab, FontStyle::UI, Canvas1Bit::BLACK);
    }
    char today_buf[24];
    std::snprintf(today_buf, sizeof(today_buf), "%d (%d min)", app.today_sessions(), app.today_minutes());
    c.draw_text(11, 34, today_buf, FontStyle::UI, Canvas1Bit::BLACK);

    c.draw_round_rect(6, 53, 98, 29, 2, Canvas1Bit::BLACK);
    c.draw_text(11, 54, "TOTAL", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
    char tot_buf[24];
    float hrs = static_cast<float>(app.stats().total_minutes) / 60.0f;
    std::snprintf(tot_buf, sizeof(tot_buf), "%d (%.1f h)", app.stats().total_sessions, hrs);
    c.draw_text(11, 67, tot_buf, FontStyle::UI, Canvas1Bit::BLACK);

    const char* sname = (app.bonsai_stage() == 4) ? "Zen" :
                        (app.bonsai_stage() == 3) ? "Flor." : app.bonsai_stage_name();
    char bbuf[28];
    if (app.stats().bonsai_completed_trees > 0) {
        std::snprintf(bbuf, sizeof(bbuf), "%s · x%d", sname, app.stats().bonsai_completed_trees);
    } else {
        std::snprintf(bbuf, sizeof(bbuf), "%s · %d XP", sname, app.stats().bonsai_xp);
    }
    draw_selectable_card(c, 6, 87, 98, 29, true);
    c.draw_text(14, 88, "MI BONSÁI", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
    c.draw_text(14, 101, bbuf, FontStyle::UI, Canvas1Bit::BLACK);

    int bars[7] = {0,0,0,0,0,0,0};
    int max_val = std::max(app.config().daily_goal_sessions, 4);
    for (const auto& h : app.stats().history) {
        int ago = app.days_ago(h.day_key);
        if (ago >= 0 && ago < 7 && h.weekday >= 0 && h.weekday < 7) {
            bars[h.weekday] = h.sessions;
            if (bars[h.weekday] > max_val) max_val = bars[h.weekday];
        }
    }

    // Full-height 7-day bar chart (no bottom dock clutter!)
    const int chart_x = 114;
    const int chart_y = 22;
    const int chart_h = 78;
    const int chart_w = 130;
    c.draw_hline(chart_x, chart_y + chart_h, chart_w, Canvas1Bit::BLACK);

    int goal_h = (app.config().daily_goal_sessions * (chart_h - 6)) / max_val;
    int goal_y = chart_y + chart_h - goal_h;
    c.draw_dotted_hline(chart_x, goal_y, chart_w, 4, Canvas1Bit::BLACK);
    char gbuf[16];
    std::snprintf(gbuf, sizeof(gbuf), "Meta %d", app.config().daily_goal_sessions);
    int gw = c.measure_text_width(gbuf, FontStyle::UI);
    int gy = (goal_y >= chart_y + 12) ? (goal_y - 12) : (goal_y + 2);
    c.fill_rect(242 - gw - 2, gy + 2, gw + 4, 10, Canvas1Bit::WHITE);
    c.draw_text_right(242, gy, gbuf, FontStyle::UI, Canvas1Bit::BLACK);

    static const char* DAYS[7] = {"L","M","X","J","V","S","D"};
    for (int d = 0; d < 7; ++d) {
        int bx = chart_x + 3 + d * 18;
        int bh = (bars[d] * (chart_h - 6)) / max_val;
        if (bh > 0) c.fill_rect(bx, chart_y + chart_h - bh, 12, bh, Canvas1Bit::BLACK);
        else        c.draw_hline(bx, chart_y + chart_h - 1, 12, Canvas1Bit::BLACK);
        bool is_today = (d == app.last_datetime().weekday);
        if (is_today) {
            c.fill_rect(bx, chart_y + chart_h + 3, 12, 13, Canvas1Bit::BLACK);
            c.draw_text_centered(bx + 6, chart_y + chart_h + 2, DAYS[d], FontStyle::UI_BOLD, Canvas1Bit::WHITE);
        } else {
            c.draw_text_centered(bx + 6, chart_y + chart_h + 4, DAYS[d], FontStyle::UI, Canvas1Bit::BLACK);
        }
    }
}

void render_web_config(const AppController& app, Canvas1Bit& c) {
    // Indent title to make room for Wi-Fi icon on the left (zero collision with battery %)
    draw_top_bar(c, "    MODO WEB WI-FI", "", app.last_sensors(), true);
    c.draw_wifi_icon(6, 4, Canvas1Bit::WHITE);

    const auto& net = app.network_info();
    const auto& st = app.state();
    std::string url = net.url.empty() ? "http://focuspaper.local" : net.url;
    const bool has_ap_pw = (net.ap_mode && !net.ap_password.empty());
    const bool wifi_qr = has_ap_pw && st.web_qr_wifi_mode;
    std::string qr_payload = wifi_qr
        ? ("WIFI:T:WPA;S:" + net.ssid + ";P:" + net.ap_password + ";;")
        : url;

    // Left card (6..152) leaves generous white ISO >= 4-module QR quiet zone on the right
    c.draw_round_rect(6, 20, 146, 96, 2, Canvas1Bit::BLACK);
    char tbuf[32];
    std::snprintf(tbuf, sizeof(tbuf), "Auto-apagado: %dm", app.config().web_timeout_min);

    if (wifi_qr) {
        c.draw_text(12, 22, "1. Conecta al Wi-Fi:", FontStyle::UI_BOLD, Canvas1Bit::BLACK);
        std::string ssid_line = "Red: " + net.ssid;
        c.draw_text_wrapped(12, 38, 134, 1, 12, ssid_line, FontStyle::UI, false, Canvas1Bit::BLACK);
        c.draw_text_wrapped(12, 53, 134, 1, 12, "Clave: " + net.ap_password,
                            FontStyle::UI_BOLD, false, Canvas1Bit::BLACK);
        c.draw_text(12, 78, "1x: Ver QR Portal", FontStyle::UI, Canvas1Bit::BLACK);
    } else {
        c.draw_text(12, 22, net.ap_mode ? "2. Abre el Portal:" : "Escanea o abre:",
                    FontStyle::UI_BOLD, Canvas1Bit::BLACK);
        int url_lines = c.draw_text_wrapped(12, 37, 134, 2, 12, url, FontStyle::UI, false, Canvas1Bit::BLACK);
        int info_y = 37 + std::max(1, url_lines) * 12 + 3;
        if (net.ap_mode) {
            if (!net.ssid.empty()) {
                c.draw_text_wrapped(12, info_y, 134, 1, 12, "Red: " + net.ssid,
                                    FontStyle::UI, false, Canvas1Bit::BLACK);
            }
            if (has_ap_pw) {
                c.draw_text(12, 80, "1x: Ver QR Wi-Fi", FontStyle::UI, Canvas1Bit::BLACK);
            }
        } else if (!net.ip.empty() && url.find(net.ip) == std::string::npos) {
            c.draw_text_wrapped(12, info_y, 134, 1, 12, "IP: " + net.ip, FontStyle::UI, false, Canvas1Bit::BLACK);
        } else {
            c.draw_text(12, info_y, "Portal local activo", FontStyle::UI, Canvas1Bit::BLACK);
        }
    }
    c.draw_text(12, 97, tbuf, FontStyle::UI, Canvas1Bit::BLACK);

    // No tight dark border around QR: surrounding e-Paper white provides ISO >= 4-module quiet zone
    TinyQR::Matrix qr;
    if (TinyQR::encode(qr_payload, qr)) {
        const int scale = 2;
        const int qpix = qr.size * scale;
        const int qx = 156 + std::max(0, (90 - qpix) / 2);
        const int qy = 20 + std::max(0, (96 - qpix) / 2);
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
    draw_top_bar(c, "JORNADA CERRADA", right_hdr, app.last_sensors(), false);

    // Left: peaceful 48x48 Bonsai + vitality hearts
    c.draw_round_rect(10, 21, 64, 62, 3, Canvas1Bit::BLACK);
    PixelArt::draw_bonsai_stage(c, 18, 28, app.bonsai_stage(), 2, Canvas1Bit::BLACK);
    for (int i = 0; i < 3; ++i) {
        PixelArt::draw_heart(c, 28 + i * 11, 88, i < app.stats().bonsai_vitality, Canvas1Bit::BLACK);
    }

    // Right: today's summary + next deadline + next task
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
    c.draw_text(84, 24, sum_buf, FontStyle::QUOTE, Canvas1Bit::BLACK);

    int dleft = -1;
    const DeadlineItem* dl = app.nearest_deadline(dleft);
    if (dl) {
        char dl_buf[64];
        std::string title = Canvas1Bit::utf8_truncate_chars(dl->title, 18);
        if (app.last_datetime().year < 2020) {
            std::snprintf(dl_buf, sizeof(dl_buf), "Próx: %s · --d", title.c_str());
        } else if (dleft == 0) {
            std::snprintf(dl_buf, sizeof(dl_buf), "Próx: %s · ¡HOY!", title.c_str());
        } else if (dleft == 1) {
            std::snprintf(dl_buf, sizeof(dl_buf), "Próx: %s · Mañana", title.c_str());
        } else {
            std::snprintf(dl_buf, sizeof(dl_buf), "Próx: %s · %dd", title.c_str(), dleft);
        }
        c.draw_text_wrapped(84, 43, 160, 1, 12, dl_buf, FontStyle::UI, false, Canvas1Bit::BLACK);
    } else {
        char b_buf[36];
        std::snprintf(b_buf, sizeof(b_buf), "Bonsái: %s · %d XP",
                      app.bonsai_stage_name(), app.stats().bonsai_xp);
        c.draw_text(84, 43, b_buf, FontStyle::UI, Canvas1Bit::BLACK);
    }

    const TaskItem* next_pending = nullptr;
    for (const auto& item : app.tasks()) {
        if (!item.done) { next_pending = &item; break; }
    }
    if (next_pending) {
        std::string tomorrow_lbl = "Mañana: " + Canvas1Bit::utf8_truncate_chars(format_task_label(*next_pending), 44);
        c.draw_text_wrapped(84, 59, 160, 2, 12, tomorrow_lbl, FontStyle::UI, false, Canvas1Bit::BLACK);
    } else {
        c.draw_text(84, 60, "Sin tareas pendientes", FontStyle::UI, Canvas1Bit::BLACK);
    }

    c.draw_dotted_hline(8, 101, W - 16, 4, Canvas1Bit::BLACK);
    const auto& sens = app.last_sensors();
    int bat_shown = sens.display_battery_pct();
    if (bat_shown <= 15 && !sens.usb_powered) {
        char low_buf[40];
        std::snprintf(low_buf, sizeof(low_buf), "BATERÍA BAJA (%d%%) · USB-C", bat_shown);
        c.fill_round_rect(8, 104, W - 16, 16, 2, Canvas1Bit::BLACK);
        c.draw_text_centered(W / 2, 104, low_buf, FontStyle::UI_BOLD, Canvas1Bit::WHITE);
    } else {
        c.draw_text_centered(W / 2, 104, "Reposo total · Pulsa L para estudiar", FontStyle::UI, Canvas1Bit::BLACK);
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
    } else {
        hdr = "ERROR SYNC";
        title = "No se pudo sincronizar";
        subtitle = "Revisa Wi-Fi o URLs";
        footer = "Pulsa 3x para reintentar";
        frame = 4;
        pct = 0;
        is_error = true;
    }

    draw_top_bar(c, hdr, "", app.last_sensors(), true);

    // Outer subtle card framing
    c.draw_round_rect(6, 22, W - 12, 92, 4, Canvas1Bit::BLACK);
    PixelArt::draw_sync_icon(c, 16, 46, frame, 2, Canvas1Bit::BLACK);
    draw_dotted_vline(c, 64, 30, 76, 3);

    c.draw_text(72, 29, title, FontStyle::UI_BOLD, Canvas1Bit::BLACK);
    c.draw_text(72, 48, subtitle, FontStyle::UI, Canvas1Bit::BLACK);

    // Progress bar
    const int bx = 72;
    const int by = 71;
    const int bw = 162;
    const int bh = 12;
    c.draw_round_rect(bx, by, bw, bh, 3, Canvas1Bit::BLACK);
    if (is_error) {
        c.draw_dotted_hline(bx + 4, by + bh / 2, bw - 8, 4, Canvas1Bit::BLACK);
    } else if (pct > 0) {
        int fw = ((bw - 4) * pct) / 100;
        if (fw > 0) c.fill_round_rect(bx + 2, by + 2, fw, bh - 4, 2, Canvas1Bit::BLACK);
    }

    c.draw_text(72, 90, footer, FontStyle::UI, Canvas1Bit::BLACK);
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
