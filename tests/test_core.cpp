#include "core/app_controller.h"
#include "core/ics_parser.h"
#include "core/storage.h"
#include "ui/canvas_1bit.h"
#include "ui/qr_tiny.h"
#include "ui/ui_renderer.h"
#include "web/web_api.h"

#include <cassert>
#include <iostream>
#include <map>

class MockHAL : public IPlatformHAL {
public:
    uint64_t epoch = 1765735200ULL;
    DateTime dt{2026, 12, 14, 19, 45, 0, 0};
    SensorData sensors{90, 4.08f, false, true};
    std::map<std::string, std::string> files;
    int flush_count = 0;
    int full_flushes = 0;
    int nightly_syncs = 0;
    bool web_on = false;
    PowerHint last_hint = PowerHint::DEEP_SLEEP;
    uint32_t last_wakeup = 0;

    void display_flush(const uint8_t*, bool full_refresh) override {
        flush_count++;
        if (full_refresh) full_flushes++;
    }
    DateTime get_datetime() override { return dt; }
    uint64_t get_epoch_seconds() override { return epoch; }
    SensorData read_sensors() override { return sensors; }
    bool read_file(const std::string& name, std::string& out) override {
        auto it = files.find(name);
        if (it == files.end()) return false;
        out = it->second;
        return true;
    }
    bool write_file(const std::string& name, const std::string& content) override {
        files[name] = content;
        return true;
    }
    NetworkInfo start_web_portal() override {
        web_on = true;
        return {true, true, "FocusPaper-Setup", "192.168.4.1", "http://192.168.4.1"};
    }
    void stop_web_portal() override { web_on = false; }
    NetworkInfo get_network_info() override {
        return {web_on, true, "FocusPaper-Setup", "192.168.4.1", "http://192.168.4.1"};
    }
    bool run_nightly_sync(const std::string&, const std::string&,
                          const std::string& ical_url, std::string& out_ics) override {
        nightly_syncs++;
        if (!ical_url.empty()) {
            out_ics =
                "BEGIN:VCALENDAR\r\n"
                "BEGIN:VEVENT\r\n"
                "DTSTART;VALUE=DATE:20261210\r\n"
                "SUMMARY:Evento pasado\r\n"
                "END:VEVENT\r\n"
                "BEGIN:VEVENT\r\n"
                "DTSTART;TZID=Europe/Madrid:20261229T090000\r\n"
                "SUMMARY:Entrega Final\\, Parte 2\r\n"
                "END:VEVENT\r\n"
                "BEGIN:VEVENT\r\n"
                "DTSTART:20261220T080000Z\r\n"
                "SUMMARY:Examen de \r\n"
                " Sistemas\r\n"
                "END:VEVENT\r\n"
                "END:VCALENDAR\r\n";
        }
        return true;
    }
    void set_power_hint(PowerHint h, uint32_t w) override { last_hint = h; last_wakeup = w; }
};

int main() {
    MockHAL hal;
    AppController app(hal);
    Canvas1Bit canvas;

    // 1. Init: clock-free IDLE (30m refresh) + TOUGH quote when 0 sessions today
    app.init(false);
    assert(app.state().screen == ScreenMode::IDLE);
    assert(app.config().idle_refresh_min == 30);
    assert(app.active_quote().tone == QuoteTone::TOUGH);
    UiRenderer::render(app, canvas);

    // 2. Menu -> 5-min Warmup (idx 0) -> finishes -> WARMUP_DONE -> L extends to full block!
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU (idx 0 = Arranque 5 min)
    assert(app.state().screen == ScreenMode::MENU);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // Enter warmup
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.state().is_warmup == true);
    assert(app.state().remaining_seconds == 5 * 60);
    UiRenderer::render(app, canvas);

    hal.epoch += 5 * 60 + 1;
    app.tick();
    assert(app.state().screen == ScreenMode::WARMUP_DONE);
    assert(app.today_sessions() == 1 && app.today_minutes() == 5);
    UiRenderer::render(app, canvas);

    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Extend +20m
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.state().is_warmup == false);
    assert(app.state().remaining_seconds == 20 * 60);

    // 3. Anti-abandon confirmation: 2x opens CONFIRM_ABANDON; 1x goes back to focus; 2x -> L records abandon!
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
    assert(app.state().screen == ScreenMode::CONFIRM_ABANDON);
    UiRenderer::render(app, canvas);

    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Stay focused!
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.today_abandoned() == 0);

    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS}); // Try again
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});   // Confirm give up
    assert(app.state().screen == ScreenMode::IDLE);
    assert(app.today_abandoned() == 1);
    assert(app.stats().total_abandoned == 1);
    assert(app.active_quote().tone == QuoteTone::TOUGH); // Tough quote after giving up!

    // 4. Flowtime count-up -> proportional break -> MOTIVATE quote
    app.start_flowtime(0);
    hal.epoch += 35 * 60;
    app.tick();
    assert(app.flowtime_suggested_break_min() == 7);
    UiRenderer::render(app, canvas);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.state().remaining_seconds == 7 * 60);
    assert(app.active_quote().tone == QuoteTone::MOTIVATE);

    // 5. Effective streak resets to 0 & streak_broken() == true if >= 2 days skipped
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS}); // IDLE
    assert(app.effective_streak_days() == 1);
    assert(app.streak_broken() == false);

    hal.dt.day = 17; // +3 days skipped without studying
    hal.dt.weekday = 3;
    hal.epoch += 31 * 60;
    app.tick();
    assert(app.effective_streak_days() == 0);
    assert(app.streak_broken() == true);
    UiRenderer::render(app, canvas);

    // 6. QR code generator encodes local URL cleanly (Version 2, 25x25)
    TinyQR::Matrix qr;
    assert(TinyQR::encode("http://192.168.4.1", qr));
    assert(qr.size == 25);
    assert(qr.get(0, 0) == true && qr.get(6, 0) == true && qr.get(0, 6) == true); // Finder corners

    // 7. Web mode renders QR cleanly
    app.toggle_web_portal();
    assert(app.state().screen == ScreenMode::WEB_CONFIG);
    UiRenderer::render(app, canvas);
    app.toggle_web_portal();

    // 8. Apple iCloud .ics parser + webcal:// normalization + 3x triple-click sync on Deadlines!
    assert(IcsParser::normalize_url("webcal://example.com/calendar.ics") ==
           "https://example.com/calendar.ics");
    AppConfig c = app.config();
    c.ical_url = "webcal://example.com/calendar.ics";
    app.update_config(c);
    app.mutable_state().screen = ScreenMode::DEADLINES;
    int syncs_before = hal.nightly_syncs;
    app.on_button({ButtonId::PRG, ButtonGesture::TRIPLE_PRESS});
    assert(hal.nightly_syncs == syncs_before + 1);
    assert(app.deadlines().size() == 2); // Past event (Dec 10) filtered out!
    assert(app.deadlines()[0].title == "Examen de Sistemas"); // Folded line unfolded & sorted first!
    assert(app.deadlines()[0].target_day_key == 20261220);
    assert(app.deadlines()[1].title == "Entrega Final, Parte 2"); // Escaped comma unescaped!

    // 9. Periodic posture & jaw relaxation reminder at minute 10 of a Pomodoro, auto-clears at minute 11
    app.start_focus(); // 25 min
    bool full = false;
    assert(app.consume_render_request(full));
    assert(!app.state().posture_alert_active);
    hal.epoch += 10 * 60 + 1; // 10 min elapsed -> triggers posture card + full refresh!
    app.tick();
    assert(app.state().posture_alert_active == true);
    assert(app.consume_render_request(full) && full == true);
    UiRenderer::render(app, canvas);

    hal.epoch += 60; // minute 11 -> auto-clears back to active task card
    app.tick();
    assert(app.state().posture_alert_active == false);

    // 10. Break Reward: Reto Mental Express + Mystery Crate + Evolving Bonsai (break-only)
    int xp_before = app.stats().bonsai_xp;
    hal.epoch += 15 * 60 + 5; // finish remaining 14 min of Pomodoro -> enters POMODORO_BREAK
    app.tick();
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.state().break_reward_available == true);
    assert(app.stats().bonsai_xp == xp_before + 25);

    // Long press on POMODORO_BREAK enters BREAK_CHALLENGE
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(app.state().screen == ScreenMode::BREAK_CHALLENGE);
    assert(app.state().challenge_round == 0);

    // Answer all 3 rounds correctly
    for (int r = 0; r < 3; ++r) {
        ChallengeQuestion q = app.current_challenge_question();
        assert(!q.prompt.empty());
        while (app.state().challenge_selected != q.correct_idx) {
            app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        }
        UiRenderer::render(app, canvas);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    }
    assert(app.state().screen == ScreenMode::REWARD_CRATE);
    assert(app.state().crate_opened == false);
    assert(app.state().challenge_score == 3);
    assert(app.state().break_reward_available == false);
    assert(app.stats().bonsai_xp == xp_before + 25 + 15);
    UiRenderer::render(app, canvas);

    // Open mystery crate with L -> unlocks badge & increments crates_opened
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(app.state().crate_opened == true);
    assert(app.stats().crates_opened == 1);
    assert(app.unlocked_badges_count() == 1);
    UiRenderer::render(app, canvas);

    // Press 1x -> Bonsai view, 1x -> Collection grid, 2x -> back to POMODORO_BREAK
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().screen == ScreenMode::BONSAI_VIEW);
    assert(app.state().bonsai_show_collection == false);
    UiRenderer::render(app, canvas);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().bonsai_show_collection == true);
    UiRenderer::render(app, canvas);
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);

    // Abandoning a Pomodoro reduces bonsai_vitality
    app.start_focus();
    int vit_before = app.stats().bonsai_vitality;
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS}); // CONFIRM_ABANDON
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});   // Rendirme
    assert(app.stats().bonsai_vitality == vit_before - 1);

    // 11. End-of-day Hibernate + auto-hibernate + flexible streak (1 grace day)
    assert(app.state().screen == ScreenMode::IDLE);
    hal.epoch += 121 * 60; // > 2 hours idle -> auto-hibernate!
    app.tick();
    assert(app.state().screen == ScreenMode::HIBERNATE);
    UiRenderer::render(app, canvas);
    // Long press on HIBERNATE jumps straight into a new Pomodoro!
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    app.cancel_session();

    // Flexible streak: with streak_grace_days = 1, skipping 1 day (diff == 2) keeps streak alive!
    int streak_now = app.effective_streak_days();
    assert(streak_now >= 1);
    hal.dt.day += 2; // skip 1 full rest day
    hal.epoch += 2 * 86400ULL;
    app.tick();
    assert(app.effective_streak_days() == streak_now);
    assert(!app.streak_broken());

    // 12. Battery percentage display stepping (5% steps above 10%, 1-by-1 at <=10%)
    auto bat = [](int raw) { SensorData s; s.battery_pct = raw; return s.display_battery_pct(); };
    assert(bat(100) == 100 && bat(96) == 100 && bat(95) == 95 && bat(87) == 90);
    assert(bat(15) == 15 && bat(11) == 15 && bat(10) == 10 && bat(9) == 9 && bat(1) == 1 && bat(0) == 0);

    std::cout << "[OK] All FocusPaper tests (Warmup, Anti-Abandon, Posture, Bonsai+Crate, Hibernate, Flexible Streak, Battery, QR, iCloud .ics) passed!\n";
    return 0;
}
