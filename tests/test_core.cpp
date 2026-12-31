#include "core/app_controller.h"
#include "core/battery_filter.h"
#include "core/button_fsm.h"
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
    bool multi_click_enabled = true;
    PowerHint last_hint = PowerHint::DEEP_SLEEP;
    uint32_t last_wakeup = 0;

    void set_button_multi_click_enabled(bool enabled) override {
        multi_click_enabled = enabled;
    }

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
        return {true, true, "FocusPaper-Setup", "testpass", "192.168.4.1", "http://192.168.4.1", ""};
    }
    void stop_web_portal() override { web_on = false; }
    NetworkInfo get_network_info() override {
        return {web_on, true, "FocusPaper-Setup", "testpass", "192.168.4.1", "http://192.168.4.1", ""};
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

    // 2. Lean 2-level Menu (7 primary / 5 secondary) + 5-min Warmup (primary idx 0) -> WARMUP_DONE -> L extends to full block!
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU primary (idx 0 = Warmup 5m)
    assert(app.state().screen == ScreenMode::MENU);
    assert(app.state().menu_secondary == false && app.state().menu_idx == 0);
    assert(app.menu_item_count() == 7);
    assert(hal.multi_click_enabled == true);
    for (int i = 0; i < 5; ++i) app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().menu_idx == 5); // Ajustes y Web >
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Enter secondary
    assert(app.state().menu_secondary == true && app.state().menu_idx == 0);
    assert(app.menu_item_count() == 5);
    UiRenderer::render(app, canvas);
    // Explicit ← Volver (secondary idx 4) without needing 2x
    for (int i = 0; i < 4; ++i) app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().menu_idx == 4);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Back to primary idx 5
    assert(app.state().menu_secondary == false && app.state().menu_idx == 5);
    // Explicit ← Inicio (primary idx 6) without needing 2x
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().menu_idx == 6);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Back to IDLE
    assert(app.state().screen == ScreenMode::IDLE);
    assert(hal.multi_click_enabled == false);

    // Optional 2x Back also works on MENU
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU primary idx 0
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
    assert(app.state().screen == ScreenMode::IDLE);

    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU primary (idx 0 = Warmup 5m)
    assert(app.state().menu_idx == 0);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // Enter warmup
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.state().is_warmup == true);
    assert(app.state().remaining_seconds == 5 * 60);
    assert(hal.multi_click_enabled == false);
    UiRenderer::render(app, canvas);

    hal.epoch += 5 * 60 + 1;
    app.tick();
    assert(app.state().screen == ScreenMode::WARMUP_DONE);
    assert(app.consume_flash_alert() == true);
    assert(app.consume_flash_alert() == false);
    assert(app.today_sessions() == 1 && app.today_minutes() == 5);
    UiRenderer::render(app, canvas);

    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // warmup_action_idx 0 -> Extend +20m
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    assert(app.state().is_warmup == false);
    assert(app.state().remaining_seconds == 20 * 60);

    // 3. Unified 2-gesture Focus/Pause & anti-abandon confirmation:
    //    In active focus, L and 2x do NOTHING (zero accidental misfires!).
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);

    // Pause -> cycle to EXIT_OR_FINISH -> L opens CONFIRM_ABANDON; 1x returns safely; only L records abandon!
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Pause
    assert(app.state().screen == ScreenMode::POMODORO_PAUSED);
    assert(app.state().pause_action_idx == 0);
    assert(app.current_pause_action() == PauseAction::RESUME);
    assert(hal.multi_click_enabled == false);
    int pcount = app.pause_action_count();
    for (int i = 0; i < pcount - 1; ++i) {
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    }
    assert(app.current_pause_action() == PauseAction::EXIT_OR_FINISH);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Open CONFIRM_ABANDON
    assert(app.state().screen == ScreenMode::CONFIRM_ABANDON);
    UiRenderer::render(app, canvas);

    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Stay focused (back to paused)!
    assert(app.state().screen == ScreenMode::POMODORO_PAUSED);
    assert(app.today_abandoned() == 0);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Resume
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);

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

    // 3c. Abandon real Pomodoro (>=60s elapsed) via Pause -> EXIT_OR_FINISH -> L -> L
    app.start_focus();
    hal.epoch += 61;
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Pause
    while (app.current_pause_action() != PauseAction::EXIT_OR_FINISH) {
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    }
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // CONFIRM_ABANDON
    assert(app.state().screen == ScreenMode::CONFIRM_ABANDON);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Confirm give up
    assert(app.state().screen == ScreenMode::IDLE);
    assert(app.today_abandoned() == 1);
    assert(app.stats().total_abandoned == 1);
    assert(app.active_quote().tone == QuoteTone::TOUGH); // Tough quote after giving up!

    // 4. Flowtime count-up -> Pause -> EXIT_OR_FINISH -> proportional break -> MOTIVATE quote
    app.start_flowtime(0);
    hal.epoch += 35 * 60;
    app.tick();
    assert(app.flowtime_suggested_break_min() == 7);
    UiRenderer::render(app, canvas);
    // Active focus L/2x are safe no-ops
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(app.state().screen == ScreenMode::FLOWTIME_FOCUS);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Pause
    assert(app.state().screen == ScreenMode::FLOWTIME_PAUSED);
    while (app.current_pause_action() != PauseAction::EXIT_OR_FINISH) {
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    }
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // finish_flowtime()
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.state().remaining_seconds == 7 * 60);
    assert(app.active_quote().tone == QuoteTone::MOTIVATE);

    // 5. Effective streak resets to 0 & streak_broken() == true if >= 2 days skipped
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // break_action_idx = 1 (Inicio)
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // IDLE
    assert(app.state().screen == ScreenMode::IDLE);
    assert(app.effective_streak_days() == 1);
    assert(app.streak_broken() == false);

    hal.dt.day = 17; // +3 days skipped without studying
    hal.dt.weekday = 3;
    hal.epoch += 31 * 60;
    app.tick();
    assert(app.effective_streak_days() == 0);
    assert(app.streak_broken() == true);
    bool idle_full = false;
    assert(app.consume_render_request(idle_full) && idle_full == true); // 30-min quote rotation uses full refresh!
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

    // 8. Apple iCloud .ics parser + webcal:// normalization + manual deadline preservation + menu sync!
    assert(IcsParser::normalize_url("webcal://example.com/calendar.ics") ==
           "https://example.com/calendar.ics");
    AppConfig c = app.config();
    c.ical_url = "webcal://example.com/calendar.ics";
    app.update_config(c);
    app.update_deadlines({{100, "Entrega manual", 20261225, false}});
    app.mutable_state().screen = ScreenMode::DEADLINES;
    int syncs_before = hal.nightly_syncs;
    // Hidden 3x shortcut is removed
    app.on_button({ButtonId::PRG, ButtonGesture::TRIPLE_PRESS});
    assert(hal.nightly_syncs == syncs_before);
    // Sync via AJUSTES Y WEB -> Sincronizar ahora (idx 1)
    app.mutable_state().screen = ScreenMode::MENU;
    app.mutable_state().menu_secondary = true;
    app.mutable_state().menu_idx = 1;
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    assert(hal.nightly_syncs == syncs_before + 1);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // dismiss DONE_OK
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

    // 10. Passive Bonsai growth + POMODORO_BREAK rotating tips + 2-option dock (no ZEN_BREAK / 2x cancel)
    int xp_before = app.stats().bonsai_xp;
    hal.epoch += 15 * 60 + 5; // finish remaining 14 min of Pomodoro -> enters POMODORO_BREAK
    app.tick();
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.stats().bonsai_xp == xp_before + 25);
    assert(app.current_break_tip() != nullptr);
    uint8_t tip_entry = app.state().break_tip_idx;
    UiRenderer::render(app, canvas);

    // 1 minute later on break rotates calm tip
    hal.epoch += 60;
    app.tick();
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.state().break_tip_idx == static_cast<uint8_t>((tip_entry + 1) % 4));

    // 2x on POMODORO_BREAK is a safe no-op; 1x cycles Saltar <-> Inicio; L executes
    app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
    assert(app.state().screen == ScreenMode::POMODORO_BREAK);
    assert(app.state().break_action_idx == 0);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().break_action_idx == 1);
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    assert(app.state().break_action_idx == 0);
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // skip_break -> POMODORO_FOCUS
    assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
    app.cancel_session();

    // Abandoning a Pomodoro (>=60s elapsed) reduces bonsai_vitality
    app.start_focus();
    hal.epoch += 61;
    int vit_before = app.stats().bonsai_vitality;
    app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Pause
    while (app.current_pause_action() != PauseAction::EXIT_OR_FINISH) {
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
    }
    app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});   // CONFIRM_ABANDON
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

    // 15. Unified PAUSED action bar (3 options w/ undone task, 2 without), Flowtime <5m/>=5m, legacy POMODORO_EDIT redirect
    {
        app.update_tasks({{1, "Estudiar tema", false, 0, "SO", 2, ""}});
        app.start_focus();
        int rem_before = app.state().remaining_seconds;
        int prof_before = app.config().active_profile_idx;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // PAUSE
        assert(app.state().screen == ScreenMode::POMODORO_PAUSED);
        assert(app.pause_action_count() == 3);
        assert(app.pause_action_at(0) == PauseAction::RESUME);
        assert(app.pause_action_at(1) == PauseAction::COMPLETE_TASK);
        assert(app.pause_action_at(2) == PauseAction::EXIT_OR_FINISH);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // Resume on idx 0
        assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
        assert(app.state().remaining_seconds == rem_before);
        assert(app.config().active_profile_idx == prof_before);

        // COMPLETE_TASK inside Pause marks done, resets pause_action_idx=0, drops count to 2
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // PAUSE
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // COMPLETE_TASK
        assert(app.current_pause_action() == PauseAction::COMPLETE_TASK);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(app.state().screen == ScreenMode::POMODORO_PAUSED);
        assert(app.tasks()[0].done == true);
        assert(app.state().pause_action_idx == 0);
        assert(app.pause_action_count() == 2);
        assert(app.pause_action_at(1) == PauseAction::EXIT_OR_FINISH);
        app.cancel_session();

        // Flowtime < 5m cancels via Pause -> EXIT_OR_FINISH without recording session/XP
        int sess_before_ft = app.stats().total_sessions;
        app.start_flowtime(0);
        hal.epoch += 3 * 60;
        app.tick();
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // PAUSE
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // EXIT_OR_FINISH
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(app.state().screen == ScreenMode::IDLE);
        assert(app.stats().total_sessions == sess_before_ft);

        // Flowtime >= 5m via Pause -> EXIT_OR_FINISH finishes straight to break
        app.start_flowtime(0);
        hal.epoch += 6 * 60;
        app.tick();
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // PAUSE
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // EXIT_OR_FINISH
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(app.state().screen == ScreenMode::POMODORO_BREAK);
        app.cancel_session();

        // Legacy POMODORO_EDIT redirects safely back to AJUSTES Y WEB -> Perfil
        app.mutable_state().screen = ScreenMode::POMODORO_EDIT;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        assert(app.state().screen == ScreenMode::MENU);
        assert(app.state().menu_secondary == true && app.state().menu_idx == 0);

        // Profile cycling from AJUSTES Y WEB -> Perfil (idx 0) saves config immediately
        int writes_before = hal.config_writes;
        int p_idx = app.config().active_profile_idx;
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(hal.config_writes == writes_before + 1);
        assert(app.config().active_profile_idx == (p_idx + 1) % static_cast<int>(app.config().profiles.size()));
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

    // 21. Phase 1: TASKS (tasks + ▶ Estudiar + ← Volver) & DEADLINES (deadlines + ← Volver)
    {
        app.update_tasks({
            {1, "Tema 1", false, 0, "SO", 3, ""},
            {2, "Tema 2", false, 1, "ALG", 4, ""}
        });
        assert(app.tasks_row_count() == 4); // 2 tasks + ▶ Estudiar + ← Volver
        app.mutable_state().screen = ScreenMode::TASKS;
        app.mutable_state().selected_task_idx = 0;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 1 (Tema 2)
        assert(app.state().selected_task_idx == 1);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // toggle done
        assert(app.tasks()[1].done == true);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // toggle back (undone)
        assert(app.tasks()[1].done == false);
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 2 (▶ Estudiar)
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // start_focus on Tema 2!
        assert(app.state().screen == ScreenMode::POMODORO_FOCUS);
        assert(app.state().selected_task_idx == 1);
        app.cancel_session();

        // Explicit ← Volver on TASKS returns to MENU primary idx 2
        app.mutable_state().screen = ScreenMode::TASKS;
        app.mutable_state().selected_task_idx = 3; // ← Volver
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(app.state().screen == ScreenMode::MENU);
        assert(app.state().menu_secondary == false && app.state().menu_idx == 2);

        // Optional 2x Back on TASKS returns to MENU primary idx 2
        app.mutable_state().screen = ScreenMode::TASKS;
        app.mutable_state().selected_task_idx = 0;
        app.on_button({ButtonId::PRG, ButtonGesture::DOUBLE_PRESS});
        assert(app.state().screen == ScreenMode::MENU);
        assert(app.state().menu_secondary == false && app.state().menu_idx == 2);

        // DEADLINES: L on deadline row is safe no-op; L on ← Volver returns to MENU idx 3
        app.update_deadlines({{1, "Parcial SO", 20261225, false}});
        assert(app.deadlines_row_count() == 2);
        app.mutable_state().screen = ScreenMode::DEADLINES;
        app.mutable_state().selected_deadline_idx = 0;
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS}); // no-op
        assert(app.state().screen == ScreenMode::DEADLINES);
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // ← Volver
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(app.state().screen == ScreenMode::MENU);
        assert(app.state().menu_secondary == false && app.state().menu_idx == 3);
    }

    // 22. Phase 1: WARMUP_DONE 3-option selector (Seguir, Flowtime, Terminar)
    {
        AppConfig wcfg = app.config();
        wcfg.profiles[wcfg.active_profile_idx].focus_min = 25;
        app.update_config(wcfg);
        app.start_warmup();
        hal.epoch += 5 * 60 + 1;
        app.tick();
        assert(app.state().screen == ScreenMode::WARMUP_DONE);
        assert(app.state().warmup_action_idx == 0);
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 1 = Flowtime
        assert(app.state().warmup_action_idx == 1);
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 2 = Terminar
        assert(app.state().warmup_action_idx == 2);
        UiRenderer::render(app, canvas);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // Finish warmup to IDLE
        assert(app.state().screen == ScreenMode::IDLE);

        // Option 1 launches Flowtime(5)
        app.start_warmup();
        hal.epoch += 5 * 60 + 1;
        app.tick();
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 1 = Flowtime
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(app.state().screen == ScreenMode::FLOWTIME_FOCUS);
        assert(app.state().flow_elapsed_seconds == 5 * 60);
        app.cancel_session();
    }

    // 23. Phase 1: Merged STATS + 2-step Bonsai replant (>=700 XP) + break flash
    {
        AppStats low_st = app.stats();
        low_st.bonsai_xp = 200;
        assert(app.update_stats(low_st));
        assert(!app.can_replant_bonsai());
        app.mutable_state().screen = ScreenMode::STATS;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // exits to MENU sec idx 2
        assert(app.state().screen == ScreenMode::MENU);
        assert(app.state().menu_secondary == true && app.state().menu_idx == 2);

        AppStats st = app.stats();
        st.bonsai_xp = 720;
        st.bonsai_vitality = 1;
        st.bonsai_completed_trees = 0;
        st.bonsai_species = 0;
        assert(app.update_stats(st));
        assert(app.can_replant_bonsai());
        app.mutable_state().screen = ScreenMode::STATS;
        app.mutable_state().stats_action_idx = 0;
        app.mutable_state().stats_confirm_replant = false;
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 1 = Replantar
        assert(app.state().stats_action_idx == 1);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // Step 1: confirm prompt
        assert(app.state().stats_confirm_replant == true);
        assert(app.stats().bonsai_completed_trees == 0);
        UiRenderer::render(app, canvas);
        app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Cancel confirmation
        assert(app.state().stats_confirm_replant == false);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // Step 1 again
        assert(app.state().stats_confirm_replant == true);
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // Step 2: replant!
        assert(app.stats().bonsai_completed_trees == 1);
        assert(app.stats().bonsai_xp == 20); // Overflow XP > 700 preserved!
        assert(app.stats().bonsai_vitality == 3);
        assert(app.stats().bonsai_species == 1);
        assert(app.state().stats_confirm_replant == false);
        assert(app.state().stats_action_idx == 0);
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

        // AJUSTES Y WEB -> Portal Web uses pre-render web_connecting state, then connects on tick()
        s_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // IDLE -> MENU
        assert(s_app.state().screen == ScreenMode::MENU);
        // QUAD_PRESS no longer does anything
        s_app.on_button({ButtonId::PRG, ButtonGesture::QUAD_PRESS});
        assert(s_app.state().screen == ScreenMode::MENU);
        s_app.mutable_state().menu_secondary = true;
        s_app.mutable_state().menu_idx = 3; // Portal Web
        s_app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(s_app.state().screen == ScreenMode::WEB_CONFIG);
        assert(s_app.state().web_connecting == true);
        assert(s_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        // tick() before render must NOT block — "CONECTANDO WI-FI..." flushes first
        s_app.tick();
        assert(s_app.state().web_connecting == true);
        bool web_full = false;
        assert(s_app.consume_render_request(web_full) && web_full == true);
        UiRenderer::render(s_app, canvas);
        s_app.tick(); // now completes pending connect after frame flushed
        assert(s_app.state().web_connecting == false);
        assert(s_app.network_info().active == true);
        assert(s_app.recommended_power_hint() == PowerHint::WIFI_PORTAL);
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

        // PowerHint & multi-click gating: 2x enabled ONLY on MENU, TASKS, DEADLINES, STATS
        assert(b_app.recommended_power_hint() == PowerHint::DEEP_SLEEP); // HIBERNATE
        assert(!b_hal.multi_click_enabled);
        b_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // IDLE
        assert(b_app.recommended_power_hint() == PowerHint::DEEP_SLEEP);
        assert(!b_hal.multi_click_enabled);
        b_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // MENU
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        assert(b_hal.multi_click_enabled);
        b_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 1
        b_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // idx 2 (Tareas)
        b_app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});  // TASKS
        assert(b_app.state().screen == ScreenMode::TASKS);
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        assert(b_hal.multi_click_enabled);
        b_app.start_focus();
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        assert(!b_hal.multi_click_enabled);
        b_app.toggle_pause();
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        assert(!b_hal.multi_click_enabled);
        b_app.start_flowtime(0);
        assert(b_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        assert(!b_hal.multi_click_enabled);
        b_app.toggle_web_portal();
        assert(b_app.recommended_power_hint() == PowerHint::WIFI_PORTAL);
        assert(!b_hal.multi_click_enabled);

        // /api/ota fallback returns 501 in native router
        auto ota_resp = WebApi::handle_request(b_app, "POST", "/api/ota", "");
        assert(ota_resp.status_code == 501);
        b_app.toggle_web_portal();
    }

    // 28. Sync animation stages, DONE_OK (4s) / DONE_ERROR (6s) full refresh & error dismiss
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

        // Manual sync via AJUSTES Y WEB -> Sincronizar ahora (idx 1) triggers visual stages & DONE_OK
        s_app.mutable_state().screen = ScreenMode::MENU;
        s_app.mutable_state().menu_secondary = true;
        s_app.mutable_state().menu_idx = 1;
        s_app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(seen_stages.size() >= 3);
        assert(seen_stages[0] == SyncStage::WIFI);
        assert(seen_stages[1] == SyncStage::NTP);
        assert(seen_stages[2] == SyncStage::FETCHING);
        assert(s_app.sync_stage() == SyncStage::DONE_OK);
        assert(s_app.recommended_power_hint() == PowerHint::LIGHT_SLEEP);
        assert(s_app.recommended_sleep_seconds() == 2U);
        UiRenderer::render(s_app, s_canvas);

        // DONE_OK uses full refresh and auto-clears after 4s
        bool req_full = false;
        assert(s_app.consume_render_request(req_full) && req_full == true);
        s_hal.epoch += 3;
        s_app.tick();
        assert(s_app.sync_stage() == SyncStage::DONE_OK);
        s_hal.epoch += 1;
        s_app.tick();
        assert(s_app.sync_stage() == SyncStage::NONE);
        assert(s_app.consume_render_request(req_full) && req_full == true);

        // Failure shows DONE_ERROR and clears cleanly on button press
        s_hal.sync_should_succeed = false;
        s_app.mutable_state().screen = ScreenMode::TASKS;
        assert(!s_app.trigger_sync_now(true));
        assert(s_app.sync_stage() == SyncStage::DONE_ERROR);
        assert(s_app.consume_render_request(req_full) && req_full == true);
        UiRenderer::render(s_app, s_canvas);

        // Pressing a button dismisses DONE_ERROR immediately
        s_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        assert(s_app.sync_stage() == SyncStage::NONE);

        // Also verifies DONE_ERROR auto-clears after 6s
        assert(!s_app.trigger_sync_now(true));
        assert(s_app.sync_stage() == SyncStage::DONE_ERROR);
        s_hal.epoch += 5;
        s_app.tick();
        assert(s_app.sync_stage() == SyncStage::DONE_ERROR);
        s_hal.epoch += 1;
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

    // 31. Phase 0 regressions: ButtonFsm, ICS 120B cap, ZEN_BREAK 0s, DONE_* no-fallthrough,
    //     Pomodoro 60s grace, low-battery portal, warmup/abandon edge cases & UI copy
    {
        // 31a. ButtonFsm: asymmetric debounce 45/70ms bridging mid-hold dropout
        fp::ButtonFsm fsm;
        // 40ms glitch LOW ignored
        assert(fsm.tick(true, 0).gesture == ButtonGesture::NONE);
        assert(fsm.tick(true, 40).gesture == ButtonGesture::NONE);
        assert(!fsm.is_debounced_down());
        assert(fsm.tick(false, 41).gesture == ButtonGesture::NONE);
        // Valid press >= 45ms
        assert(fsm.tick(true, 100).gesture == ButtonGesture::NONE);
        assert(fsm.tick(true, 145).gesture == ButtonGesture::NONE);
        assert(fsm.is_debounced_down());
        // 60ms mid-hold dropout (<70ms release debounce) must NOT drop hold
        assert(fsm.tick(false, 500).gesture == ButtonGesture::NONE);
        assert(fsm.tick(false, 560).gesture == ButtonGesture::NONE);
        assert(fsm.is_debounced_down());
        // Resume LOW and hit long press at 100 + 850 = 950ms
        assert(fsm.tick(true, 565).gesture == ButtonGesture::NONE);
        assert(fsm.tick(true, 950).gesture == ButtonGesture::LONG_PRESS);

        // 31b. ButtonFsm: 250ms post-long cooldown suppresses bounce remake
        assert(fsm.tick(false, 1000).gesture == ButtonGesture::NONE);
        assert(fsm.tick(false, 1070).gesture == ButtonGesture::NONE); // debounced release -> cooldown starts
        assert(!fsm.is_debounced_down());
        // Bounce LOW 50ms into cooldown, hold 60ms, release
        assert(fsm.tick(true, 1120).gesture == ButtonGesture::NONE);
        assert(fsm.tick(true, 1170).gesture == ButtonGesture::NONE); // ignored until release
        assert(fsm.tick(false, 1180).gesture == ButtonGesture::NONE);
        assert(fsm.tick(false, 1250).gesture == ButtonGesture::NONE);
        // Wait past 370ms multi-click window to confirm zero stray press
        assert(fsm.tick(false, 1700).gesture == ButtonGesture::NONE);

        // 31c. ButtonFsm: no phantom LONG_PRESS when button is already released on late poll
        fp::ButtonFsm fsm_late;
        assert(fsm_late.tick(true, 0).gesture == ButtonGesture::NONE);
        assert(fsm_late.tick(true, 50).gesture == ButtonGesture::NONE);
        assert(fsm_late.is_debounced_down());
        assert(fsm_late.tick(false, 950).gesture == ButtonGesture::NONE);
        assert(fsm_late.tick(false, 1020).gesture == ButtonGesture::NONE);
        assert(fsm_late.tick(false, 1400).gesture == ButtonGesture::SHORT_PRESS);

        // 31d. ButtonFsm: instant 0ms 1x when multi-click disabled
        fp::ButtonFsm fsm_single;
        fsm_single.set_multi_click_enabled(false);
        assert(fsm_single.tick(true, 0).gesture == ButtonGesture::NONE);
        assert(fsm_single.tick(true, 45).gesture == ButtonGesture::NONE);
        assert(fsm_single.tick(false, 100).gesture == ButtonGesture::NONE);
        assert(fsm_single.tick(false, 170).gesture == ButtonGesture::SHORT_PRESS);

        // 31e. ButtonFsm: 2x when multi-click enabled
        fp::ButtonFsm fsm_multi;
        fsm_multi.set_multi_click_enabled(true);
        assert(fsm_multi.tick(true, 0).gesture == ButtonGesture::NONE);
        assert(fsm_multi.tick(true, 45).gesture == ButtonGesture::NONE);
        assert(fsm_multi.tick(false, 100).gesture == ButtonGesture::NONE);
        assert(fsm_multi.tick(false, 170).gesture == ButtonGesture::NONE); // waiting for 2nd tap
        assert(fsm_multi.pending_clicks() == 1);
        assert(fsm_multi.tick(true, 260).gesture == ButtonGesture::NONE);
        assert(fsm_multi.tick(true, 305).gesture == ButtonGesture::NONE);
        assert(fsm_multi.tick(false, 350).gesture == ButtonGesture::NONE);
        assert(fsm_multi.tick(false, 420).gesture == ButtonGesture::DOUBLE_PRESS);

        // 31f. ButtonFsm: stuck-LOW latch at 10s
        fp::ButtonFsm fsm_stuck;
        assert(fsm_stuck.tick(true, 0).gesture == ButtonGesture::NONE);
        assert(fsm_stuck.tick(true, 50).gesture == ButtonGesture::NONE);
        assert(fsm_stuck.tick(true, 900).gesture == ButtonGesture::LONG_PRESS);
        assert(!fsm_stuck.is_stuck_low());
        assert(fsm_stuck.tick(true, 10000).gesture == ButtonGesture::NONE);
        assert(fsm_stuck.is_stuck_low());
        // Release clears latch without emitting a phantom press
        assert(fsm_stuck.tick(false, 10200).gesture == ButtonGesture::NONE);
        assert(fsm_stuck.tick(false, 10270).gesture == ButtonGesture::NONE);
        assert(!fsm_stuck.is_stuck_low());

        // 31g. IcsParser caps 150-byte UTF-8 SUMMARY to <=120 bytes & round-trips Storage
        std::string long_utf8;
        for (int i = 0; i < 75; ++i) long_utf8 += "\xC3\xA1"; // 75 * 2 = 150 bytes of 'á'
        assert(long_utf8.size() == 150);
        std::string ics_long =
            "BEGIN:VCALENDAR\r\n"
            "BEGIN:VEVENT\r\n"
            "DTSTART:20261225T090000Z\r\n"
            "SUMMARY:" + long_utf8 + "\r\n"
            "END:VEVENT\r\n"
            "END:VCALENDAR\r\n";
        auto parsed_long = IcsParser::parse(ics_long, 20261220, "");
        assert(parsed_long.size() == 1);
        assert(parsed_long[0].title.size() <= 120);
        assert(parsed_long[0].title.size() % 2 == 0); // Valid UTF-8 boundary (no split 2-byte char)
        std::vector<DeadlineItem> rt_dls;
        assert(Storage::deserialize_deadlines(Storage::serialize_deadlines(parsed_long), rt_dls));
        assert(rt_dls.size() == 1 && rt_dls[0].title == parsed_long[0].title);

        // 31h. Legacy ZEN_BREAK reaching 0s calls complete_break_block() and exits ZEN_BREAK
        MockHAL p0_hal;
        p0_hal.epoch = 1765735200ULL;
        p0_hal.dt = {2026, 12, 30, 19, 0, 0, 2};
        AppController p0_app(p0_hal);
        p0_app.init(false);
        assert(!p0_hal.multi_click_enabled); // Disabled on IDLE
        p0_app.start_focus();
        p0_hal.epoch += 25 * 60 + 1;
        p0_app.tick();
        assert(p0_app.state().screen == ScreenMode::POMODORO_BREAK);
        p0_app.mutable_state().screen = ScreenMode::ZEN_BREAK;
        p0_hal.epoch += p0_app.state().remaining_seconds + 5;
        p0_app.tick();
        assert(p0_app.state().screen == ScreenMode::POMODORO_FOCUS);
        assert(p0_app.consume_flash_alert());

        // 31i. DONE_OK / DONE_ERROR dismiss does NOT fall through to underlying screen
        p0_app.update_tasks({
            {1, "T1", false, 0, "SO", 2, ""},
            {2, "T2", false, 0, "DB", 2, ""}
        });
        p0_app.mutable_state().screen = ScreenMode::TASKS;
        p0_app.mutable_state().selected_task_idx = 0;
        p0_hal.sync_should_succeed = false;
        assert(!p0_app.trigger_sync_now(true));
        assert(p0_app.sync_stage() == SyncStage::DONE_ERROR);
        assert(!p0_hal.multi_click_enabled); // 0ms instant dismiss
        p0_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        assert(p0_app.sync_stage() == SyncStage::NONE);
        assert(p0_app.state().screen == ScreenMode::TASKS);
        assert(p0_app.state().selected_task_idx == 0); // Did NOT advance to T2!

        p0_app.mutable_state().screen = ScreenMode::IDLE;
        p0_hal.sync_should_succeed = true;
        assert(p0_app.trigger_sync_now(true));
        assert(p0_app.sync_stage() == SyncStage::DONE_OK);
        p0_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        assert(p0_app.sync_stage() == SyncStage::NONE);
        assert(p0_app.state().screen == ScreenMode::IDLE); // Did NOT open MENU!

        // 31j. Pomodoro cancel within <60s via Pause -> EXIT_OR_FINISH cancels cleanly without CONFIRM_ABANDON or penalty
        int ab_before = p0_app.stats().total_abandoned;
        p0_app.start_focus();
        p0_hal.epoch += 45;
        p0_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS}); // Pause
        while (p0_app.current_pause_action() != PauseAction::EXIT_OR_FINISH) {
            p0_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        }
        p0_app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        assert(p0_app.state().screen == ScreenMode::IDLE);
        assert(p0_app.stats().total_abandoned == ab_before);

        // 31k. Low-battery WEB_CONFIG (active=false) never uses WIFI_PORTAL, syncs last_tick_epoch & auto-exits at 15s
        struct LowBatHAL : public MockHAL {
            NetworkInfo start_web_portal() override {
                web_on = false;
                return {false, false, "", "", "", "", ""};
            }
            NetworkInfo get_network_info() override {
                return {false, false, "", "", "", "", ""};
            }
        };
        LowBatHAL lb_hal;
        lb_hal.epoch = 1765735200ULL;
        lb_hal.dt = {2026, 12, 30, 19, 15, 0, 2};
        AppController lb_app(lb_hal);
        lb_app.init(false);
        lb_app.begin_web_portal_connect();
        assert(lb_app.state().web_connecting == true);
        lb_app.tick(); // must stay connecting while dirty
        assert(lb_app.state().web_connecting == true);
        bool lb_full = false;
        assert(lb_app.consume_render_request(lb_full) && lb_full == true);
        lb_app.tick();
        assert(lb_app.state().web_connecting == false);
        assert(lb_app.state().screen == ScreenMode::WEB_CONFIG);
        assert(lb_app.state().last_tick_epoch == lb_app.state().web_started_epoch);
        assert(lb_app.recommended_power_hint() != PowerHint::WIFI_PORTAL);
        assert(!lb_hal.multi_click_enabled);
        Canvas1Bit lb_canvas;
        UiRenderer::render(lb_app, lb_canvas);
        // Auto-exits after 15s
        lb_hal.epoch += 15;
        lb_app.tick();
        assert(lb_app.state().screen == ScreenMode::IDLE);
        // Exits immediately on any press
        lb_app.toggle_web_portal();
        assert(lb_app.state().screen == ScreenMode::WEB_CONFIG);
        lb_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        assert(lb_app.state().screen == ScreenMode::IDLE);

        // 31l. start_warmup() skips done tasks, continue_from_warmup(<=5m) credits pomodoro & flash
        p0_app.update_tasks({
            {1, "Done task", true, 1, "A", 1, ""},
            {2, "Open task", false, 0, "B", 2, ""}
        });
        p0_app.mutable_state().selected_task_idx = 0;
        p0_app.start_warmup();
        assert(p0_app.state().selected_task_idx == 1);
        AppConfig wcfg = p0_app.config();
        wcfg.profiles[wcfg.active_profile_idx].focus_min = 5;
        p0_app.update_config(wcfg);
        p0_hal.epoch += 5 * 60 + 1;
        p0_app.tick();
        assert(p0_app.state().screen == ScreenMode::WARMUP_DONE);
        assert(p0_app.consume_flash_alert());
        int sess_after_warmup = p0_app.stats().total_sessions;
        int min_after_warmup = p0_app.stats().total_minutes;
        p0_app.continue_from_warmup();
        assert(p0_app.state().screen == ScreenMode::POMODORO_BREAK);
        assert(p0_app.tasks()[1].completed_pomodoros == 1);
        assert(p0_app.consume_flash_alert());
        assert(p0_app.stats().total_sessions == sess_after_warmup); // No double count
        assert(p0_app.stats().total_minutes == min_after_warmup);   // No double count

        // 31m. CONFIRM_ABANDON renders Flowtime copy without crash
        p0_app.start_flowtime(0);
        p0_hal.epoch += 10 * 60;
        p0_app.tick();
        p0_app.request_abandon_or_cancel();
        assert(p0_app.state().screen == ScreenMode::CONFIRM_ABANDON);
        assert(!p0_hal.multi_click_enabled);
        UiRenderer::render(p0_app, lb_canvas);
        p0_app.cancel_session();

        // 31n. record_abandoned_session sorts history before evicting oldest day
        AppStats hst = p0_app.stats();
        hst.history.clear();
        hst.history.push_back({20261229, 1, 1, 25, 0}); // deliberately out of order (newer first)
        for (uint32_t d = 20261201; d <= 20261213; ++d) {
            hst.history.push_back({d, 0, 1, 25, 0});
        }
        assert(hst.history.size() == 14);
        p0_app.update_stats(hst);
        p0_hal.dt = {2026, 12, 30, 20, 0, 0, 2};
        p0_app.start_focus();
        p0_hal.epoch += 61;
        p0_app.request_abandon_or_cancel();
        p0_app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
        bool saw_dec01 = false, saw_dec29 = false, saw_dec30 = false;
        for (const auto& r : p0_app.stats().history) {
            if (r.day_key == 20261201) saw_dec01 = true;
            if (r.day_key == 20261229) saw_dec29 = true;
            if (r.day_key == 20261230) saw_dec30 = true;
        }
        assert(!saw_dec01 && saw_dec29 && saw_dec30);
    }

    // 32. Phase 2: WebApi state contract, new actions, field-specific Spanish validation, CSRF (403) & size limit (413)
    {
        MockHAL w_hal;
        w_hal.epoch = 1765735200ULL;
        w_hal.dt = {2026, 12, 31, 10, 0, 0, 3};
        AppController w_app(w_hal);
        w_app.init(false);
        AppConfig wc = w_app.config();
        wc.wifi_ssid = "StudyWiFi";
        wc.ical_url = "https://example.com/cal.ics";
        wc.tasks_sync_url = "https://script.google.com/macros/s/TEST/exec";
        w_app.update_config(wc);
        w_hal.tasks_response = "{\"results\":[{\"id\":\"g1\",\"content\":\"Leer cap 5\",\"labels\":[\"SO\"],\"checked\":false,\"priority\":2}]}";
        w_app.update_tasks({
            {1, "Tarea 0", false, 0, "SO", 2, ""},
            {2, "Tarea 1", false, 1, "DB", 3, ""}
        });

        // 32a. GET /api/state exposes Phase 2 fields
        w_app.toggle_web_portal();
        auto st0 = WebApi::handle_request(w_app, "GET", "/api/state", "");
        assert(st0.status_code == 200);
        assert(st0.body.find("\"screen\":\"WEB_CONFIG\"") != std::string::npos);
        assert(st0.body.find("\"selected_task_idx\":0") != std::string::npos);
        assert(st0.body.find("\"ap_mode\":true") != std::string::npos);
        assert(st0.body.find("\"web_timeout_min\":5") != std::string::npos);
        assert(st0.body.find("\"has_synced\":false") != std::string::npos);
        assert(st0.body.find("\"last_sync_ntp_ok\":false") != std::string::npos);
        assert(st0.body.find("\"last_sync_ics_ok\":false") != std::string::npos);
        assert(st0.body.find("\"last_sync_tasks_ok\":false") != std::string::npos);

        // 32b. select_task (valid, out-of-range, missing index)
        auto sel_ok = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"select_task\",\"index\":1}");
        assert(sel_ok.status_code == 200);
        assert(sel_ok.body.find("\"ok\":true") != std::string::npos);
        assert(sel_ok.body.find("\"selected_task_idx\":1") != std::string::npos);
        assert(w_app.state().selected_task_idx == 1);

        auto sel_oob = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"select_task\",\"index\":99}");
        assert(sel_oob.status_code == 400);
        assert(sel_oob.body.find("rango") != std::string::npos);

        auto sel_neg = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"select_task\",\"index\":-1}");
        assert(sel_neg.status_code == 400);

        auto sel_missing = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"select_task\"}");
        assert(sel_missing.status_code == 400);

        // 32c. keepalive & automatic POST keepalive reset web_started_epoch
        uint64_t ep_before = w_app.state().web_started_epoch;
        w_hal.epoch += 90;
        auto ka = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"keepalive\"}");
        assert(ka.status_code == 200);
        assert(w_app.state().web_started_epoch == ep_before + 90);

        w_hal.epoch += 60;
        auto tasks_ok = WebApi::handle_request(
            w_app, "POST", "/api/tasks",
            "[{\"id\":1,\"title\":\"Tarea 0\",\"done\":false},{\"id\":2,\"title\":\"Tarea 1\",\"done\":false}]");
        assert(tasks_ok.status_code == 200);
        assert(w_app.state().web_started_epoch == ep_before + 150);

        // 32d. sync_now returns per-subsystem booleans & updates /api/state
        w_hal.epoch += 30;
        auto sync_ok = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"sync_now\"}");
        assert(sync_ok.status_code == 200);
        assert(sync_ok.body.find("\"ok\":true") != std::string::npos);
        assert(sync_ok.body.find("\"ntp_ok\":true") != std::string::npos);
        assert(sync_ok.body.find("\"ics_ok\":true") != std::string::npos);
        assert(sync_ok.body.find("\"tasks_ok\":true") != std::string::npos);
        assert(sync_ok.body.find("\"ap_mode\":true") != std::string::npos);
        assert(w_app.state().web_started_epoch == ep_before + 180);

        auto st1 = WebApi::handle_request(w_app, "GET", "/api/state", "");
        assert(st1.body.find("\"has_synced\":true") != std::string::npos);
        assert(st1.body.find("\"last_sync_ntp_ok\":true") != std::string::npos);
        assert(st1.body.find("\"last_sync_ics_ok\":true") != std::string::npos);
        assert(st1.body.find("\"last_sync_tasks_ok\":true") != std::string::npos);

        w_hal.sync_should_succeed = false;
        auto sync_fail = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"sync_now\"}");
        assert(sync_fail.status_code == 502);
        assert(sync_fail.body.find("\"ok\":false") != std::string::npos);
        assert(sync_fail.body.find("\"ntp_ok\":false") != std::string::npos);
        assert(sync_fail.body.find("\"ics_ok\":false") != std::string::npos);
        assert(sync_fail.body.find("\"tasks_ok\":false") != std::string::npos);
        w_hal.sync_should_succeed = true;

        // 32e. close_portal exits WEB_CONFIG to IDLE & hibernate action works
        auto cp = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"close_portal\"}");
        assert(cp.status_code == 200);
        assert(w_app.state().screen == ScreenMode::IDLE);
        assert(!w_hal.web_on);

        auto hib = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"hibernate\"}");
        assert(hib.status_code == 200);
        assert(w_app.state().screen == ScreenMode::HIBERNATE);
        auto st_hib = WebApi::handle_request(w_app, "GET", "/api/state", "");
        assert(st_hib.body.find("\"screen\":\"HIBERNATE\"") != std::string::npos);

        // 32f. Field-specific Spanish validation errors
        auto bad_ical = WebApi::handle_request(w_app, "POST", "/api/config", "{\"ical_url\":\"http://insecure.example/a.ics\"}");
        assert(bad_ical.status_code == 400);
        assert(bad_ical.body.find("ical_url debe empezar por https:// o webcal://") != std::string::npos);

        auto bad_tasks_url = WebApi::handle_request(w_app, "POST", "/api/config", "{\"tasks_sync_url\":\"http://insecure.example/exec\"}");
        assert(bad_tasks_url.status_code == 400);
        assert(bad_tasks_url.body.find("tasks_sync_url debe empezar por https://") != std::string::npos);

        std::string long_ssid(33, 'W');
        auto bad_ssid = WebApi::handle_request(w_app, "POST", "/api/config", "{\"wifi_ssid\":\"" + long_ssid + "\"}");
        assert(bad_ssid.status_code == 400);
        assert(bad_ssid.body.find("wifi_ssid demasiado largo") != std::string::npos);

        std::string many_profiles = "{\"profiles\":[";
        for (int i = 0; i < 9; ++i) {
            if (i > 0) many_profiles += ",";
            many_profiles += "{\"name\":\"P\",\"focus_min\":25,\"short_break_min\":5,\"long_break_min\":15,\"cycles_before_long\":4}";
        }
        many_profiles += "]}";
        auto bad_prof = WebApi::handle_request(w_app, "POST", "/api/config", many_profiles);
        assert(bad_prof.status_code == 400);
        assert(bad_prof.body.find("perfiles") != std::string::npos);

        std::string long_title(121, 'A');
        auto bad_task = WebApi::handle_request(w_app, "POST", "/api/tasks", "[{\"id\":1,\"title\":\"" + long_title + "\"}]");
        assert(bad_task.status_code == 400);
        assert(bad_task.body.find("120 bytes") != std::string::npos);

        auto bad_dl = WebApi::handle_request(w_app, "POST", "/api/deadlines", "[{\"id\":1,\"title\":\"Examen\",\"target_day_key\":20261345}]");
        assert(bad_dl.status_code == 400);
        assert(bad_dl.body.find("Fecha de entrega inv") != std::string::npos);

        auto bad_q = WebApi::handle_request(w_app, "POST", "/api/quotes", "[]");
        assert(bad_q.status_code == 400);
        assert(bad_q.body.find("al menos una frase") != std::string::npos);

        // 32g. CSRF rejection (403) & payload size limit (413)
        RequestMeta no_csrf{"", "http://evil.example", "192.168.4.1", "application/json", ""};
        auto csrf_403 = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"keepalive\"}", no_csrf);
        assert(csrf_403.status_code == 403);

        RequestMeta missing_all{"", "", "", "", ""};
        auto csrf_missing = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"keepalive\"}", missing_all);
        assert(csrf_missing.status_code == 403);

        RequestMeta valid_hdr{"1", "", "", "application/json", ""};
        auto csrf_ok_hdr = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"keepalive\"}", valid_hdr);
        assert(csrf_ok_hdr.status_code == 200);

        RequestMeta valid_origin{"", "http://192.168.4.1", "192.168.4.1", "application/json; charset=utf-8", ""};
        auto csrf_ok_orig = WebApi::handle_request(w_app, "POST", "/api/action", "{\"action\":\"keepalive\"}", valid_origin);
        assert(csrf_ok_orig.status_code == 200);

        // GET does not require CSRF header
        auto get_no_csrf = WebApi::handle_request(w_app, "GET", "/api/state", "", missing_all);
        assert(get_no_csrf.status_code == 200);

        // 413 payload too large
        std::string huge(65537, 'x');
        auto too_large = WebApi::handle_request(w_app, "POST", "/api/tasks", huge, valid_hdr);
        assert(too_large.status_code == 413);

        // Low-battery WEB_CONFIG (!active) does NOT extend 15s banner timeout on keepalive
        struct LbWebHAL : public MockHAL {
            NetworkInfo start_web_portal() override {
                web_on = false;
                return {false, false, "", "", "", "", ""};
            }
            NetworkInfo get_network_info() override {
                return {false, false, "", "", "", "", ""};
            }
        };
        LbWebHAL lb_web_hal;
        lb_web_hal.epoch = 1765735200ULL;
        AppController lb_web_app(lb_web_hal);
        lb_web_app.init(false);
        lb_web_app.toggle_web_portal();
        uint64_t lb_start = lb_web_app.state().web_started_epoch;
        lb_web_hal.epoch += 10;
        lb_web_app.touch_web_activity();
        assert(lb_web_app.state().web_started_epoch == lb_start);
    }

    // 33. Phase 3: TaskSyncParser error rejection, decoupled sync, Tasks merge safety,
    //     empty-SSID nightly sync skip, STA PIN auth, BatteryFilter dip recovery, leap-year day_key
    {
        // 33a. TaskSyncParser rejects Apps Script error payloads even with HTTP 200 / extra keys
        std::vector<TaskItem> parsed_err;
        assert(!TaskSyncParser::parse("{\"error\":\"unauthorized\"}", parsed_err));
        assert(parsed_err.empty());
        assert(!TaskSyncParser::parse("{\"error\":\"quota\",\"results\":[]}", parsed_err));
        assert(!TaskSyncParser::parse("{\"results\":[],\"error\":\"forbidden\"}", parsed_err));

        // 33b. Decoupled sync: ICS succeeds + Tasks fails -> ICS deadlines STILL applied
        struct DetailedMockHAL : public MockHAL {
            SyncResult next_result;
            NetworkInfo custom_net;
            bool use_custom_net = false;
            bool fs_ok = true;
            int detailed_calls = 0;

            bool storage_ready() const override { return fs_ok; }
            NetworkInfo start_web_portal() override {
                web_on = true;
                return use_custom_net ? custom_net : MockHAL::start_web_portal();
            }
            NetworkInfo get_network_info() override {
                return use_custom_net ? custom_net : MockHAL::get_network_info();
            }
            SyncResult run_sync_detailed(const std::string&, const std::string&,
                                         const std::string&, const std::string&,
                                         const std::vector<std::string>& completed_sync_ids,
                                         std::function<void(SyncStage)> progress_cb) override {
                detailed_calls++;
                last_completed_sync_ids = completed_sync_ids;
                if (progress_cb) {
                    progress_cb(SyncStage::WIFI);
                    progress_cb(SyncStage::NTP);
                    progress_cb(SyncStage::FETCHING);
                }
                return next_result;
            }
        };

        DetailedMockHAL d_hal;
        d_hal.epoch = 1765735200ULL;
        d_hal.dt = {2026, 12, 31, 10, 0, 0, 3};
        AppController d_app(d_hal);
        d_app.init(false);
        AppConfig dc = d_app.config();
        dc.wifi_ssid = "UniWiFi";
        dc.ical_url = "https://example.com/cal.ics";
        dc.tasks_sync_url = "https://script.google.com/macros/s/TEST/exec";
        d_app.update_config(dc);
        d_app.update_tasks({{1, "Keep Me", false, 2, "SO", 3, "t1"}});

        d_hal.next_result = {};
        d_hal.next_result.wifi_ok = true;
        d_hal.next_result.ntp_ok = true;
        d_hal.next_result.ics_requested = true;
        d_hal.next_result.ics_ok = true;
        d_hal.next_result.tasks_requested = true;
        d_hal.next_result.tasks_ok = true; // Simulate HTTP 200 {"error":"unauthorized"}
        d_hal.next_result.ics_raw =
            "BEGIN:VCALENDAR\r\n"
            "BEGIN:VEVENT\r\n"
            "DTSTART:20270115T090000Z\r\n"
            "SUMMARY:Examen Parcial SO\r\n"
            "END:VEVENT\r\n"
            "END:VCALENDAR\r\n";
        d_hal.next_result.tasks_raw = "{\"error\":\"unauthorized\"}";

        assert(!d_app.trigger_sync_now(true));
        assert(d_app.last_sync_ntp_ok());
        assert(d_app.last_sync_ics_ok());
        assert(!d_app.last_sync_tasks_ok());
        assert(d_app.last_sync_error() == "Error Google Tasks");
        assert(d_app.sync_stage() == SyncStage::DONE_ERROR);
        // ICS deadline STILL applied even though Tasks failed!
        bool found_ics_dl = false;
        for (const auto& d : d_app.deadlines()) {
            if (d.title == "Examen Parcial SO" && d.from_ics) found_ics_dl = true;
        }
        assert(found_ics_dl);
        // Existing task preserved untouched on Tasks parse error
        assert(d_app.tasks().size() == 1 && d_app.tasks()[0].title == "Keep Me");
        // Render DONE_ERROR with last_sync_error() & IDLE with storage_ok()==false
        Canvas1Bit p3_canvas;
        UiRenderer::render(d_app, p3_canvas);
        d_app.on_button({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        d_hal.fs_ok = false;
        assert(!d_app.storage_ok());
        UiRenderer::render(d_app, p3_canvas);
        d_hal.fs_ok = true;

        // 33c. Google Tasks merge preserves local done=true past 12-ID cap and pomodoro counts
        std::vector<TaskItem> many_tasks;
        for (int i = 1; i <= 15; ++i) {
            TaskItem t;
            t.id = static_cast<uint32_t>(i);
            t.title = "Task " + std::to_string(i);
            t.done = true; // All 15 completed locally (>12-ID cap)
            t.completed_pomodoros = (i == 13) ? 2 : 0;
            t.target_pomodoros = (i == 13) ? 4 : 0;
            t.sync_id = "id" + std::to_string(i);
            many_tasks.push_back(t);
        }
        // Task 16: undone synced task with progress, absent from remote payload (e.g. >20 cap)
        many_tasks.push_back({16, "Capped Progress", false, 3, "BD", 5, "id16"});
        d_app.update_tasks(many_tasks);

        d_hal.next_result = {};
        d_hal.next_result.wifi_ok = true;
        d_hal.next_result.ntp_ok = true;
        d_hal.next_result.ics_requested = true;
        d_hal.next_result.ics_ok = true;
        d_hal.next_result.tasks_requested = true;
        d_hal.next_result.tasks_ok = true;
        // Remote still returns id13 (not pushed due to 12-ID cap) as checked:false; id14..id16 absent
        d_hal.next_result.tasks_raw =
            "{\"results\":[{\"id\":\"id13\",\"content\":\"Task 13\",\"checked\":false,\"priority\":1}]}";
        assert(d_app.trigger_sync_now(false));
        bool found_13 = false, found_14 = false, found_16 = false;
        for (const auto& t : d_app.tasks()) {
            if (t.sync_id == "id13") {
                found_13 = true;
                assert(t.done == true);                // NOT reverted to false!
                assert(t.completed_pomodoros == 2);    // Metadata preserved
                assert(t.target_pomodoros == 4);
            } else if (t.sync_id == "id14") {
                found_14 = true;
                assert(t.done == true);                // Unpushed beyond 12-ID cap kept!
            } else if (t.sync_id == "id16") {
                found_16 = true;
                assert(!t.done && t.completed_pomodoros == 3); // Capped task with progress kept!
            }
        }
        assert(found_13 && found_14 && found_16);

        // 33d. Nightly sync skipped when wifi_ssid.empty()
        d_hal.detailed_calls = 0;
        dc.wifi_ssid.clear();
        dc.nightly_sync_enabled = true;
        dc.nightly_sync_hour = 4;
        d_app.update_config(dc);
        d_app.mutable_state().last_nightly_sync_day_key = 0;
        d_app.mutable_state().screen = ScreenMode::IDLE;
        d_hal.dt = {2026, 12, 31, 5, 0, 0, 3};
        d_hal.epoch += 60;
        d_app.tick();
        assert(d_hal.detailed_calls == 0);

        // 33e. STA session PIN auth in WebApi (401 missing/wrong, 200 valid, bypassed in AP mode)
        d_hal.use_custom_net = true;
        d_hal.custom_net = {true, false, "UniWiFi", "", "192.168.1.42", "http://192.168.1.42", "K7M4P9"};
        d_app.toggle_web_portal();
        assert(WebApi::requires_pin(d_app));
        // Render WEB_CONFIG STA with PIN card
        UiRenderer::render(d_app, p3_canvas);

        RequestMeta no_pin{"1", "", "", "application/json", ""};
        auto r_root = WebApi::handle_request(d_app, "GET", "/", "", no_pin);
        assert(r_root.status_code == 200); // Portal HTML stays accessible so UI can prompt for PIN

        auto r_401_get = WebApi::handle_request(d_app, "GET", "/api/state", "", no_pin);
        assert(r_401_get.status_code == 401);
        assert(r_401_get.body.find("\"pin_required\":true") != std::string::npos);

        RequestMeta wrong_pin{"1", "", "", "application/json", "WRONG1"};
        auto r_401_post = WebApi::handle_request(d_app, "POST", "/api/action", "{\"action\":\"keepalive\"}", wrong_pin);
        assert(r_401_post.status_code == 401);
        assert(r_401_post.body.find("\"pin_required\":true") != std::string::npos);

        RequestMeta bad_backup = wrong_pin;
        auto r_401_backup = WebApi::handle_request(d_app, "POST", "/api/backup", "{}", bad_backup);
        assert(r_401_backup.status_code == 401);

        RequestMeta ok_pin{"1", "", "", "application/json", "K7M4P9"};
        auto r_200_get = WebApi::handle_request(d_app, "GET", "/api/state", "", ok_pin);
        assert(r_200_get.status_code == 200);
        auto r_200_post = WebApi::handle_request(d_app, "POST", "/api/action", "{\"action\":\"keepalive\"}", ok_pin);
        assert(r_200_post.status_code == 200);

        // Bypassed in AP mode even if portal_pin is non-empty
        d_hal.custom_net = {true, true, "FocusPaper-Setup", "pw1234", "192.168.4.1", "http://192.168.4.1", "K7M4P9"};
        d_app.close_web_portal();
        d_app.toggle_web_portal();
        assert(!WebApi::requires_pin(d_app));
        auto r_ap_ok = WebApi::handle_request(d_app, "GET", "/api/state", "", no_pin);
        assert(r_ap_ok.status_code == 200);

        // 33f. BatteryFilter recovers upward after an initial noisy dip (3 consecutive samples > +0.025V)
        BatteryFilter::State rec_st;
        int rec_pct = 0;
        float rec_v = 0.0f;
        BatteryFilter::update(rec_st, 3.74f, rec_pct, rec_v); // Single noisy dip -> 20%
        assert(rec_pct == 20);
        BatteryFilter::update(rec_st, 3.82f, rec_pct, rec_v); // 1st higher (+0.08V < +0.09V)
        assert(rec_pct == 20);
        BatteryFilter::update(rec_st, 3.82f, rec_pct, rec_v); // 2nd higher
        assert(rec_pct == 20);
        BatteryFilter::update(rec_st, 3.82f, rec_pct, rec_v); // 3rd higher -> steps upward smoothly!
        assert(rec_pct > 20 && rec_v > 3.74f);
        int mid_pct = rec_pct;
        BatteryFilter::update(rec_st, 3.82f, rec_pct, rec_v); // Continues converging upward
        assert(rec_pct >= mid_pct && rec_v > 3.78f);

        // 33g. Storage exact calendar day validation (leap years) & malformed skip_value rejection
        std::vector<DeadlineItem> test_dls;
        assert(!Storage::deserialize_deadlines(
            "[{\"id\":1,\"title\":\"Bad Feb\",\"target_day_key\":20260231}]", test_dls));
        assert(!Storage::deserialize_deadlines(
            "[{\"id\":1,\"title\":\"Non Leap\",\"target_day_key\":20260229}]", test_dls));
        assert(Storage::deserialize_deadlines(
            "[{\"id\":1,\"title\":\"Leap Day\",\"target_day_key\":20240229}]", test_dls));
        assert(test_dls.size() == 1 && test_dls[0].target_day_key == 20240229U);
        assert(!Storage::deserialize_deadlines(
            "[{\"id\":1,\"title\":\"Bad Extra\",\"target_day_key\":20261225,\"extra\":{\"a\":}}]", test_dls));
    }

    std::cout << "[OK] All FocusPaper tests (Wave 1 + Wave 2: Menu2, Tasks, ZenBreak, BonsaiSeasons, FlashAlert, ICS Filter+RRULE, Storage) passed!\n";
    return 0;
}
