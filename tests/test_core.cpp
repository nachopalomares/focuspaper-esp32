#include "core/app_controller.h"
#include "core/battery_filter.h"
#include "core/ics_parser.h"
#include "core/json_tiny.h"
#include "core/storage.h"
#include "core/task_sync_parser.h"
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
    int config_writes = 0;
    bool sync_should_succeed = true;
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
        if (name == "config.json") config_writes++;
        files[name] = content;
        return true;
    }
    NetworkInfo start_web_portal() override {
        web_on = true;
        return {true, true, "FocusPaper-Setup", "testpass", "192.168.4.1", "http://192.168.4.1"};
    }
    void stop_web_portal() override { web_on = false; }
    NetworkInfo get_network_info() override {
        return {web_on, true, "FocusPaper-Setup", "testpass", "192.168.4.1", "http://192.168.4.1"};
    }
    std::string tasks_response;
    std::vector<std::string> last_completed_sync_ids;
    std::function<void(SyncStage)> sync_cb;

    void set_sync_progress_callback(std::function<void(SyncStage)> cb) override {
        sync_cb = std::move(cb);
    }

    bool run_nightly_sync(const std::string&, const std::string&,
                          const std::string& ical_url, std::string& out_ics,
                          const std::string& tasks_sync_url,
                          const std::vector<std::string>& completed_sync_ids,
                          std::string& out_tasks) override {
        nightly_syncs++;
        last_completed_sync_ids = completed_sync_ids;
        out_tasks.clear();
        if (sync_cb) sync_cb(SyncStage::WIFI);
        if (!sync_should_succeed) return false;
        if (sync_cb) sync_cb(SyncStage::NTP);
        if ((!ical_url.empty() || !tasks_sync_url.empty()) && sync_cb) {
            sync_cb(SyncStage::FETCHING);
        }
        if (!tasks_sync_url.empty()) out_tasks = tasks_response;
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

    // 2. 2-level Menu navigation + 5-min Warmup (primary idx 1) -> WARMUP_DONE -> L extends to full block!
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU primary (idx 0 = Pomodoro)
    assert(app.state().screen == ScreenMode::MENU);
    assert(app.state().menu_secondary == false && app.state().menu_idx == 0);
    for (int i = 0; i < 5; ++i) app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().menu_idx == 5); // Más opciones ▸
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Enter secondary
    assert(app.state().menu_secondary == true && app.state().menu_idx == 0);
    UiRenderer::render(app, canvas);
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS}); // Back to primary idx 5
    assert(app.state().menu_secondary == false && app.state().menu_idx == 5);
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS}); // Back to IDLE
    assert(app.state().screen == ScreenMode::IDLE);

    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU primary (idx 0)
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 1 = Warmup 5m
    assert(app.state().menu_idx == 1);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // Enter warmup
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.state().is_warmup == true);
    assert(app.state().remaining_seconds == 5 * 60);
    UiRenderer::render(app, canvas);

    hal.epoch += 5 * 60 + 1;
    app.tick();
    assert(app.state().screen == ScreenMode::WARMUP_DONE);
    assert(app.consume_flash_alert() == true);
    assert(app.consume_flash_alert() == false);
    assert(app.today_sessions() == 1 && app.today_minutes() == 5);
    UiRenderer::render(app, canvas);

    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Extend +20m
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.state().is_warmup == false);
    assert(app.state().remaining_seconds == 20 * 60);

    // 3. Anti-abandon confirmation: 2x opens CONFIRM_ABANDON; 1x AND 2x return safely; only L records abandon!
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
    assert(app.state().screen == ScreenMode::CONFIRM_ABANDON);
    UiRenderer::render(app, canvas);

    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Stay focused!
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.today_abandoned() == 0);

    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS}); // Open again
    assert(app.state().screen == ScreenMode::CONFIRM_ABANDON);
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS}); // 2x is ALSO safe cancel!
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.today_abandoned() == 0);

    // 3b. Complete extended warmup -> must NOT double-count session or minutes (1 session, 25 min, 25 XP)
    int sessions_before_ext = app.today_sessions();
    int mins_before_ext = app.today_minutes();
    int xp_before_ext = app.stats().bonsai_xp;
    hal.epoch += 20 * 60 + 1;
    app.tick();
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.today_sessions() == sessions_before_ext);
    assert(app.today_minutes() == mins_before_ext + 20);
    assert(app.stats().bonsai_xp == xp_before_ext + 15); // 10 warmup + 15 delta = 25 total

    // 3c. Abandon real Pomodoro via 2x -> L
    app.start_focus();
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
    assert(app.state().screen == ScreenMode::CONFIRM_ABANDON);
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

    // 7. Web mode renders dual QR in AP mode and toggles web_qr_wifi_mode with 1x
    app.toggle_web_portal();
    assert(app.state().screen == ScreenMode::WEB_CONFIG);
    assert(app.state().web_qr_wifi_mode == true);
    UiRenderer::render(app, canvas);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().web_qr_wifi_mode == false);
    UiRenderer::render(app, canvas);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().web_qr_wifi_mode == true);
    app.toggle_web_portal();

    // 8. Apple iCloud .ics parser + webcal:// normalization + manual deadline preservation + 3x sync!
    assert(IcsParser::normalize_url("webcal://example.com/calendar.ics") ==
           "https://example.com/calendar.ics");
    AppConfig c = app.config();
    c.ical_url = "webcal://example.com/calendar.ics";
    app.update_config(c);
    app.update_deadlines({{100, "Entrega manual", 20261225, false}});
    app.mutable_state().screen = ScreenMode::DEADLINES;
    int syncs_before = hal.nightly_syncs;
    app.on_button({ButtonId::PRG, ButtonGesture::TRIPLE_PRESS});
    assert(hal.nightly_syncs == syncs_before + 1);
    assert(app.deadlines().size() == 3); // Past event filtered, manual preserved!
    assert(app.deadlines()[0].title == "Examen de Sistemas"); // Folded line unfolded & sorted first!
    assert(app.deadlines()[0].target_day_key == 20261220);
    assert(app.deadlines()[1].title == "Entrega manual");
    assert(app.deadlines()[1].from_ics == false);
    assert(app.deadlines()[2].title == "Entrega Final, Parte 2"); // Escaped comma unescaped!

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

    // 10. Passive Bonsai growth + POMODORO_BREAK (1x -> ZEN_BREAK, L -> skip_break) + BONSAI_VIEW read-only
    int xp_before = app.stats().bonsai_xp;
    hal.epoch += 15 * 60 + 5; // finish remaining 14 min of Pomodoro -> enters POMODORO_BREAK
    app.tick();
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.stats().bonsai_xp == xp_before + 25);
    UiRenderer::render(app, canvas);

    // 1x on POMODORO_BREAK opens 3-step ZEN_BREAK -> completes cleanly back to POMODORO_BREAK (no XP/crate)
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().screen == ScreenMode::ZEN_BREAK);
    assert(app.state().zen_step == 0);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().zen_step == 1);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(app.state().zen_step == 2);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.state().zen_step == 0);
    assert(app.stats().bonsai_xp == xp_before + 25);

    // Passive BONSAI_VIEW: 1x is a no-op; 2x returns to POMODORO_BREAK; L on break skips break
    app.open_bonsai_view(ScreenMode::POMODORO_BREAK);
    assert(app.state().screen == ScreenMode::BONSAI_VIEW);
    UiRenderer::render(app, canvas);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().screen == ScreenMode::BONSAI_VIEW);
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // skip_break -> POMODORO_FOCUS
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    app.cancel_session();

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

    // 13. Deep sleep RTC restoration (last_activity_epoch survives wakeups -> auto-hibernate + submenu timeout)
    {
        AppController rtc_app(hal);
        rtc_app.init(false);
        assert(rtc_app.state().screen == ScreenMode::IDLE);
        for (int i = 0; i < 4; ++i) {
            SessionState rtc = rtc_app.state();
            hal.epoch += 30 * 60;
            AppController woken(hal);
            woken.mutable_state() = rtc;
            woken.init(true);
            rtc_app.mutable_state() = woken.state();
        }
        SessionState rtc = rtc_app.state();
        hal.epoch += 60; // total 121 min idle across 5 deep-sleep wakeups
        AppController woken(hal);
        woken.mutable_state() = rtc;
        woken.init(true);
        assert(woken.state().screen == ScreenMode::HIBERNATE);

        // Submenu 300s timeout survives deep sleep
        woken.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // IDLE
        woken.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU
        assert(woken.state().screen == ScreenMode::MENU);
        SessionState menu_rtc = woken.state();
        hal.epoch += 301;
        AppController woken_menu(hal);
        woken_menu.mutable_state() = menu_rtc;
        woken_menu.init(true);
        assert(woken_menu.state().screen == ScreenMode::IDLE);
    }

    // 14. Cold boot epoch==0 and huge dt (>3h) in focus does NOT complete block as studied
    {
        MockHAL cold;
        cold.epoch = 0;
        AppController c_app(cold);
        c_app.init(false);
        c_app.start_focus();
        cold.epoch = 86400ULL; // NTP jump from 0 -> must resync safely without completing
        c_app.tick();
        assert(c_app.state().screen == ScreenMode::POMODORO_FOCUS);
        assert(c_app.stats().total_sessions == 0);
        cold.epoch += 86400ULL; // Huge elapsed jump (>3h) -> pauses instead of completing as studied
        c_app.tick();
        assert(c_app.state().screen == ScreenMode::POMODORO_PAUSED);
        assert(c_app.stats().total_sessions == 0);
    }

    // 15. POMODORO_PAUSED resumes on 1x without changing progress/profile, Flowtime >=5m confirm & <5m no reward, POMODORO_EDIT saves on exit
    {
        app.start_focus();
        int rem_before = app.state().remaining_seconds;
        int prof_before = app.config().active_profile_idx;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // PAUSE
        assert(app.state().screen == ScreenMode::POMODORO_PAUSED);
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Resume on 1x
        assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
        assert(app.state().remaining_seconds == rem_before);
        assert(app.config().active_profile_idx == prof_before);
        app.cancel_session();

        // Flowtime < 5m cancels without recording session/XP
        int sess_before_ft = app.stats().total_sessions;
        app.start_flowtime(0);
        hal.epoch += 3 * 60;
        app.tick();
        app.finish_flowtime();
        assert(app.state().screen == ScreenMode::IDLE);
        assert(app.stats().total_sessions == sess_before_ft);

        // Flowtime >= 5m requires CONFIRM_ABANDON on 2x
        app.start_flowtime(0);
        hal.epoch += 6 * 60;
        app.tick();
        app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
        assert(app.state().screen == ScreenMode::CONFIRM_ABANDON);
        app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
        assert(app.state().screen == ScreenMode::FLOWTIME_FOCUS);
        app.cancel_session();

        // POMODORO_EDIT defers save_config until exit
        app.mutable_state().screen = ScreenMode::POMODORO_EDIT;
        app.mutable_state().edit_field_idx = 0;
        int writes_before = hal.config_writes;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        assert(hal.config_writes == writes_before);
        app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
        assert(hal.config_writes == writes_before + 1);
    }

    // 16. Posture reminder clears on pause & fires even across skipped minute; BONSAI_VIEW break sleep
    {
        app.start_focus();
        hal.epoch += 10 * 60 + 1;
        app.tick();
        assert(app.state().posture_alert_active == true);
        app.toggle_pause();
        assert(app.state().posture_alert_active == false);
        app.cancel_session();

        // Skip from min 9 to min 11 -> posture still fires once
        app.start_focus();
        hal.epoch += 9 * 60;
        app.tick();
        assert(app.state().posture_alert_active == false);
        hal.epoch += 2 * 60;
        app.tick();
        assert(app.state().posture_alert_active == true);
        app.cancel_session();

        // Warmup with focus_min == 5 transitions straight to break (no second 5-min block)
        AppConfig cfg5 = app.config();
        cfg5.profiles[cfg5.active_profile_idx].focus_min = 5;
        app.update_config(cfg5);
        app.start_warmup();
        hal.epoch += 5 * 60 + 1;
        app.tick();
        assert(app.state().screen == ScreenMode::WARMUP_DONE);
        app.continue_from_warmup();
        assert(app.state().screen == ScreenMode::POMODORO_BREAK);

        // BONSAI_VIEW during break uses break wakeup (<=60s), not 300s
        app.open_bonsai_view(ScreenMode::POMODORO_BREAK);
        assert(app.recommended_sleep_seconds() <= 60);
        hal.epoch += app.state().remaining_seconds + 1;
        app.tick();
        assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
        assert(hal.last_wakeup <= 60);
        app.cancel_session();
    }

    // 17. Nightly sync retry on failure, delta <= 60s today, and backward clock protection
    {
        hal.sync_should_succeed = false;
        hal.dt.hour = 3;
        hal.dt.minute = 59;
        hal.dt.second = 30;
        app.mutable_state().last_nightly_sync_day_key = 0;
        app.tick();
        assert(app.seconds_until_nightly_sync() == 30);
        bool ok = app.trigger_sync_now();
        assert(!ok);
        assert(app.state().last_nightly_sync_day_key != hal.dt.day_key());
        hal.sync_should_succeed = true;

        // Backward clock does not overwrite last_active_day_key backward
        uint32_t saved_day = app.stats().last_active_day_key;
        hal.dt.day -= 5;
        app.start_flowtime(10);
        app.finish_flowtime();
        assert(app.stats().last_active_day_key >= saved_day);
        app.cancel_session();
    }

    // 18. TinyJson safety: \uXXXX UTF-8 decode, trueXYZ reject, overflow reject, deep nesting
    {
        std::string j1 = "\"Espa\\u00F1a\"";
        TinyJson::Reader r1(j1);
        std::string s;
        assert(r1.read_string(s) && s == "Espa\xC3\xB1" "a");

        std::string j2 = "trueXYZ";
        TinyJson::Reader r2(j2);
        bool b = false;
        assert(!r2.read_bool(b));

        std::string j3 = "99999999999999999999";
        TinyJson::Reader r3(j3);
        int iv = 0;
        assert(!r3.read_int(iv));

        std::string deep(64, '[');
        deep += std::string(64, ']');
        TinyJson::Reader r4(deep);
        r4.skip_value(); // Must not stack overflow
    }

    // 19. IcsParser: skips VALARM and STATUS:CANCELLED, parses UTC Z
    {
        std::string ics =
            "BEGIN:VCALENDAR\r\n"
            "BEGIN:VEVENT\r\n"
            "DTSTART:20261222T100000Z\r\n"
            "SUMMARY:Cancelado\r\n"
            "STATUS:CANCELLED\r\n"
            "END:VEVENT\r\n"
            "BEGIN:VEVENT\r\n"
            "DTSTART:20261223T090000Z\r\n"
            "SUMMARY:Parcial Fisica\r\n"
            "BEGIN:VALARM\r\n"
            "ACTION:DISPLAY\r\n"
            "SUMMARY:Alarma falsa\r\n"
            "END:VALARM\r\n"
            "END:VEVENT\r\n"
            "END:VCALENDAR\r\n";
        auto evs = IcsParser::parse_upcoming(ics, 20261220, 10);
        assert(evs.size() == 1);
        assert(evs[0].title == "Parcial Fisica");
        assert(evs[0].target_day_key == 20261223);
    }

    // 20. Storage robustness: truncated JSON preserves data & config clamps out-of-range values
    {
        std::vector<TaskItem> tasks = {{1, "Keep me", false, 2, "", 0, ""}};
        assert(!Storage::deserialize_tasks("[{\"id\":2,\"title\":\"Cut", tasks));
        assert(tasks.size() == 1 && tasks[0].title == "Keep me");

        AppConfig clamped = Storage::default_config();
        Storage::deserialize_config(
            "{\"daily_goal_sessions\":999,\"web_timeout_min\":999,\"nightly_sync_hour\":99}",
            clamped);
        assert(clamped.daily_goal_sessions <= 24);
        assert(clamped.web_timeout_min <= 30);
        assert(clamped.nightly_sync_hour <= 23);
    }

    // 21. Wave 2: TASKS toggle with L & preserve selection on 2x -> IDLE
    {
        app.update_tasks({
            {1, "Tema 1", false, 0, "SO", 3, ""},
            {2, "Tema 2", false, 1, "ALG", 4, ""}
        });
        app.mutable_state().screen = ScreenMode::TASKS;
        app.mutable_state().selected_task_idx = 0;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 1
        assert(app.state().selected_task_idx == 1);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // toggle done
        assert(app.tasks()[1].done == true);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // toggle back
        assert(app.tasks()[1].done == false);
        app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS}); // IDLE, keeps idx 1
        assert(app.state().screen == ScreenMode::IDLE);
        assert(app.state().selected_task_idx == 1);
    }

    // 22. Wave 2: ZEN_BREAK 3-step guided pause -> returns cleanly to POMODORO_BREAK (no XP/crate), sleep <= 60s
    {
        app.start_focus();
        hal.epoch += 25 * 60 + 1;
        app.tick();
        assert(app.state().screen == ScreenMode::POMODORO_BREAK);
        assert(app.consume_flash_alert() == true); // flash alert on focus end
        int xp_pre_zen = app.stats().bonsai_xp;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // 1x -> ZEN_BREAK
        assert(app.state().screen == ScreenMode::ZEN_BREAK);
        assert(app.state().zen_step == 0);
        assert(app.recommended_sleep_seconds() <= 60);
        UiRenderer::render(app, canvas);
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // step 1
        assert(app.state().zen_step == 1);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // step 2
        assert(app.state().zen_step == 2);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // complete -> POMODORO_BREAK
        assert(app.state().screen == ScreenMode::POMODORO_BREAK);
        assert(app.state().zen_step == 0);
        assert(app.stats().bonsai_xp == xp_pre_zen);
        app.cancel_session();
    }

    // 23. Wave 2: Seasonal Bonsai (>=700 XP -> L plants new species) + update_stats() + break flash
    {
        AppStats st = app.stats();
        st.bonsai_xp = 720;
        st.bonsai_vitality = 1;
        st.bonsai_completed_trees = 0;
        st.bonsai_species = 0;
        assert(app.update_stats(st));
        app.open_bonsai_view(ScreenMode::IDLE);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(app.stats().bonsai_completed_trees == 1);
        assert(app.stats().bonsai_xp == 0);
        assert(app.stats().bonsai_vitality == 3);
        assert(app.stats().bonsai_species == 1);
        UiRenderer::render(app, canvas);
        app.cancel_session();

        // Flash alert on break completion
        app.start_focus();
        hal.epoch += 25 * 60 + 1;
        app.tick();
        assert(app.consume_flash_alert() == true);
        hal.epoch += app.state().remaining_seconds + 1;
        app.tick();
        assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
        assert(app.consume_flash_alert() == true);
        app.cancel_session();
    }

    // 24. Wave 2: IcsParser::parse keyword filter + RRULE FREQ=WEEKLY
    {
        std::string ics =
            "BEGIN:VCALENDAR\r\n"
            "BEGIN:VEVENT\r\n"
            "DTSTART:20261215T090000Z\r\n"
            "SUMMARY:Clase semanal SO\r\n"
            "RRULE:FREQ=WEEKLY;INTERVAL=1;COUNT=3\r\n"
            "END:VEVENT\r\n"
            "BEGIN:VEVENT\r\n"
            "DTSTART:20261221T100000Z\r\n"
            "SUMMARY:Examen Calculo\r\n"
            "END:VEVENT\r\n"
            "BEGIN:VEVENT\r\n"
            "DTSTART:20261222T100000Z\r\n"
            "SUMMARY:Cafe con amigos\r\n"
            "END:VEVENT\r\n"
            "END:VCALENDAR\r\n";
        auto filtered = IcsParser::parse(ics, 20261220, "examen, clase");
        assert(filtered.size() >= 2);
        bool saw_cafe = false, saw_examen = false, saw_weekly = false;
        for (const auto& d : filtered) {
            if (d.title.find("Cafe") != std::string::npos) saw_cafe = true;
            if (d.title.find("Examen") != std::string::npos) saw_examen = true;
            if (d.title.find("Clase semanal") != std::string::npos && d.target_day_key >= 20261220) saw_weekly = true;
        }
        assert(!saw_cafe && saw_examen && saw_weekly);
    }

    // 25. Wave 2: Storage round-trip for subject, target_pomodoros, ical_filter_keywords, bonsai fields
    {
        std::vector<TaskItem> orig_tasks = {{7, "Practicas", false, 2, "SO", 5, ""}};
        std::vector<TaskItem> loaded_tasks;
        assert(Storage::deserialize_tasks(Storage::serialize_tasks(orig_tasks), loaded_tasks));
        assert(loaded_tasks.size() == 1);
        assert(loaded_tasks[0].subject == "SO");
        assert(loaded_tasks[0].target_pomodoros == 5);

        AppConfig orig_cfg = Storage::default_config();
        orig_cfg.ical_filter_keywords = "Examen, Entrega";
        AppConfig loaded_cfg = Storage::default_config();
        assert(Storage::deserialize_config(Storage::serialize_config(orig_cfg), loaded_cfg));
        assert(loaded_cfg.ical_filter_keywords == "Examen, Entrega");

        AppStats orig_st = Storage::default_stats();
        orig_st.bonsai_completed_trees = 3;
        orig_st.bonsai_species = 2;
        AppStats loaded_st = Storage::default_stats();
        assert(Storage::deserialize_stats(Storage::serialize_stats(orig_st), loaded_st));
        assert(loaded_st.bonsai_completed_trees == 3);
        assert(loaded_st.bonsai_species == 2);

        // Deadlines from_ics round-trip and title-based replacement on sync
        std::vector<DeadlineItem> orig_dls = {
            {1, "Manual", 20270201, false},
            {2, "Synced", 20270202, true}
        };
        std::vector<DeadlineItem> loaded_dls;
        assert(Storage::deserialize_deadlines(Storage::serialize_deadlines(orig_dls), loaded_dls));
        assert(loaded_dls.size() == 2);
        assert(!loaded_dls[0].from_ics);
        assert(loaded_dls[1].from_ics);

        MockHAL sync_hal;
        sync_hal.dt = {2026, 12, 15, 10, 0, 0, 1};
        AppController s_app(sync_hal);
        s_app.init(false);
        AppConfig scfg = s_app.config();
        scfg.ical_url = "https://example.com/cal.ics";
        s_app.update_config(scfg);
        // Legacy deadline with same title as ICS event ("Examen de Sistemas") on a stale date
        s_app.update_deadlines({
            {1, "Examen de Sistemas", 20261225, false},
            {2, "Tarea manual unica", 20270105, false}
        });
        assert(s_app.trigger_sync_now());
        int count_examen = 0;
        bool saw_new_date = false, saw_manual = false;
        for (const auto& d : s_app.deadlines()) {
            if (d.title == "Examen de Sistemas") {
                count_examen++;
                if (d.target_day_key == 20261220 && d.from_ics) saw_new_date = true;
            }
            if (d.title == "Tarea manual unica" && !d.from_ics) saw_manual = true;
        }
        assert(count_examen == 1 && saw_new_date && saw_manual);

        // 4x press from MENU opens Wi-Fi Web Portal directly
        s_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // IDLE -> MENU
        assert(s_app.state().screen == ScreenMode::MENU);
        s_app.on_button({ButtonId::PRG, ButtonGesture::QUAD_PRESS});
        assert(s_app.state().screen == ScreenMode::WEB_CONFIG);
        s_app.toggle_web_portal();
        assert(s_app.state().screen == ScreenMode::IDLE);
    }

    // 26. Google Tasks (Apps Script) parser, URL redaction, merge preserving pomodoros, and web activity touch
    {
        std::vector<TaskItem> td;
        const std::string td_json =
            "{\"results\":["
            "{\"id\":\"abc1\",\"content\":\"Estudiar grafos\",\"labels\":[\"SCD\",\"examen\"],\"checked\":false,\"priority\":2},"
            "{\"id\":\"abc2\",\"content\":\"Hecha ya\",\"labels\":[\"DBA\"],\"checked\":true,\"priority\":4},"
            "{\"id\":\"abc3\",\"content\":\"Repasar integrales\",\"labels\":[\"Cálculo1234\"],\"checked\":false,\"priority\":4}"
            "],\"next_cursor\":null}";
        assert(TaskSyncParser::parse(td_json, td));
        assert(td.size() == 2);
        // Sorted by priority descending: priority 4 first, priority 2 second
        assert(td[0].sync_id == "abc3");
        assert(td[0].title == "Repasar integrales");
        assert(td[0].subject == "Cálculo1"); // truncated to 8 UTF-8 chars
        assert(td[1].sync_id == "abc1");
        assert(td[1].subject == "SCD");

        // Flat array fallback
        std::vector<TaskItem> td_flat;
        assert(TaskSyncParser::parse("[{\"id\":\"f1\",\"content\":\"Plana\",\"labels\":[]}]", td_flat));
        assert(td_flat.size() == 1 && td_flat[0].sync_id == "f1");

        // Storage round-trip & secret redaction for tasks_sync_url
        AppConfig orig_cfg = Storage::default_config();
        orig_cfg.tasks_sync_url = "https://script.google.com/macros/s/SECRET_ID/exec?key=SECRET_KEY";
        std::string red = Storage::serialize_config_redacted(orig_cfg);
        assert(red.find("SECRET_ID") == std::string::npos);
        assert(red.find("SECRET_KEY") == std::string::npos);
        assert(red.find("\"tasks_sync_url\": \"https://script.google.com/***\"") != std::string::npos);
        assert(red.find("\"tasks_sync_url_set\": true") != std::string::npos);

        AppConfig preserved = orig_cfg;
        assert(Storage::deserialize_config_preserve_secrets("{\"daily_goal_sessions\":8}", preserved));
        assert(preserved.tasks_sync_url == orig_cfg.tasks_sync_url);
        assert(preserved.daily_goal_sessions == 8);
        assert(Storage::deserialize_config_preserve_secrets("{\"tasks_sync_url\":\"https://script.google.com/***\"}", preserved));
        assert(preserved.tasks_sync_url == orig_cfg.tasks_sync_url);
        assert(Storage::deserialize_config_preserve_secrets("{\"clear_tasks_sync_url\":true}", preserved));
        assert(preserved.tasks_sync_url.empty());

        std::vector<TaskItem> task_rt = {{1, "Estudiar grafos", false, 3, "SCD", 5, "abc1"}};
        std::vector<TaskItem> task_loaded;
        assert(Storage::deserialize_tasks(Storage::serialize_tasks(task_rt), task_loaded));
        assert(task_loaded.size() == 1 && task_loaded[0].sync_id == "abc1");

        // Sync merges Google Tasks while preserving completed_pomodoros/target_pomodoros & manual tasks
        MockHAL t_hal;
        t_hal.epoch = 1765735200ULL;
        t_hal.tasks_response = td_json;
        AppController t_app(t_hal);
        t_app.init(false);
        AppConfig tc = t_app.config();
        tc.wifi_ssid = "Home";
        tc.tasks_sync_url = "https://script.google.com/macros/s/TEST/exec?key=123";
        t_app.update_config(tc);
        t_app.update_tasks({
            {1, "Estudiar grafos", false, 2, "SCD", 4, "abc1"},
            {2, "Manual propia", false, 1, "GEN", 2, ""}
        });
        assert(t_app.trigger_sync_now());
        bool saw_abc1 = false, saw_manual = false;
        for (const auto& t : t_app.tasks()) {
            if (t.sync_id == "abc1") {
                saw_abc1 = true;
                assert(t.completed_pomodoros == 2 && t.target_pomodoros == 4);
            }
            if (t.title == "Manual propia" && t.sync_id.empty()) {
                saw_manual = true;
            }
        }
        assert(saw_abc1 && saw_manual && t_app.tasks().size() == 3);

        // Web API interaction refreshes web_started_epoch
        t_app.toggle_web_portal();
        uint64_t start_ep = t_app.state().web_started_epoch;
        t_hal.epoch += 120;
        auto resp = WebApi::handle_request(t_app, "GET", "/api/state", "");
        assert(resp.status_code == 200);
        assert(t_app.state().web_started_epoch == start_ep + 120);
        t_app.toggle_web_portal();
    }

    // 27. Bidirectional Google Tasks sync, daytime auto-sync, Light Sleep hints & /api/ota fallback
    {
        // URL encoder & 100-char listId:taskId round-trip in Storage
        assert(TaskSyncParser::url_encode("list1:task 2") == "list1%3Atask%202");
        std::string long_id = std::string(48, 'L') + ":" + std::string(51, 'T'); // 100 chars
        assert(long_id.size() == 100);
        std::vector<TaskItem> long_rt = {{1, "Tarea larga", false, 0, "SCD", 0, long_id}};
        std::vector<TaskItem> long_loaded;
        assert(Storage::deserialize_tasks(Storage::serialize_tasks(long_rt), long_loaded));
        assert(long_loaded.size() == 1 && long_loaded[0].sync_id == long_id);

        // Storage round-trip for auto_sync_interval_hours
        AppConfig acfg = Storage::default_config();
        assert(acfg.auto_sync_interval_hours == 3);
        acfg.auto_sync_interval_hours = 2;
        AppConfig acfg_loaded = Storage::default_config();
        assert(Storage::deserialize_config(Storage::serialize_config(acfg), acfg_loaded));
        assert(acfg_loaded.auto_sync_interval_hours == 2);

        // Bidirectional sync sends completed synced IDs and removes them when omitted by server
        MockHAL b_hal;
        b_hal.epoch = 1765735200ULL;
        b_hal.dt = {2026, 12, 14, 14, 0, 0, 0};
        AppController b_app(b_hal);
        b_app.init(false);
        AppConfig bc = b_app.config();
        bc.wifi_ssid = "Home";
        bc.tasks_sync_url = "https://script.google.com/macros/s/TEST/exec?key=123";
        bc.auto_sync_interval_hours = 3;
        bc.nightly_sync_enabled = false;
        b_app.update_config(bc);
        b_app.update_tasks({
            {1, "Terminada en placa", true, 2, "SCD", 2, "list1:task1"},
            {2, "Sigue abierta", false, 1, "DBA", 3, "list1:task2"},
            {3, "Manual local", false, 0, "GEN", 1, ""}
        });
        b_hal.tasks_response = "{\"results\":[{\"id\":\"list1:task2\",\"content\":\"Sigue abierta\",\"labels\":[\"DBA\"],\"checked\":false,\"priority\":1}]}";
        assert(b_app.trigger_sync_now());
        assert(b_hal.last_completed_sync_ids.size() == 1 && b_hal.last_completed_sync_ids[0] == "list1:task1");
        bool saw_t1 = false, saw_t2 = false, saw_manual = false;
        for (const auto& t : b_app.tasks()) {
            if (t.sync_id == "list1:task1") saw_t1 = true;
            if (t.sync_id == "list1:task2") {
                saw_t2 = true;
                assert(t.completed_pomodoros == 1 && t.target_pomodoros == 3);
            }
            if (t.title == "Manual local" && t.sync_id.empty()) saw_manual = true;
        }
        assert(!saw_t1 && saw_t2 && saw_manual);

        // Daytime periodic auto-sync fires in IDLE and HIBERNATE after interval, NOT at 02:00
        int syncs_before = b_hal.nightly_syncs;
        b_hal.epoch += 3 * 3600 + 10;
        b_hal.dt.hour = 17;
        b_app.tick();
        assert(b_hal.nightly_syncs == syncs_before + 1);

        b_app.enter_hibernate();
        b_hal.epoch += 3 * 3600 + 10;
        b_hal.dt.hour = 20;
        b_app.tick();
        assert(b_hal.nightly_syncs == syncs_before + 2);

        b_hal.epoch += 6 * 3600;
        b_hal.dt.hour = 2;
        b_hal.dt.minute = 0;
        b_hal.dt.second = 0;
        b_app.tick();
        assert(b_hal.nightly_syncs == syncs_before + 2); // No daytime sync at 02:00
        assert(b_app.seconds_until_next_auto_sync() == 6 * 3600); // Next at 08:00

        // PowerHint: DEEP_SLEEP in IDLE/HIBERNATE, LIGHT_SLEEP in active/menu, WIFI_PORTAL in WEB_CONFIG
        assert(b_app.recommended_power_hint() == PowerHint::DEEP_SLEEP); // HIBERNATE
        b_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // IDLE
        assert(b_app.recommended_power_hint() == PowerHint::DEEP_SLEEP);
        b_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        b_app.mutable_state().screen = ScreenMode::TASKS;
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        b_app.start_focus();
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        b_app.toggle_pause();
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        b_app.start_flowtime(0);
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        b_app.toggle_web_portal();
        assert(b_app.recommended_power_hint() == PowerHint::WIFI_PORTAL);

        // /api/ota fallback returns 501 in native router
        auto ota_resp = WebApi::handle_request(b_app, "POST", "/api/ota", "");
        assert(ota_resp.status_code == 501);
        b_app.toggle_web_portal();
    }

    // 28. Manual 3x sync animation stages, rendering, confirmation auto-clear & error dismiss
    {
        MockHAL s_hal;
        s_hal.epoch = 1765735200ULL;
        s_hal.dt = {2026, 12, 30, 18, 35, 0, 2};
        AppController s_app(s_hal);
        s_app.init(false);
        AppConfig sc = s_app.config();
        sc.wifi_ssid = "Home";
        sc.ical_url = "https://example.com/cal.ics";
        s_app.update_config(sc);

        std::vector<SyncStage> seen_stages;
        Canvas1Bit s_canvas;
        s_app.set_immediate_render_callback([&](bool) {
            seen_stages.push_back(s_app.sync_stage());
            UiRenderer::render(s_app, s_canvas);
        });

        // 3x on IDLE triggers visual sync animation & DONE_OK card
        s_app.on_button({ButtonId::PRG, ButtonGesture::TRIPLE_PRESS});
        assert(seen_stages.size() >= 3);
        assert(seen_stages[0] == SyncStage::WIFI);
        assert(seen_stages[1] == SyncStage::NTP);
        assert(seen_stages[2] == SyncStage::FETCHING);
        assert(s_app.sync_stage() == SyncStage::DONE_OK);
        assert(s_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        assert(s_app.recommended_sleep_seconds() == 2U);
        UiRenderer::render(s_app, s_canvas);

        // Auto-clears after 2s with a full refresh back to normal screen
        bool req_full = false;
        assert(s_app.consume_render_request(req_full));
        s_hal.epoch += 2;
        s_app.tick();
        assert(s_app.sync_stage() == SyncStage::NONE);
        assert(s_app.consume_render_request(req_full) && req_full == true);

        // 3x on TASKS with failure shows DONE_ERROR and clears cleanly on button press
        s_hal.sync_should_succeed = false;
        s_app.mutable_state().screen = ScreenMode::TASKS;
        s_app.on_button({ButtonId::PRG, ButtonGesture::TRIPLE_PRESS});
        assert(s_app.sync_stage() == SyncStage::DONE_ERROR);
        UiRenderer::render(s_app, s_canvas);

        // Pressing a button dismisses DONE_ERROR immediately
        s_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        assert(s_app.sync_stage() == SyncStage::NONE);

        // Also verifies DONE_ERROR auto-clears after 3s
        s_app.on_button({ButtonId::PRG, ButtonGesture::TRIPLE_PRESS});
        assert(s_app.sync_stage() == SyncStage::DONE_ERROR);
        s_hal.epoch += 3;
        s_app.tick();
        assert(s_app.sync_stage() == SyncStage::NONE);
    }

    // 29. Monotonic sag-immune BatteryFilter & battery_v in /api/state
    {
        BatteryFilter::State bst;
        int pct = 0;
        float fv = 0.0f;

        // Initial resting reading at 4.06V -> 90%
        BatteryFilter::update(bst, 4.06f, pct, fv);
        assert(pct == 90);

        // Recovery after Wi-Fi sag (+20mV to 4.08V) must NEVER bounce reported_pct upward
        BatteryFilter::update(bst, 4.08f, pct, fv);
        assert(pct == 90);
        BatteryFilter::update(bst, 4.10f, pct, fv);
        assert(pct == 90);

        // Genuine discharge smoothly lowers percentage monotonically
        int prev_pct = pct;
        for (int i = 0; i < 8; ++i) {
            BatteryFilter::update(bst, 3.85f, pct, fv);
            assert(pct <= prev_pct);
            prev_pct = pct;
        }
        assert(pct < 90);

        // Plugging in USB-C (>=4.21V or >=+90mV jump) unlocks upward charging updates
        BatteryFilter::update(bst, 4.22f, pct, fv);
        assert(pct > prev_pct);
        for (int i = 0; i < 6; ++i) {
            BatteryFilter::update(bst, 4.22f, pct, fv);
        }
        assert(pct == 100);

        // /api/state exposes battery_v
        auto st_resp = WebApi::handle_request(app, "GET", "/api/state", "");
        assert(st_resp.status_code == 200);
        assert(st_resp.body.find("\"battery_v\":") != std::string::npos);
    }

    // 30. Random non-repeating quote selection strictly honoring tone rules
    {
        MockHAL q_hal;
        q_hal.epoch = 1765735200ULL;
        q_hal.dt = {2026, 12, 30, 18, 50, 0, 2};
        AppController q_app(q_hal);
        q_app.init(false);
        assert(q_app.today_sessions() == 0);
        assert(q_app.active_quote().tone == QuoteTone::TOUGH);

        int prev_idx = q_app.state().active_quote_idx;
        int sequential_hits = 0;
        const int n_quotes = static_cast<int>(q_app.quotes().size());
        for (int i = 0; i < 20; ++i) {
            q_app.next_quote();
            int cur_idx = q_app.state().active_quote_idx;
            assert(q_app.active_quote().tone == QuoteTone::TOUGH);
            assert(cur_idx != prev_idx);
            if (cur_idx == (prev_idx + 1) % n_quotes) sequential_hits++;
            prev_idx = cur_idx;
        }
        assert(sequential_hits < 15); // Not a strict +1 sequential loop

        // MOTIVATE_ONLY always picks MOTIVATE without back-to-back repeats
        AppConfig qc = q_app.config();
        qc.quote_mode = QuoteMode::MOTIVATE_ONLY;
        q_app.update_config(qc);
        q_app.next_quote();
        prev_idx = q_app.state().active_quote_idx;
        assert(q_app.active_quote().tone == QuoteTone::MOTIVATE);
        for (int i = 0; i < 12; ++i) {
            q_app.next_quote();
            int cur_idx = q_app.state().active_quote_idx;
            assert(q_app.active_quote().tone == QuoteTone::MOTIVATE);
            assert(cur_idx != prev_idx);
            prev_idx = cur_idx;
        }

        // AUTO after a completed session also picks MOTIVATE only
        qc.quote_mode = QuoteMode::AUTO;
        q_app.update_config(qc);
        q_app.start_flowtime(10);
        q_app.finish_flowtime();
        assert(q_app.today_sessions() >= 1);
        for (int i = 0; i < 8; ++i) {
            q_app.next_quote();
            assert(q_app.active_quote().tone == QuoteTone::MOTIVATE);
        }
    }

    std::cout << "[OK] All FocusPaper tests (Wave 1 + Wave 2: Menu2, Tasks, ZenBreak, BonsaiSeasons, FlashAlert, ICS Filter+RRULE, Storage) passed!\n";
    return 0;
}
