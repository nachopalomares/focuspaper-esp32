#include "core/app_controller.h"
#include "config_pins.h"
#include "core/ics_parser.h"
#include "core/storage.h"
#include <algorithm>

AppController::AppController(IPlatformHAL& hal) : hal_(hal) {}

void AppController::init(bool restored_from_deep_sleep) {
    Storage::load_all(hal_, config_, tasks_, deadlines_, quotes_, stats_);
    datetime_ = hal_.get_datetime();
    sensors_ = hal_.read_sensors();
    uint64_t now = hal_.get_epoch_seconds();
    last_activity_epoch_ = now;

    if (!restored_from_deep_sleep || state_.last_tick_epoch == 0) {
        state_.screen = ScreenMode::IDLE;
        state_.remaining_seconds = config_.current_profile().focus_min * 60;
        state_.total_block_seconds = state_.remaining_seconds;
        state_.flow_elapsed_seconds = 0;
        state_.return_to_flowtime = false;
        state_.current_cycle = 1;
        state_.is_long_break = false;
        state_.menu_idx = 0;
        state_.last_tick_epoch = now;
        state_.last_idle_refresh_epoch = now;
        state_.last_rendered_minute = datetime_.minute;
        state_.partial_refresh_count = 0;
        pick_quote_for_tone(false);
        mark_dirty(true);
    } else {
        advance_elapsed(now);
    }
    clamp_indices();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::clamp_indices() {
    if (quotes_.empty()) quotes_ = Storage::default_quotes();
    if (state_.active_quote_idx < 0 || state_.active_quote_idx >= static_cast<int>(quotes_.size())) {
        state_.active_quote_idx = 0;
    }
    if (tasks_.empty()) state_.selected_task_idx = 0;
    else if (state_.selected_task_idx < 0 || state_.selected_task_idx >= static_cast<int>(tasks_.size())) {
        state_.selected_task_idx = 0;
    }
    if (deadlines_.empty()) state_.selected_deadline_idx = 0;
    else if (state_.selected_deadline_idx < 0 || state_.selected_deadline_idx >= static_cast<int>(deadlines_.size())) {
        state_.selected_deadline_idx = 0;
    }
    if (state_.menu_idx < 0 || state_.menu_idx >= MENU_ITEM_COUNT) state_.menu_idx = 0;
}

void AppController::mark_dirty(bool force_full) {
    state_.dirty = true;
    if (force_full) state_.force_full_refresh = true;
}

bool AppController::consume_render_request(bool& out_full_refresh) {
    if (!state_.dirty) return false;
    bool full = state_.force_full_refresh ||
                (state_.partial_refresh_count >= DisplaySpec::FULL_REFRESH_EVERY_N_PARTIALS);
    out_full_refresh = full;
    if (full) state_.partial_refresh_count = 0;
    else      state_.partial_refresh_count++;
    state_.dirty = false;
    state_.force_full_refresh = false;
    return true;
}

void AppController::activate_menu_item() {
    switch (state_.menu_idx) {
        case 0: start_focus(); break;
        case 1: start_warmup(); break;
        case 2: start_flowtime(0); break;
        case 3:
            state_.screen = ScreenMode::TASKS;
            state_.selected_task_idx = 0;
            mark_dirty(false);
            break;
        case 4:
            state_.screen = ScreenMode::POMODORO_EDIT;
            state_.edit_field_idx = 0;
            mark_dirty(false);
            break;
        case 5:
            state_.screen = ScreenMode::DEADLINES;
            state_.selected_deadline_idx = 0;
            mark_dirty(false);
            break;
        case 6:
            state_.screen = ScreenMode::STATS;
            mark_dirty(false);
            break;
        case 7:
            toggle_web_portal();
            break;
        case 8:
        default:
            state_.screen = ScreenMode::IDLE;
            mark_dirty(false);
            break;
    }
}

void AppController::on_button(ButtonEvent ev) {
    if (ev.gesture == ButtonGesture::NONE) return;

    uint64_t now = hal_.get_epoch_seconds();
    last_activity_epoch_ = now;
    datetime_ = hal_.get_datetime();
    sensors_ = hal_.read_sensors();

    // User's preferred ultra-natural 1-button ergonomics:
    // - 1x (short press)  = Navigate / Move / Cycle option
    // - L  (long press)   = Enter / Confirm / Start / Trigger action
    // - 2x (double press) = Back / Cancel / Quick secondary (next quote on Home)
    switch (state_.screen) {
        case ScreenMode::IDLE:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.screen = ScreenMode::MENU;
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                start_focus();
            } else if (ev.gesture == ButtonGesture::TRIPLE_PRESS) {
                trigger_sync_now();
            }
            // 2x is strictly Back/Exit everywhere; on IDLE you are already at root.
            break;

        case ScreenMode::MENU:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.menu_idx = (state_.menu_idx + 1) % MENU_ITEM_COUNT;
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                activate_menu_item();
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                state_.screen = ScreenMode::IDLE;
                mark_dirty(false);
            }
            break;

        case ScreenMode::TASKS:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                if (!tasks_.empty()) {
                    state_.selected_task_idx = (state_.selected_task_idx + 1) % static_cast<int>(tasks_.size());
                    mark_dirty(false);
                }
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                start_focus();
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                state_.screen = ScreenMode::MENU;
                mark_dirty(false);
            }
            break;

        case ScreenMode::POMODORO_EDIT:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                step_edit_field();
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                if (state_.edit_field_idx < 4) {
                    state_.edit_field_idx++;
                    mark_dirty(false);
                } else {
                    state_.edit_field_idx = 0;
                    start_focus();
                }
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                state_.edit_field_idx = 0;
                state_.screen = ScreenMode::MENU;
                mark_dirty(false);
            }
            break;

        case ScreenMode::DEADLINES:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                if (!deadlines_.empty()) {
                    state_.selected_deadline_idx = (state_.selected_deadline_idx + 1) % static_cast<int>(deadlines_.size());
                    mark_dirty(false);
                }
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                start_focus();
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                state_.screen = ScreenMode::MENU;
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::TRIPLE_PRESS) {
                trigger_sync_now();
            }
            break;

        case ScreenMode::STATS:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                cycle_profile();
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                toggle_web_portal();
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                state_.screen = ScreenMode::MENU;
                mark_dirty(false);
            }
            break;

        case ScreenMode::POMODORO_FOCUS:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                toggle_pause();
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                if (!tasks_.empty()) {
                    tasks_[state_.selected_task_idx].done = true;
                    Storage::save_tasks(hal_, tasks_);
                    for (size_t i = 0; i < tasks_.size(); ++i) {
                        if (!tasks_[i].done) {
                            state_.selected_task_idx = static_cast<int>(i);
                            break;
                        }
                    }
                    mark_dirty(false);
                }
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                request_abandon_or_cancel();
            }
            break;

        case ScreenMode::POMODORO_PAUSED:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                cycle_profile();
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                toggle_pause();
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                request_abandon_or_cancel();
            }
            break;

        case ScreenMode::CONFIRM_ABANDON:
            if (ev.gesture == ButtonGesture::LONG_PRESS || ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                confirm_abandon();
            } else if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                // 1x safely returns to studying!
                state_.screen = state_.abandon_return_screen;
                state_.last_tick_epoch = hal_.get_epoch_seconds();
                mark_dirty(false);
            }
            break;

        case ScreenMode::WARMUP_DONE:
            if (ev.gesture == ButtonGesture::LONG_PRESS) {
                continue_from_warmup();
            } else if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                start_flowtime(5);
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                cancel_session();
            }
            break;

        case ScreenMode::FLOWTIME_FOCUS:
        case ScreenMode::FLOWTIME_PAUSED:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                toggle_pause();
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                finish_flowtime();
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                cancel_session();
            }
            break;

        case ScreenMode::POMODORO_BREAK:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                next_quote();
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                skip_break();
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                cancel_session();
            }
            break;

        case ScreenMode::WEB_CONFIG:
            if (ev.gesture == ButtonGesture::LONG_PRESS || ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                toggle_web_portal();
            }
            break;
    }

    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::start_focus() {
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
    }
    const auto& p = config_.current_profile();
    state_.screen = ScreenMode::POMODORO_FOCUS;
    state_.return_to_flowtime = false;
    state_.is_warmup = false;
    state_.total_block_seconds = p.focus_min * 60;
    state_.remaining_seconds = state_.total_block_seconds;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = (state_.remaining_seconds + 59) / 60;
    state_.just_completed_block = false;
    state_.posture_alert_active = false;
    if (!tasks_.empty() && tasks_[state_.selected_task_idx].done) {
        for (size_t i = 0; i < tasks_.size(); ++i) {
            if (!tasks_[i].done) {
                state_.selected_task_idx = static_cast<int>(i);
                break;
            }
        }
    }
    mark_dirty(true);
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::start_warmup() {
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
    }
    state_.screen = ScreenMode::POMODORO_FOCUS;
    state_.return_to_flowtime = false;
    state_.is_warmup = true;
    state_.total_block_seconds = 5 * 60;
    state_.remaining_seconds = 5 * 60;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = 5;
    state_.just_completed_block = false;
    state_.posture_alert_active = false;
    mark_dirty(true);
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::continue_from_warmup() {
    const auto& p = config_.current_profile();
    int rem_min = (p.focus_min > 5) ? (p.focus_min - 5) : p.focus_min;
    state_.screen = ScreenMode::POMODORO_FOCUS;
    state_.is_warmup = false;
    state_.return_to_flowtime = false;
    state_.total_block_seconds = p.focus_min * 60;
    state_.remaining_seconds = rem_min * 60;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = rem_min;
    state_.just_completed_block = false;
    mark_dirty(true);
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::start_flowtime(int initial_minutes) {
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
    }
    state_.screen = ScreenMode::FLOWTIME_FOCUS;
    state_.return_to_flowtime = true;
    state_.is_warmup = false;
    state_.flow_elapsed_seconds = std::max(0, initial_minutes) * 60;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = std::max(0, initial_minutes);
    state_.just_completed_block = false;
    state_.posture_alert_active = false;
    if (!tasks_.empty() && tasks_[state_.selected_task_idx].done) {
        for (size_t i = 0; i < tasks_.size(); ++i) {
            if (!tasks_[i].done) {
                state_.selected_task_idx = static_cast<int>(i);
                break;
            }
        }
    }
    mark_dirty(true);
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

int AppController::flowtime_suggested_break_min() const {
    int mins = state_.flow_elapsed_seconds / 60;
    int brk = (mins + 2) / 5; // Proportional 1/5 break
    if (brk < 3) brk = 3;
    if (brk > 30) brk = 30;
    return brk;
}

void AppController::finish_flowtime() {
    if (state_.screen == ScreenMode::FLOWTIME_FOCUS) {
        advance_elapsed(hal_.get_epoch_seconds());
    }
    int elapsed_min = state_.flow_elapsed_seconds / 60;
    if (elapsed_min < 1) {
        cancel_session();
        return;
    }

    record_completed_session(elapsed_min);
    if (!tasks_.empty() && state_.selected_task_idx < static_cast<int>(tasks_.size())) {
        tasks_[state_.selected_task_idx].completed_pomodoros++;
        Storage::save_tasks(hal_, tasks_);
    }

    int break_min = flowtime_suggested_break_min();
    state_.return_to_flowtime = true;
    state_.is_long_break = (break_min >= 12);
    state_.screen = ScreenMode::POMODORO_BREAK;
    pick_quote_for_tone(true);
    state_.total_block_seconds = break_min * 60;
    state_.remaining_seconds = state_.total_block_seconds;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = break_min;
    state_.just_completed_block = true;
    sensors_ = hal_.read_sensors();
    mark_dirty(true);
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::toggle_pause() {
    uint64_t now = hal_.get_epoch_seconds();
    if (state_.screen == ScreenMode::POMODORO_FOCUS) {
        advance_elapsed(now);
        if (state_.screen == ScreenMode::POMODORO_FOCUS) {
            state_.screen = ScreenMode::POMODORO_PAUSED;
            mark_dirty(false);
        }
    } else if (state_.screen == ScreenMode::POMODORO_PAUSED) {
        state_.screen = ScreenMode::POMODORO_FOCUS;
        state_.last_tick_epoch = now;
        mark_dirty(false);
    } else if (state_.screen == ScreenMode::FLOWTIME_FOCUS) {
        advance_elapsed(now);
        state_.screen = ScreenMode::FLOWTIME_PAUSED;
        mark_dirty(false);
    } else if (state_.screen == ScreenMode::FLOWTIME_PAUSED) {
        state_.screen = ScreenMode::FLOWTIME_FOCUS;
        state_.last_tick_epoch = now;
        mark_dirty(false);
    }
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::request_abandon_or_cancel() {
    if (state_.screen == ScreenMode::POMODORO_FOCUS || state_.screen == ScreenMode::POMODORO_PAUSED) {
        if (state_.screen == ScreenMode::POMODORO_FOCUS) {
            advance_elapsed(hal_.get_epoch_seconds());
        }
        if (state_.screen == ScreenMode::POMODORO_FOCUS || state_.screen == ScreenMode::POMODORO_PAUSED) {
            state_.abandon_return_screen = state_.screen;
            state_.screen = ScreenMode::CONFIRM_ABANDON;
            mark_dirty(false);
            hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
            return;
        }
    }
    cancel_session();
}

void AppController::confirm_abandon() {
    record_abandoned_session();
    state_.screen = ScreenMode::IDLE;
    state_.current_cycle = 1;
    state_.is_long_break = false;
    state_.is_warmup = false;
    state_.return_to_flowtime = false;
    state_.flow_elapsed_seconds = 0;
    state_.just_completed_block = false;
    state_.remaining_seconds = config_.current_profile().focus_min * 60;
    state_.total_block_seconds = state_.remaining_seconds;
    state_.last_idle_refresh_epoch = hal_.get_epoch_seconds();
    // Force a tough quote right after giving up!
    int n = static_cast<int>(quotes_.size());
    for (int i = 0; i < n; ++i) {
        int idx = (state_.active_quote_idx + 1 + i) % n;
        if (quotes_[idx].tone == QuoteTone::TOUGH) {
            state_.active_quote_idx = idx;
            break;
        }
    }
    mark_dirty(true);
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::cancel_session() {
    state_.screen = ScreenMode::IDLE;
    state_.current_cycle = 1;
    state_.is_long_break = false;
    state_.is_warmup = false;
    state_.return_to_flowtime = false;
    state_.flow_elapsed_seconds = 0;
    state_.just_completed_block = false;
    state_.remaining_seconds = config_.current_profile().focus_min * 60;
    state_.total_block_seconds = state_.remaining_seconds;
    state_.last_idle_refresh_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = datetime_.minute;
    next_quote();
    mark_dirty(true);
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::skip_break() {
    complete_break_block();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::toggle_web_portal() {
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
        state_.screen = ScreenMode::IDLE;
        state_.last_idle_refresh_epoch = hal_.get_epoch_seconds();
        state_.last_rendered_minute = datetime_.minute;
        mark_dirty(true);
    } else {
        net_info_ = hal_.start_web_portal();
        state_.screen = ScreenMode::WEB_CONFIG;
        state_.web_started_epoch = hal_.get_epoch_seconds();
        mark_dirty(true);
    }
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

QuoteTone AppController::desired_quote_tone() const {
    if (config_.quote_mode == QuoteMode::TOUGH_ONLY) return QuoteTone::TOUGH;
    if (config_.quote_mode == QuoteMode::MOTIVATE_ONLY) return QuoteTone::MOTIVATE;
    if (state_.screen == ScreenMode::POMODORO_BREAK) return QuoteTone::MOTIVATE;
    return (today_sessions() == 0) ? QuoteTone::TOUGH : QuoteTone::MOTIVATE;
}

void AppController::pick_quote_for_tone(bool advance_index) {
    clamp_indices();
    if (quotes_.empty()) return;
    QuoteTone target = desired_quote_tone();
    int n = static_cast<int>(quotes_.size());
    int start = advance_index ? ((state_.active_quote_idx + 1) % n) : (state_.active_quote_idx % n);
    for (int i = 0; i < n; ++i) {
        int idx = (start + i) % n;
        if (quotes_[idx].tone == target) {
            state_.active_quote_idx = idx;
            return;
        }
    }
    state_.active_quote_idx = start;
}

void AppController::next_quote() {
    pick_quote_for_tone(true);
    mark_dirty(false);
}

void AppController::cycle_profile() {
    if (config_.profiles.empty()) return;
    config_.active_profile_idx = (config_.active_profile_idx + 1) % static_cast<int>(config_.profiles.size());
    Storage::save_config(hal_, config_);
    if (state_.screen == ScreenMode::IDLE ||
        state_.screen == ScreenMode::POMODORO_PAUSED ||
        state_.screen == ScreenMode::POMODORO_EDIT) {
        state_.total_block_seconds = config_.current_profile().focus_min * 60;
        state_.remaining_seconds = state_.total_block_seconds;
        state_.current_cycle = 1;
    }
    mark_dirty(false);
}

void AppController::step_edit_field() {
    if (config_.profiles.empty()) return;
    if (state_.edit_field_idx == 4) {
        cycle_profile();
        return;
    }

    auto next_from = [](int cur, const int* vals, size_t n) -> int {
        for (size_t i = 0; i < n; ++i) {
            if (vals[i] > cur) return vals[i];
        }
        return vals[0];
    };

    auto& p = config_.profiles[config_.active_profile_idx];
    if (state_.edit_field_idx == 0) {
        static const int STEPS[] = {5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 75, 90, 120};
        p.focus_min = next_from(p.focus_min, STEPS, sizeof(STEPS) / sizeof(STEPS[0]));
    } else if (state_.edit_field_idx == 1) {
        static const int STEPS[] = {1, 2, 3, 5, 10, 15, 20, 25, 30};
        p.short_break_min = next_from(p.short_break_min, STEPS, sizeof(STEPS) / sizeof(STEPS[0]));
    } else if (state_.edit_field_idx == 2) {
        static const int STEPS[] = {5, 10, 15, 20, 25, 30, 45, 60};
        p.long_break_min = next_from(p.long_break_min, STEPS, sizeof(STEPS) / sizeof(STEPS[0]));
    } else if (state_.edit_field_idx == 3) {
        static const int STEPS[] = {1, 2, 3, 4, 5, 6, 8};
        p.cycles_before_long = next_from(p.cycles_before_long, STEPS, sizeof(STEPS) / sizeof(STEPS[0]));
    }

    state_.total_block_seconds = p.focus_min * 60;
    state_.remaining_seconds = state_.total_block_seconds;
    Storage::save_config(hal_, config_);
    mark_dirty(false);
}

void AppController::toggle_task_done(int idx) {
    if (idx < 0 || idx >= static_cast<int>(tasks_.size())) return;
    tasks_[idx].done = !tasks_[idx].done;
    Storage::save_tasks(hal_, tasks_);
    mark_dirty(false);
}

void AppController::select_task(int idx) {
    if (idx < 0 || idx >= static_cast<int>(tasks_.size())) return;
    state_.selected_task_idx = idx;
    mark_dirty(false);
}

bool AppController::trigger_sync_now() {
    std::string ics_raw;
    bool ok = hal_.run_nightly_sync(config_.wifi_ssid, config_.wifi_password,
                                    config_.ical_url, ics_raw);
    datetime_ = hal_.get_datetime();
    state_.last_nightly_sync_day_key = datetime_.day_key();

    if (ok && !ics_raw.empty()) {
        auto parsed = IcsParser::parse_upcoming(ics_raw, datetime_.day_key(), 16);
        deadlines_ = parsed;
        clamp_indices();
        Storage::save_deadlines(hal_, deadlines_);
    }

    sensors_ = hal_.read_sensors();
    mark_dirty(false);
    return ok;
}

bool AppController::update_config(const AppConfig& new_cfg) {
    config_ = new_cfg;
    if (config_.profiles.empty()) config_.profiles = Storage::default_config().profiles;
    if (config_.active_profile_idx < 0 || config_.active_profile_idx >= static_cast<int>(config_.profiles.size())) {
        config_.active_profile_idx = 0;
    }
    bool ok = Storage::save_config(hal_, config_);
    if (state_.screen == ScreenMode::IDLE) {
        state_.remaining_seconds = config_.current_profile().focus_min * 60;
        state_.total_block_seconds = state_.remaining_seconds;
    }
    mark_dirty(false);
    return ok;
}

bool AppController::update_tasks(const std::vector<TaskItem>& new_tasks) {
    tasks_ = new_tasks;
    clamp_indices();
    bool ok = Storage::save_tasks(hal_, tasks_);
    mark_dirty(false);
    return ok;
}

bool AppController::update_deadlines(const std::vector<DeadlineItem>& new_deadlines) {
    deadlines_ = new_deadlines;
    clamp_indices();
    bool ok = Storage::save_deadlines(hal_, deadlines_);
    mark_dirty(false);
    return ok;
}

bool AppController::update_quotes(const std::vector<QuoteItem>& new_quotes) {
    if (new_quotes.empty()) return false;
    quotes_ = new_quotes;
    clamp_indices();
    bool ok = Storage::save_quotes(hal_, quotes_);
    mark_dirty(false);
    return ok;
}

void AppController::reset_stats() {
    stats_ = Storage::default_stats();
    Storage::save_stats(hal_, stats_);
    mark_dirty(false);
}

void AppController::tick() {
    uint64_t now = hal_.get_epoch_seconds();
    advance_elapsed(now);
}

void AppController::maybe_run_nightly_sync() {
    if (!config_.nightly_sync_enabled) return;
    uint32_t today = datetime_.day_key();
    if (state_.last_nightly_sync_day_key == today) return;
    if (datetime_.hour == config_.nightly_sync_hour) {
        trigger_sync_now();
    }
}

void AppController::advance_elapsed(uint64_t now_epoch) {
    if (now_epoch < state_.last_tick_epoch) {
        state_.last_tick_epoch = now_epoch;
        return;
    }

    uint64_t dt = now_epoch - state_.last_tick_epoch;
    datetime_ = hal_.get_datetime();

    if (state_.screen == ScreenMode::POMODORO_FOCUS || state_.screen == ScreenMode::POMODORO_BREAK) {
        if (dt > 0) {
            state_.last_tick_epoch = now_epoch;
            state_.remaining_seconds -= static_cast<int>(dt);
            if (state_.remaining_seconds <= 0) {
                if (state_.screen == ScreenMode::POMODORO_FOCUS) complete_focus_block();
                else complete_break_block();
            } else {
                int display_min = (state_.remaining_seconds + 59) / 60;
                if (display_min != state_.last_rendered_minute) {
                    state_.last_rendered_minute = display_min;
                    sensors_ = hal_.read_sensors();
                    bool trigger_posture = false;
                    if (state_.screen == ScreenMode::POMODORO_FOCUS &&
                        config_.posture_reminder_min > 0 && !state_.is_warmup) {
                        int elapsed_min = (state_.total_block_seconds - state_.remaining_seconds) / 60;
                        if (elapsed_min > 0 && (elapsed_min % config_.posture_reminder_min == 0)) {
                            trigger_posture = true;
                        }
                    }
                    if (trigger_posture) {
                        state_.posture_alert_active = true;
                        state_.posture_tip_idx = (state_.posture_tip_idx + 1) % 4;
                        // Full e-Paper flash catches your peripheral vision silently!
                        mark_dirty(true);
                    } else {
                        state_.posture_alert_active = false;
                        mark_dirty(false);
                    }
                }
            }
            hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
        }
    } else if (state_.screen == ScreenMode::FLOWTIME_FOCUS) {
        if (dt > 0) {
            state_.last_tick_epoch = now_epoch;
            state_.flow_elapsed_seconds += static_cast<int>(dt);
            int display_min = state_.flow_elapsed_seconds / 60;
            if (display_min != state_.last_rendered_minute) {
                state_.last_rendered_minute = display_min;
                sensors_ = hal_.read_sensors();
                if (config_.posture_reminder_min > 0 &&
                    display_min > 0 && (display_min % config_.posture_reminder_min == 0)) {
                    state_.posture_alert_active = true;
                    state_.posture_tip_idx = (state_.posture_tip_idx + 1) % 4;
                    mark_dirty(true);
                } else {
                    state_.posture_alert_active = false;
                    mark_dirty(false);
                }
            }
            hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
        }
    } else if (state_.screen == ScreenMode::IDLE) {
        state_.last_tick_epoch = now_epoch;
        maybe_run_nightly_sync();

        uint64_t refresh_sec = static_cast<uint64_t>(std::max(1, config_.idle_refresh_min)) * 60ULL;
        if (now_epoch >= state_.last_idle_refresh_epoch + refresh_sec) {
            state_.last_idle_refresh_epoch = now_epoch;
            sensors_ = hal_.read_sensors();
            pick_quote_for_tone(true);
            mark_dirty(false);
            hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
        }
    } else if (state_.screen == ScreenMode::WEB_CONFIG) {
        state_.last_tick_epoch = now_epoch;
        uint64_t timeout_sec = static_cast<uint64_t>(config_.web_timeout_min) * 60ULL;
        if (now_epoch >= state_.web_started_epoch + timeout_sec) {
            toggle_web_portal();
        }
    } else if (state_.screen == ScreenMode::MENU ||
               state_.screen == ScreenMode::TASKS ||
               state_.screen == ScreenMode::POMODORO_EDIT ||
               state_.screen == ScreenMode::DEADLINES ||
               state_.screen == ScreenMode::STATS) {
        state_.last_tick_epoch = now_epoch;
        if (now_epoch >= last_activity_epoch_ + 300ULL) {
            state_.screen = ScreenMode::IDLE;
            state_.last_idle_refresh_epoch = now_epoch;
            state_.last_rendered_minute = datetime_.minute;
            mark_dirty(false);
            hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
        }
    } else {
        state_.last_tick_epoch = now_epoch;
    }
}

void AppController::complete_focus_block() {
    if (state_.is_warmup) {
        record_completed_session(5);
        state_.is_warmup = false;
        state_.screen = ScreenMode::WARMUP_DONE;
        state_.just_completed_block = true;
        sensors_ = hal_.read_sensors();
        mark_dirty(true);
        return;
    }

    const auto& p = config_.current_profile();
    record_completed_session(p.focus_min);

    if (!tasks_.empty() && state_.selected_task_idx < static_cast<int>(tasks_.size())) {
        tasks_[state_.selected_task_idx].completed_pomodoros++;
        Storage::save_tasks(hal_, tasks_);
    }

    state_.return_to_flowtime = false;
    state_.is_long_break = (state_.current_cycle >= p.cycles_before_long);
    int break_min = state_.is_long_break ? p.long_break_min : p.short_break_min;
    state_.screen = ScreenMode::POMODORO_BREAK;
    pick_quote_for_tone(true);
    state_.total_block_seconds = break_min * 60;
    state_.remaining_seconds = state_.total_block_seconds;
    state_.last_rendered_minute = break_min;
    state_.just_completed_block = true;
    sensors_ = hal_.read_sensors();
    mark_dirty(true);
}

void AppController::complete_break_block() {
    if (state_.return_to_flowtime) {
        start_flowtime();
        return;
    }
    const auto& p = config_.current_profile();
    if (state_.is_long_break) state_.current_cycle = 1;
    else                      state_.current_cycle++;
    state_.is_long_break = false;
    state_.just_completed_block = false;
    state_.screen = ScreenMode::POMODORO_FOCUS;
    state_.total_block_seconds = p.focus_min * 60;
    state_.remaining_seconds = state_.total_block_seconds;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = p.focus_min;
    sensors_ = hal_.read_sensors();
    mark_dirty(true);
}

int64_t AppController::day_key_to_serial(uint32_t day_key) {
    int y = static_cast<int>(day_key / 10000);
    int m = static_cast<int>((day_key / 100) % 100);
    int d = static_cast<int>(day_key % 100);
    y -= (m <= 2) ? 1 : 0;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<int64_t>(era) * 146097 + static_cast<int64_t>(doe) - 719468;
}

int AppController::days_until(uint32_t target_day_key) const {
    return static_cast<int>(day_key_to_serial(target_day_key) - day_key_to_serial(datetime_.day_key()));
}

int AppController::days_ago(uint32_t past_day_key) const {
    return static_cast<int>(day_key_to_serial(datetime_.day_key()) - day_key_to_serial(past_day_key));
}

int AppController::effective_streak_days() const {
    if (stats_.last_active_day_key == 0 || stats_.current_streak_days <= 0) return 0;
    int diff = days_ago(stats_.last_active_day_key);
    return (diff <= 1) ? stats_.current_streak_days : 0;
}

bool AppController::streak_broken() const {
    if (stats_.last_active_day_key == 0 || stats_.current_streak_days <= 0) return false;
    return days_ago(stats_.last_active_day_key) > 1;
}

const DeadlineItem* AppController::nearest_deadline(int& out_days_left) const {
    const DeadlineItem* best = nullptr;
    int best_days = 999999;
    for (const auto& d : deadlines_) {
        int diff = days_until(d.target_day_key);
        if (diff >= 0 && diff < best_days) {
            best_days = diff;
            best = &d;
        }
    }
    out_days_left = best ? best_days : -1;
    return best;
}

void AppController::record_completed_session(int minutes) {
    datetime_ = hal_.get_datetime();
    uint32_t today = datetime_.day_key();

    if (stats_.last_active_day_key == 0) {
        stats_.current_streak_days = 1;
    } else if (stats_.last_active_day_key != today) {
        int64_t diff = day_key_to_serial(today) - day_key_to_serial(stats_.last_active_day_key);
        if (diff == 1) stats_.current_streak_days++;
        else if (diff > 1) stats_.current_streak_days = 1;
    }
    stats_.last_active_day_key = today;
    if (stats_.current_streak_days > stats_.best_streak_days) {
        stats_.best_streak_days = stats_.current_streak_days;
    }

    stats_.total_sessions++;
    stats_.total_minutes += minutes;

    bool found = false;
    for (auto& rec : stats_.history) {
        if (rec.day_key == today) {
            rec.sessions++;
            rec.focus_minutes += minutes;
            rec.weekday = datetime_.weekday;
            found = true;
            break;
        }
    }
    if (!found) {
        stats_.history.push_back({today, datetime_.weekday, 1, minutes, 0});
        if (stats_.history.size() > 14) stats_.history.erase(stats_.history.begin());
    }
    Storage::save_stats(hal_, stats_);
}

void AppController::record_abandoned_session() {
    datetime_ = hal_.get_datetime();
    uint32_t today = datetime_.day_key();
    stats_.total_abandoned++;
    bool found = false;
    for (auto& rec : stats_.history) {
        if (rec.day_key == today) {
            rec.abandoned++;
            found = true;
            break;
        }
    }
    if (!found) {
        stats_.history.push_back({today, datetime_.weekday, 0, 0, 1});
        if (stats_.history.size() > 14) stats_.history.erase(stats_.history.begin());
    }
    Storage::save_stats(hal_, stats_);
}

int AppController::today_abandoned() const {
    uint32_t today = datetime_.day_key();
    for (const auto& rec : stats_.history) {
        if (rec.day_key == today) return rec.abandoned;
    }
    return 0;
}

int AppController::today_sessions() const {
    uint32_t today = datetime_.day_key();
    for (const auto& rec : stats_.history) {
        if (rec.day_key == today) return rec.sessions;
    }
    return 0;
}

int AppController::today_minutes() const {
    uint32_t today = datetime_.day_key();
    for (const auto& rec : stats_.history) {
        if (rec.day_key == today) return rec.focus_minutes;
    }
    return 0;
}

const TaskItem* AppController::active_task() const {
    if (tasks_.empty()) return nullptr;
    int idx = state_.selected_task_idx;
    if (idx < 0 || idx >= static_cast<int>(tasks_.size())) idx = 0;
    return &tasks_[idx];
}

const QuoteItem& AppController::active_quote() const {
    static const QuoteItem fallback{"Enfócate en lo importante.", "FocusPaper"};
    if (quotes_.empty()) return fallback;
    int idx = state_.active_quote_idx;
    if (idx < 0 || idx >= static_cast<int>(quotes_.size())) idx = 0;
    return quotes_[idx];
}

uint32_t AppController::recommended_sleep_seconds() const {
    switch (state_.screen) {
        case ScreenMode::POMODORO_FOCUS:
        case ScreenMode::POMODORO_BREAK: {
            int rem = state_.remaining_seconds;
            if (rem <= 0) return 1;
            int mod = rem % 60;
            return static_cast<uint32_t>(mod == 0 ? 60 : mod);
        }
        case ScreenMode::FLOWTIME_FOCUS: {
            int mod = state_.flow_elapsed_seconds % 60;
            return static_cast<uint32_t>(60 - mod);
        }
        case ScreenMode::IDLE:
            return static_cast<uint32_t>(std::max(1, config_.idle_refresh_min)) * 60U;
        case ScreenMode::WEB_CONFIG:
            return 0;
        case ScreenMode::MENU:
        case ScreenMode::TASKS:
        case ScreenMode::POMODORO_EDIT:
        case ScreenMode::DEADLINES:
        case ScreenMode::STATS:
            return 300;
        case ScreenMode::POMODORO_PAUSED:
        case ScreenMode::FLOWTIME_PAUSED:
        case ScreenMode::CONFIRM_ABANDON:
        case ScreenMode::WARMUP_DONE:
            return 0;
    }
    return 60;
}

PowerHint AppController::recommended_power_hint() const {
    if (state_.screen == ScreenMode::WEB_CONFIG) return PowerHint::WIFI_PORTAL;
    return PowerHint::DEEP_SLEEP;
}
