#include "core/app_controller.h"
#include "config_pins.h"
#include "core/ics_parser.h"
#include "core/storage.h"
#include "core/task_sync_parser.h"
#include <algorithm>
#ifndef PLATFORM_SIMULATOR
#include <esp_system.h>
#endif

AppController::AppController(IPlatformHAL& hal) : hal_(hal) {}

void AppController::init(bool restored_from_deep_sleep) {
    Storage::load_all(hal_, config_, tasks_, deadlines_, quotes_, stats_);
    datetime_ = hal_.get_datetime();
    sensors_ = hal_.read_sensors();
    uint64_t now = hal_.get_epoch_seconds();

    if (!restored_from_deep_sleep) {
        state_.screen = ScreenMode::IDLE;
        state_.remaining_seconds = config_.current_profile().focus_min * 60;
        state_.total_block_seconds = state_.remaining_seconds;
        state_.flow_elapsed_seconds = 0;
        state_.return_to_flowtime = false;
        state_.is_warmup = false;
        state_.warmup_extended = false;
        state_.posture_alert_active = false;
        state_.last_posture_minute = -1;
        state_.current_cycle = 1;
        state_.is_long_break = false;
        state_.menu_idx = 0;
        state_.menu_secondary = false;
        state_.zen_step = 0;
        state_.pause_action_idx = 0;
        state_.break_action_idx = 0;
        state_.warmup_action_idx = 0;
        state_.break_tip_idx = 0;
        state_.stats_action_idx = 0;
        state_.stats_confirm_replant = false;
        state_.web_connecting = false;
        state_.block_end_flash = false;
        state_.last_tick_epoch = now;
        state_.last_activity_epoch = now;
        state_.last_idle_refresh_epoch = now;
        state_.last_auto_sync_epoch = now;
        state_.last_rendered_minute = datetime_.minute;
        state_.partial_refresh_count = 0;
        pick_quote_for_tone(false);
        mark_dirty(true);
        if (datetime_.year < 2020 && !config_.wifi_ssid.empty()) {
            trigger_sync_now();
            now = hal_.get_epoch_seconds();
            state_.last_tick_epoch = now;
            state_.last_activity_epoch = now;
            state_.last_idle_refresh_epoch = now;
            state_.last_auto_sync_epoch = now;
            state_.last_rendered_minute = datetime_.minute;
            mark_dirty(true);
        }
    } else {
        if (state_.last_activity_epoch == 0) state_.last_activity_epoch = now;
        state_.web_connecting = false;
        if (state_.screen == ScreenMode::POMODORO_EDIT || state_.screen == ScreenMode::BONSAI_VIEW) {
            state_.screen = ScreenMode::MENU;
            state_.menu_secondary = true;
            state_.menu_idx = 0;
            mark_dirty(true);
        } else if (state_.screen == ScreenMode::ZEN_BREAK) {
            state_.zen_step = 0;
            state_.screen = ScreenMode::POMODORO_BREAK;
            mark_dirty(true);
        }
        advance_elapsed(now);
    }
    clamp_indices();
    last_selected_task_idx_ = (state_.selected_task_idx < static_cast<int>(tasks_.size()))
        ? state_.selected_task_idx : 0;
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::advance_to_next_undone_task() {
    if (tasks_.empty()) {
        state_.selected_task_idx = 0;
        return;
    }
    if (state_.selected_task_idx < 0 || state_.selected_task_idx >= static_cast<int>(tasks_.size())) {
        state_.selected_task_idx = 0;
    }
    if (tasks_[state_.selected_task_idx].done) {
        for (size_t i = 0; i < tasks_.size(); ++i) {
            if (!tasks_[i].done) {
                state_.selected_task_idx = static_cast<int>(i);
                break;
            }
        }
    }
}

void AppController::sync_button_mode() {
    bool multi = false;
    if (sync_stage_ != SyncStage::DONE_OK && sync_stage_ != SyncStage::DONE_ERROR) {
        switch (state_.screen) {
            case ScreenMode::MENU:
            case ScreenMode::TASKS:
            case ScreenMode::DEADLINES:
            case ScreenMode::STATS:
                multi = true;
                break;
            default:
                multi = false;
                break;
        }
    }
    hal_.set_button_multi_click_enabled(multi);
}

int AppController::menu_item_count() const {
    return state_.menu_secondary ? MENU_SECONDARY_COUNT : MENU_PRIMARY_COUNT;
}

int AppController::pause_action_count() const {
    const TaskItem* t = active_task();
    return (t != nullptr && !t->done) ? 3 : 2;
}

PauseAction AppController::pause_action_at(int idx) const {
    if (pause_action_count() == 3) {
        if (idx == 1) return PauseAction::COMPLETE_TASK;
        if (idx == 2) return PauseAction::EXIT_OR_FINISH;
        return PauseAction::RESUME;
    }
    return (idx == 1) ? PauseAction::EXIT_OR_FINISH : PauseAction::RESUME;
}

PauseAction AppController::current_pause_action() const {
    return pause_action_at(static_cast<int>(state_.pause_action_idx));
}

int AppController::tasks_row_count() const {
    return tasks_.empty() ? 1 : static_cast<int>(tasks_.size()) + 2;
}

int AppController::deadlines_row_count() const {
    return static_cast<int>(deadlines_.size()) + 1;
}

const char* AppController::current_break_tip() const {
    static const char* TIPS[4] = {
        "Mira a lo lejos (6m) 20 segundos.",
        "Suelta hombros y relaja la mandíbula.",
        "Bebe agua y estira la espalda.",
        "Respira lento: 4s inhalar, 4s exhalar."
    };
    return TIPS[state_.break_tip_idx % 4];
}

bool AppController::can_replant_bonsai() const {
    return stats_.bonsai_xp >= 700;
}

void AppController::replant_bonsai() {
    stats_.bonsai_completed_trees++;
    stats_.bonsai_xp = (stats_.bonsai_xp >= 700) ? (stats_.bonsai_xp - 700) : 0;
    stats_.bonsai_vitality = 3;
    stats_.bonsai_species = (stats_.bonsai_species + 1) % 3;
    Storage::save_stats(hal_, stats_);
    state_.stats_confirm_replant = false;
    state_.stats_action_idx = 0;
    mark_dirty(true);
}

void AppController::clamp_indices() {
    if (quotes_.empty()) quotes_ = Storage::default_quotes();
    if (state_.active_quote_idx < 0 || state_.active_quote_idx >= static_cast<int>(quotes_.size())) {
        state_.active_quote_idx = 0;
    }
    if (state_.screen == ScreenMode::TASKS) {
        int max_t = tasks_row_count();
        if (state_.selected_task_idx < 0 || state_.selected_task_idx >= max_t) {
            state_.selected_task_idx = 0;
        }
    } else {
        if (tasks_.empty()) state_.selected_task_idx = 0;
        else if (state_.selected_task_idx < 0 || state_.selected_task_idx >= static_cast<int>(tasks_.size())) {
            state_.selected_task_idx = 0;
        }
    }
    if (last_selected_task_idx_ < 0 ||
        (tasks_.empty() && last_selected_task_idx_ != 0) ||
        (!tasks_.empty() && last_selected_task_idx_ >= static_cast<int>(tasks_.size()))) {
        last_selected_task_idx_ = 0;
    }
    if (state_.screen == ScreenMode::DEADLINES) {
        int max_d = deadlines_row_count();
        if (state_.selected_deadline_idx < 0 || state_.selected_deadline_idx >= max_d) {
            state_.selected_deadline_idx = 0;
        }
    } else {
        if (deadlines_.empty()) state_.selected_deadline_idx = 0;
        else if (state_.selected_deadline_idx < 0 || state_.selected_deadline_idx >= static_cast<int>(deadlines_.size())) {
            state_.selected_deadline_idx = 0;
        }
    }
    int max_menu = menu_item_count();
    if (state_.menu_idx < 0 || state_.menu_idx >= max_menu) state_.menu_idx = 0;
    if (state_.zen_step < 0 || state_.zen_step > 2) state_.zen_step = 0;
    if (state_.pause_action_idx >= static_cast<uint8_t>(pause_action_count())) state_.pause_action_idx = 0;
    if (state_.break_action_idx > 1) state_.break_action_idx = 0;
    if (state_.warmup_action_idx > 2) state_.warmup_action_idx = 0;
    state_.break_tip_idx = static_cast<uint8_t>(state_.break_tip_idx % 4);
    if (state_.stats_action_idx > 1) state_.stats_action_idx = 0;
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

bool AppController::consume_flash_alert() {
    if (!state_.block_end_flash) return false;
    state_.block_end_flash = false;
    return true;
}

void AppController::activate_menu_item() {
    if (!state_.menu_secondary) {
        switch (state_.menu_idx) {
            case 0: start_warmup(); break;
            case 1: start_flowtime(0); break;
            case 2:
                state_.screen = ScreenMode::TASKS;
                state_.selected_task_idx = 0;
                last_selected_task_idx_ = 0;
                clamp_indices();
                mark_dirty(false);
                break;
            case 3:
                state_.screen = ScreenMode::DEADLINES;
                state_.selected_deadline_idx = 0;
                clamp_indices();
                mark_dirty(false);
                break;
            case 4: enter_hibernate(); break;
            case 5:
                state_.menu_secondary = true;
                state_.menu_idx = 0;
                mark_dirty(false);
                break;
            case 6:
            default:
                state_.screen = ScreenMode::IDLE;
                mark_dirty(false);
                break;
        }
    } else {
        switch (state_.menu_idx) {
            case 0:
                cycle_profile();
                break;
            case 1:
                trigger_sync_now(true);
                break;
            case 2:
                state_.screen = ScreenMode::STATS;
                state_.stats_action_idx = 0;
                state_.stats_confirm_replant = false;
                mark_dirty(true);
                break;
            case 3:
                begin_web_portal_connect();
                break;
            case 4:
            default:
                state_.menu_secondary = false;
                state_.menu_idx = 5;
                mark_dirty(false);
                break;
        }
    }
}

void AppController::on_button(ButtonEvent ev) {
    if (ev.gesture == ButtonGesture::NONE) return;

    if (sync_stage_ == SyncStage::DONE_OK || sync_stage_ == SyncStage::DONE_ERROR) {
        sync_stage_ = SyncStage::NONE;
        sync_result_expires_epoch_ = 0;
        mark_dirty(true);
        sync_button_mode();
        hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
        return;
    }

    uint64_t now = hal_.get_epoch_seconds();
    state_.last_activity_epoch = now;
    datetime_ = hal_.get_datetime();
    sensors_ = hal_.read_sensors();

    // Universal 2-gesture contract:
    // - 1x (short press)  = Move / Next / Cycle (or Pause in active focus)
    // - L  (long press)   = Confirm / Select / Trigger
    // - 2x (double press) = Optional fast Back on MENU / TASKS / DEADLINES / STATS only
    switch (state_.screen) {
        case ScreenMode::IDLE:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.menu_secondary = false;
                state_.menu_idx = 0;
                state_.screen = ScreenMode::MENU;
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                start_focus();
            }
            break;

        case ScreenMode::MENU:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.menu_idx = (state_.menu_idx + 1) % menu_item_count();
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                activate_menu_item();
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                if (state_.menu_secondary) {
                    state_.menu_secondary = false;
                    state_.menu_idx = 5;
                } else {
                    state_.screen = ScreenMode::IDLE;
                }
                mark_dirty(false);
            }
            break;

        case ScreenMode::TASKS: {
            int n = static_cast<int>(tasks_.size());
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                int count = tasks_row_count();
                state_.selected_task_idx = (state_.selected_task_idx + 1) % count;
                if (state_.selected_task_idx < n && !tasks_[state_.selected_task_idx].done) {
                    last_selected_task_idx_ = state_.selected_task_idx;
                }
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                if (!tasks_.empty() && state_.selected_task_idx < n) {
                    toggle_task_done(state_.selected_task_idx);
                    if (!tasks_[state_.selected_task_idx].done) {
                        last_selected_task_idx_ = state_.selected_task_idx;
                    }
                } else if (!tasks_.empty() && state_.selected_task_idx == n) {
                    state_.selected_task_idx = last_selected_task_idx_;
                    clamp_indices();
                    start_focus();
                } else {
                    state_.screen = ScreenMode::MENU;
                    state_.menu_secondary = false;
                    state_.menu_idx = 2;
                    state_.selected_task_idx = last_selected_task_idx_;
                    clamp_indices();
                    mark_dirty(false);
                }
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                state_.screen = ScreenMode::MENU;
                state_.menu_secondary = false;
                state_.menu_idx = 2;
                state_.selected_task_idx = last_selected_task_idx_;
                clamp_indices();
                mark_dirty(false);
            }
            break;
        }

        case ScreenMode::POMODORO_EDIT:
            // Legacy unreachable screen: safely return to AJUSTES Y WEB -> Perfil
            flush_pending_config_edit();
            state_.edit_field_idx = 0;
            state_.screen = ScreenMode::MENU;
            state_.menu_secondary = true;
            state_.menu_idx = 0;
            mark_dirty(true);
            break;

        case ScreenMode::DEADLINES:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.selected_deadline_idx = (state_.selected_deadline_idx + 1) % deadlines_row_count();
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                if (state_.selected_deadline_idx == static_cast<int>(deadlines_.size())) {
                    state_.screen = ScreenMode::MENU;
                    state_.menu_secondary = false;
                    state_.menu_idx = 3;
                    state_.selected_deadline_idx = 0;
                    mark_dirty(false);
                }
            } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                state_.screen = ScreenMode::MENU;
                state_.menu_secondary = false;
                state_.menu_idx = 3;
                state_.selected_deadline_idx = 0;
                mark_dirty(false);
            }
            break;

        case ScreenMode::STATS:
            if (!can_replant_bonsai()) {
                if (ev.gesture == ButtonGesture::SHORT_PRESS ||
                    ev.gesture == ButtonGesture::LONG_PRESS ||
                    ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                    state_.stats_action_idx = 0;
                    state_.stats_confirm_replant = false;
                    state_.screen = ScreenMode::MENU;
                    state_.menu_secondary = true;
                    state_.menu_idx = 2;
                    mark_dirty(true);
                }
            } else if (state_.stats_confirm_replant) {
                if (ev.gesture == ButtonGesture::LONG_PRESS) {
                    replant_bonsai();
                } else if (ev.gesture == ButtonGesture::SHORT_PRESS ||
                           ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                    state_.stats_confirm_replant = false;
                    mark_dirty(false);
                }
            } else {
                if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                    state_.stats_action_idx = static_cast<uint8_t>((state_.stats_action_idx + 1) % 2);
                    mark_dirty(false);
                } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                    if (state_.stats_action_idx == 1) {
                        state_.stats_confirm_replant = true;
                        mark_dirty(false);
                    } else {
                        state_.stats_action_idx = 0;
                        state_.stats_confirm_replant = false;
                        state_.screen = ScreenMode::MENU;
                        state_.menu_secondary = true;
                        state_.menu_idx = 2;
                        mark_dirty(true);
                    }
                } else if (ev.gesture == ButtonGesture::DOUBLE_PRESS) {
                    state_.stats_action_idx = 0;
                    state_.stats_confirm_replant = false;
                    state_.screen = ScreenMode::MENU;
                    state_.menu_secondary = true;
                    state_.menu_idx = 2;
                    mark_dirty(true);
                }
            }
            break;

        case ScreenMode::POMODORO_FOCUS:
        case ScreenMode::FLOWTIME_FOCUS:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.pause_action_idx = 0;
                toggle_pause();
            }
            // L and 2x intentionally do nothing in active focus (zero accidental misfires)
            break;

        case ScreenMode::POMODORO_PAUSED:
        case ScreenMode::FLOWTIME_PAUSED:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.pause_action_idx =
                    static_cast<uint8_t>((state_.pause_action_idx + 1) % pause_action_count());
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                PauseAction act = current_pause_action();
                if (act == PauseAction::RESUME) {
                    state_.pause_action_idx = 0;
                    toggle_pause();
                } else if (act == PauseAction::COMPLETE_TASK) {
                    if (!tasks_.empty() && state_.selected_task_idx >= 0 &&
                        state_.selected_task_idx < static_cast<int>(tasks_.size())) {
                        tasks_[state_.selected_task_idx].done = true;
                        Storage::save_tasks(hal_, tasks_);
                        advance_to_next_undone_task();
                        last_selected_task_idx_ = state_.selected_task_idx;
                    }
                    state_.pause_action_idx = 0;
                    mark_dirty(false);
                } else {
                    if (state_.screen == ScreenMode::POMODORO_PAUSED) {
                        int elapsed_sec = state_.total_block_seconds - state_.remaining_seconds;
                        if (elapsed_sec < 60) cancel_session();
                        else request_abandon_or_cancel();
                    } else {
                        if (state_.flow_elapsed_seconds < 300) cancel_session();
                        else finish_flowtime();
                    }
                }
            }
            break;

        case ScreenMode::CONFIRM_ABANDON:
            if (ev.gesture == ButtonGesture::LONG_PRESS) {
                confirm_abandon();
            } else if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.screen = state_.abandon_return_screen;
                state_.pause_action_idx = 0;
                state_.last_tick_epoch = hal_.get_epoch_seconds();
                mark_dirty(false);
            }
            break;

        case ScreenMode::WARMUP_DONE:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.warmup_action_idx = static_cast<uint8_t>((state_.warmup_action_idx + 1) % 3);
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                if (state_.warmup_action_idx == 0) {
                    continue_from_warmup();
                } else if (state_.warmup_action_idx == 1) {
                    start_flowtime(5);
                    state_.warmup_extended = true;
                } else {
                    cancel_session();
                }
            }
            break;

        case ScreenMode::POMODORO_BREAK:
            if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.break_action_idx = static_cast<uint8_t>((state_.break_action_idx + 1) % 2);
                mark_dirty(false);
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                if (state_.break_action_idx == 0) skip_break();
                else cancel_session();
            }
            break;

        case ScreenMode::ZEN_BREAK:
            // Legacy unreachable screen: safely return to POMODORO_BREAK
            state_.zen_step = 0;
            state_.screen = ScreenMode::POMODORO_BREAK;
            mark_dirty(true);
            break;

        case ScreenMode::BONSAI_VIEW:
            // Legacy unreachable screen: safely redirect to merged STATS
            state_.stats_action_idx = 0;
            state_.stats_confirm_replant = false;
            state_.screen = ScreenMode::STATS;
            mark_dirty(true);
            break;

        case ScreenMode::WEB_CONFIG:
            if (state_.web_connecting) {
                break; // Wait for tick() to complete pending connect
            } else if (!net_info_.active) {
                toggle_web_portal();
            } else if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                bool can_toggle = !net_info_.ap_mode || !net_info_.ap_password.empty();
                if (can_toggle) {
                    state_.web_qr_wifi_mode = !state_.web_qr_wifi_mode;
                    mark_dirty(true);
                }
            } else if (ev.gesture == ButtonGesture::LONG_PRESS) {
                toggle_web_portal();
            }
            break;

        case ScreenMode::HIBERNATE:
            if (ev.gesture == ButtonGesture::LONG_PRESS) {
                start_focus();
            } else if (ev.gesture == ButtonGesture::SHORT_PRESS) {
                state_.screen = ScreenMode::IDLE;
                state_.last_idle_refresh_epoch = now;
                pick_quote_for_tone(true);
                mark_dirty(true);
            }
            break;
    }

    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::start_focus() {
    sync_stage_ = SyncStage::NONE;
    sync_result_expires_epoch_ = 0;
    flush_pending_config_edit();
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        state_.web_connecting = false;
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
    }
    const auto& p = config_.current_profile();
    state_.screen = ScreenMode::POMODORO_FOCUS;
    state_.return_to_flowtime = false;
    state_.is_warmup = false;
    state_.warmup_extended = false;
    state_.total_block_seconds = p.focus_min * 60;
    state_.remaining_seconds = state_.total_block_seconds;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = (state_.remaining_seconds + 59) / 60;
    state_.just_completed_block = false;
    state_.posture_alert_active = false;
    state_.last_posture_minute = -1;
    state_.zen_step = 0;
    advance_to_next_undone_task();
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::start_warmup() {
    sync_stage_ = SyncStage::NONE;
    sync_result_expires_epoch_ = 0;
    flush_pending_config_edit();
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        state_.web_connecting = false;
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
    }
    state_.screen = ScreenMode::POMODORO_FOCUS;
    state_.return_to_flowtime = false;
    state_.is_warmup = true;
    state_.warmup_extended = false;
    state_.total_block_seconds = 5 * 60;
    state_.remaining_seconds = 5 * 60;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = 5;
    state_.just_completed_block = false;
    state_.posture_alert_active = false;
    state_.last_posture_minute = -1;
    state_.zen_step = 0;
    advance_to_next_undone_task();
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::continue_from_warmup() {
    const auto& p = config_.current_profile();
    state_.is_warmup = false;
    state_.return_to_flowtime = false;
    state_.posture_alert_active = false;
    state_.last_posture_minute = -1;

    if (p.focus_min <= 5) {
        // Warmup already covered the full profile duration (session & 5 min already recorded
        // in complete_focus_block) — credit task pomodoro, flash alert, and transition to break.
        if (!tasks_.empty() && state_.selected_task_idx < static_cast<int>(tasks_.size())) {
            tasks_[state_.selected_task_idx].completed_pomodoros++;
            Storage::save_tasks(hal_, tasks_);
        }
        state_.warmup_extended = false;
        state_.is_long_break = (state_.current_cycle >= p.cycles_before_long);
        int break_min = state_.is_long_break ? p.long_break_min : p.short_break_min;
        state_.screen = ScreenMode::POMODORO_BREAK;
        state_.break_action_idx = 0;
        state_.break_tip_idx = static_cast<uint8_t>((state_.break_tip_idx + 1) % 4);
        pick_quote_for_tone(true);
        state_.total_block_seconds = break_min * 60;
        state_.remaining_seconds = state_.total_block_seconds;
        state_.last_tick_epoch = hal_.get_epoch_seconds();
        state_.last_rendered_minute = break_min;
        state_.just_completed_block = true;
        state_.block_end_flash = true;
        state_.zen_step = 0;
        sensors_ = hal_.read_sensors();
        mark_dirty(true);
        sync_button_mode();
        hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
        return;
    }

    int rem_min = p.focus_min - 5;
    state_.screen = ScreenMode::POMODORO_FOCUS;
    state_.warmup_extended = true;
    state_.total_block_seconds = p.focus_min * 60;
    state_.remaining_seconds = rem_min * 60;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = rem_min;
    state_.just_completed_block = false;
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::start_flowtime(int initial_minutes) {
    sync_stage_ = SyncStage::NONE;
    sync_result_expires_epoch_ = 0;
    flush_pending_config_edit();
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        state_.web_connecting = false;
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
    }
    state_.screen = ScreenMode::FLOWTIME_FOCUS;
    state_.return_to_flowtime = true;
    state_.is_warmup = false;
    state_.warmup_extended = false;
    state_.flow_elapsed_seconds = std::max(0, initial_minutes) * 60;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = std::max(0, initial_minutes);
    state_.just_completed_block = false;
    state_.posture_alert_active = false;
    state_.last_posture_minute = -1;
    state_.zen_step = 0;
    advance_to_next_undone_task();
    mark_dirty(true);
    sync_button_mode();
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
    if (elapsed_min < 1 || (!state_.warmup_extended && elapsed_min < 5)) {
        cancel_session();
        return;
    }

    if (state_.warmup_extended) {
        int extra_min = std::max(0, elapsed_min - 5);
        record_completed_session(extra_min, false, 5);
        state_.warmup_extended = false;
    } else {
        record_completed_session(elapsed_min);
    }

    if (!tasks_.empty() && state_.selected_task_idx < static_cast<int>(tasks_.size())) {
        tasks_[state_.selected_task_idx].completed_pomodoros++;
        Storage::save_tasks(hal_, tasks_);
    }

    int break_min = flowtime_suggested_break_min();
    state_.return_to_flowtime = true;
    state_.is_long_break = (break_min >= 12);
    state_.screen = ScreenMode::POMODORO_BREAK;
    state_.break_action_idx = 0;
    state_.break_tip_idx = static_cast<uint8_t>((state_.break_tip_idx + 1) % 4);
    pick_quote_for_tone(true);
    state_.total_block_seconds = break_min * 60;
    state_.remaining_seconds = state_.total_block_seconds;
    state_.last_tick_epoch = hal_.get_epoch_seconds();
    state_.last_rendered_minute = break_min;
    state_.just_completed_block = true;
    state_.zen_step = 0;
    state_.block_end_flash = true;
    sensors_ = hal_.read_sensors();
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::toggle_pause() {
    uint64_t now = hal_.get_epoch_seconds();
    if (state_.screen == ScreenMode::POMODORO_FOCUS) {
        advance_elapsed(now);
        if (state_.screen == ScreenMode::POMODORO_FOCUS) {
            state_.screen = ScreenMode::POMODORO_PAUSED;
            state_.pause_action_idx = 0;
            state_.posture_alert_active = false;
            mark_dirty(false);
        }
    } else if (state_.screen == ScreenMode::POMODORO_PAUSED) {
        state_.screen = ScreenMode::POMODORO_FOCUS;
        state_.pause_action_idx = 0;
        state_.last_tick_epoch = now;
        mark_dirty(false);
    } else if (state_.screen == ScreenMode::FLOWTIME_FOCUS) {
        advance_elapsed(now);
        if (state_.screen == ScreenMode::FLOWTIME_FOCUS) {
            state_.screen = ScreenMode::FLOWTIME_PAUSED;
            state_.pause_action_idx = 0;
            state_.posture_alert_active = false;
            mark_dirty(false);
        }
    } else if (state_.screen == ScreenMode::FLOWTIME_PAUSED) {
        state_.screen = ScreenMode::FLOWTIME_FOCUS;
        state_.pause_action_idx = 0;
        state_.last_tick_epoch = now;
        mark_dirty(false);
    }
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::request_abandon_or_cancel() {
    if (state_.screen == ScreenMode::POMODORO_FOCUS || state_.screen == ScreenMode::POMODORO_PAUSED) {
        if (state_.screen == ScreenMode::POMODORO_FOCUS) {
            advance_elapsed(hal_.get_epoch_seconds());
        }
        if (state_.screen == ScreenMode::POMODORO_FOCUS || state_.screen == ScreenMode::POMODORO_PAUSED) {
            int elapsed_sec = state_.total_block_seconds - state_.remaining_seconds;
            if (elapsed_sec >= 60) {
                state_.abandon_return_screen = state_.screen;
                state_.screen = ScreenMode::CONFIRM_ABANDON;
                mark_dirty(false);
                sync_button_mode();
                hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
                return;
            }
        }
    } else if (state_.screen == ScreenMode::FLOWTIME_FOCUS || state_.screen == ScreenMode::FLOWTIME_PAUSED) {
        if (state_.screen == ScreenMode::FLOWTIME_FOCUS) {
            advance_elapsed(hal_.get_epoch_seconds());
        }
        if ((state_.screen == ScreenMode::FLOWTIME_FOCUS || state_.screen == ScreenMode::FLOWTIME_PAUSED) &&
            state_.flow_elapsed_seconds >= 300) {
            state_.abandon_return_screen = state_.screen;
            state_.screen = ScreenMode::CONFIRM_ABANDON;
            mark_dirty(false);
            sync_button_mode();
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
    state_.warmup_extended = false;
    state_.return_to_flowtime = false;
    state_.flow_elapsed_seconds = 0;
    state_.posture_alert_active = false;
    state_.last_posture_minute = -1;
    state_.just_completed_block = false;
    state_.zen_step = 0;
    state_.remaining_seconds = config_.current_profile().focus_min * 60;
    state_.total_block_seconds = state_.remaining_seconds;
    uint64_t now = hal_.get_epoch_seconds();
    state_.last_idle_refresh_epoch = now;
    state_.last_activity_epoch = now;
    // Force a random tough quote right after giving up (avoiding immediate repeat)!
    std::vector<int> tough_indices;
    int n = static_cast<int>(quotes_.size());
    for (int i = 0; i < n; ++i) {
        if (quotes_[i].tone == QuoteTone::TOUGH) tough_indices.push_back(i);
    }
    if (!tough_indices.empty()) {
        if (tough_indices.size() > 1) {
            tough_indices.erase(std::remove(tough_indices.begin(), tough_indices.end(),
                                            state_.active_quote_idx),
                                tough_indices.end());
        }
        state_.active_quote_idx = tough_indices[next_random_u32() % tough_indices.size()];
    }
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::cancel_session() {
    state_.screen = ScreenMode::IDLE;
    state_.current_cycle = 1;
    state_.is_long_break = false;
    state_.is_warmup = false;
    state_.warmup_extended = false;
    state_.return_to_flowtime = false;
    state_.flow_elapsed_seconds = 0;
    state_.posture_alert_active = false;
    state_.last_posture_minute = -1;
    state_.just_completed_block = false;
    state_.zen_step = 0;
    state_.remaining_seconds = config_.current_profile().focus_min * 60;
    state_.total_block_seconds = state_.remaining_seconds;
    uint64_t now = hal_.get_epoch_seconds();
    state_.last_idle_refresh_epoch = now;
    state_.last_activity_epoch = now;
    state_.last_rendered_minute = datetime_.minute;
    sensors_ = hal_.read_sensors();
    next_quote();
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::skip_break() {
    complete_break_block();
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::begin_web_portal_connect() {
    sync_stage_ = SyncStage::NONE;
    sync_result_expires_epoch_ = 0;
    flush_pending_config_edit();
    state_.screen = ScreenMode::WEB_CONFIG;
    state_.web_connecting = true;
    uint64_t now = hal_.get_epoch_seconds();
    state_.web_started_epoch = now;
    state_.last_tick_epoch = now;
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(PowerHint::LIGHT_SLEEP, 1U);
}

void AppController::complete_pending_web_connect() {
    if (!state_.web_connecting) return;
    state_.web_connecting = false;
    net_info_ = hal_.start_web_portal();
    datetime_ = hal_.get_datetime();
    sensors_ = hal_.read_sensors();
    state_.web_qr_wifi_mode = (net_info_.active && net_info_.ap_mode && !net_info_.ap_password.empty());
    uint64_t now = hal_.get_epoch_seconds();
    state_.web_started_epoch = now;
    state_.last_tick_epoch = now;
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

void AppController::toggle_web_portal() {
    sync_stage_ = SyncStage::NONE;
    sync_result_expires_epoch_ = 0;
    flush_pending_config_edit();
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        state_.web_connecting = false;
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
        state_.screen = ScreenMode::IDLE;
        uint64_t now = hal_.get_epoch_seconds();
        state_.last_idle_refresh_epoch = now;
        state_.last_activity_epoch = now;
        state_.last_rendered_minute = datetime_.minute;
        mark_dirty(true);
    } else {
        state_.web_connecting = false;
        net_info_ = hal_.start_web_portal();
        datetime_ = hal_.get_datetime();
        sensors_ = hal_.read_sensors();
        state_.screen = ScreenMode::WEB_CONFIG;
        state_.web_qr_wifi_mode = (net_info_.active && net_info_.ap_mode && !net_info_.ap_password.empty());
        uint64_t now = hal_.get_epoch_seconds();
        state_.web_started_epoch = now;
        state_.last_tick_epoch = now;
        mark_dirty(true);
    }
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

bool AppController::close_web_portal() {
    if (state_.screen != ScreenMode::WEB_CONFIG) return false;
    toggle_web_portal();
    return true;
}

QuoteTone AppController::desired_quote_tone() const {
    if (config_.quote_mode == QuoteMode::TOUGH_ONLY) return QuoteTone::TOUGH;
    if (config_.quote_mode == QuoteMode::MOTIVATE_ONLY) return QuoteTone::MOTIVATE;
    if (state_.screen == ScreenMode::POMODORO_BREAK) return QuoteTone::MOTIVATE;
    return (today_sessions() == 0) ? QuoteTone::TOUGH : QuoteTone::MOTIVATE;
}

uint32_t AppController::next_random_u32() {
    if (quote_rng_state_ == 0) {
        uint64_t seed = hal_.get_epoch_seconds() ^
                        (static_cast<uint64_t>(state_.active_quote_idx) * 0x9E3779B97F4A7C15ULL) ^
                        0xD1B54A32D192ED03ULL;
#ifndef PLATFORM_SIMULATOR
        seed ^= (static_cast<uint64_t>(esp_random()) << 32) ^ static_cast<uint64_t>(esp_random());
#endif
        quote_rng_state_ = (seed == 0) ? 0x123456789ABCDEFULL : seed;
    }
    uint64_t z = (quote_rng_state_ += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return static_cast<uint32_t>(z ^ (z >> 31));
}

void AppController::pick_quote_for_tone(bool advance_index) {
    clamp_indices();
    if (quotes_.empty()) return;
    QuoteTone target = desired_quote_tone();
    int n = static_cast<int>(quotes_.size());

    std::vector<int> candidates;
    candidates.reserve(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        if (quotes_[i].tone == target) candidates.push_back(i);
    }
    if (candidates.empty()) {
        for (int i = 0; i < n; ++i) candidates.push_back(i);
    }
    if (advance_index && candidates.size() > 1) {
        candidates.erase(std::remove(candidates.begin(), candidates.end(),
                                     state_.active_quote_idx),
                         candidates.end());
    }
    state_.active_quote_idx = candidates[next_random_u32() % candidates.size()];
}

void AppController::next_quote() {
    pick_quote_for_tone(true);
    mark_dirty(false);
}

void AppController::flush_pending_config_edit() {
    if (!config_edit_dirty_) return;
    Storage::save_config(hal_, config_);
    config_edit_dirty_ = false;
}

void AppController::cycle_profile() {
    if (config_.profiles.empty()) return;
    config_.active_profile_idx = (config_.active_profile_idx + 1) % static_cast<int>(config_.profiles.size());
    if (state_.screen == ScreenMode::POMODORO_EDIT) {
        config_edit_dirty_ = true;
    } else {
        Storage::save_config(hal_, config_);
    }
    if (state_.screen == ScreenMode::IDLE ||
        state_.screen == ScreenMode::MENU ||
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
    config_edit_dirty_ = true;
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
    last_selected_task_idx_ = idx;
    mark_dirty(false);
}

bool AppController::set_selected_task(int idx) {
    if (idx < 0 || idx >= static_cast<int>(tasks_.size())) return false;
    state_.selected_task_idx = idx;
    last_selected_task_idx_ = idx;
    mark_dirty(false);
    return true;
}

void AppController::touch_web_activity() {
    if (state_.screen != ScreenMode::WEB_CONFIG || !net_info_.active) return;
    uint64_t now = hal_.get_epoch_seconds();
    state_.web_started_epoch = now;
    state_.last_activity_epoch = now;
}

bool AppController::trigger_sync_now(bool show_ui) {
    std::vector<std::string> completed_sync_ids;
    for (const auto& t : tasks_) {
        if (!t.sync_id.empty() && t.done) {
            completed_sync_ids.push_back(t.sync_id);
        }
    }

    std::function<void(SyncStage)> progress_cb;
    if (show_ui) {
        sync_stage_ = SyncStage::WIFI;
        sync_result_expires_epoch_ = 0;
        if (immediate_render_cb_) immediate_render_cb_(false);
        progress_cb = [this](SyncStage st) {
            if (st != sync_stage_) {
                sync_stage_ = st;
                if (immediate_render_cb_) immediate_render_cb_(false);
            }
        };
    }

    SyncResult res = hal_.run_sync_detailed(config_.wifi_ssid, config_.wifi_password,
                                            config_.ical_url, config_.tasks_sync_url,
                                            completed_sync_ids, progress_cb);

    datetime_ = hal_.get_datetime();

    // Apply ICS deadlines independently whenever ICS succeeded (even if Tasks failed!)
    if (res.ics_ok && !res.ics_raw.empty()) {
        auto parsed = IcsParser::parse(res.ics_raw, datetime_.day_key(), config_.ical_filter_keywords);
        if (parsed.size() > 16) parsed.resize(16);
        std::vector<DeadlineItem> merged;
        // Preserve manual (non-ICS) deadlines, unless an incoming ICS event has the same title
        // (replaces legacy/stale dates saved before from_ics was persisted).
        for (const auto& d : deadlines_) {
            if (!d.from_ics) {
                std::string d_low = IcsParser::to_lower_utf8(d.title);
                bool replaced_by_ics = false;
                for (const auto& p : parsed) {
                    if (IcsParser::to_lower_utf8(p.title) == d_low) {
                        replaced_by_ics = true;
                        break;
                    }
                }
                if (!replaced_by_ics) merged.push_back(d);
            }
        }
        uint32_t next_id = 1;
        for (const auto& d : merged) {
            if (d.id >= next_id) next_id = d.id + 1;
        }
        for (auto p : parsed) {
            bool dup = false;
            for (const auto& existing : merged) {
                if (existing.target_day_key == p.target_day_key && existing.title == p.title) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                p.id = next_id++;
                p.from_ics = true;
                merged.push_back(std::move(p));
            }
        }
        std::sort(merged.begin(), merged.end(), [](const DeadlineItem& a, const DeadlineItem& b) {
            if (a.target_day_key != b.target_day_key) return a.target_day_key < b.target_day_key;
            return a.title < b.title;
        });
        if (merged.size() > 24) merged.resize(24);
        deadlines_ = std::move(merged);
        clamp_indices();
        Storage::save_deadlines(hal_, deadlines_);
    }

    // Apply Google Tasks independently whenever Tasks succeeded (even if ICS failed!)
    if (res.tasks_requested && res.tasks_ok) {
        if (res.tasks_raw.empty()) {
            res.tasks_ok = false;
            if (res.error_detail.empty()) res.error_detail = "Error Google Tasks";
        } else {
            std::vector<TaskItem> parsed_tasks;
            if (TaskSyncParser::parse(res.tasks_raw, parsed_tasks)) {
                constexpr size_t MAX_PUSHED_SYNC_IDS = 12;
                std::vector<bool> matched_existing(tasks_.size(), false);
                std::vector<TaskItem> merged_tasks;
                uint32_t next_id = 1;

                auto match_existing_idx = [&](const TaskItem& incoming) -> int {
                    if (!incoming.sync_id.empty()) {
                        for (size_t i = 0; i < tasks_.size(); ++i) {
                            if (!matched_existing[i] && !tasks_[i].sync_id.empty() &&
                                tasks_[i].sync_id == incoming.sync_id) {
                                return static_cast<int>(i);
                            }
                        }
                    }
                    std::string in_low = IcsParser::to_lower_utf8(incoming.title);
                    for (size_t i = 0; i < tasks_.size(); ++i) {
                        if (!matched_existing[i] && IcsParser::to_lower_utf8(tasks_[i].title) == in_low) {
                            return static_cast<int>(i);
                        }
                    }
                    return -1;
                };

                auto is_unpushed_completed_id = [&](const std::string& sid) -> bool {
                    for (size_t i = MAX_PUSHED_SYNC_IDS; i < completed_sync_ids.size(); ++i) {
                        if (completed_sync_ids[i] == sid) return true;
                    }
                    return false;
                };

                for (auto& pt : parsed_tasks) {
                    int ex_idx = match_existing_idx(pt);
                    if (ex_idx >= 0) {
                        matched_existing[static_cast<size_t>(ex_idx)] = true;
                        const TaskItem& ex = tasks_[static_cast<size_t>(ex_idx)];
                        pt.completed_pomodoros = ex.completed_pomodoros;
                        pt.target_pomodoros = ex.target_pomodoros;
                        if (pt.subject.empty()) pt.subject = ex.subject;
                        // Never revert a locally completed task back to undone if remote still lists it open
                        if (ex.done && !pt.done) pt.done = true;
                    }
                    pt.id = next_id++;
                    merged_tasks.push_back(std::move(pt));
                }

                // Preserve manual tasks AND synced tasks dropped by remote 20/30-task cap or 12-ID push cap
                for (size_t i = 0; i < tasks_.size(); ++i) {
                    if (matched_existing[i]) continue;
                    const TaskItem& ex = tasks_[i];
                    if (ex.sync_id.empty()) {
                        std::string ex_low = IcsParser::to_lower_utf8(ex.title);
                        bool dup = false;
                        for (const auto& mt : merged_tasks) {
                            if (IcsParser::to_lower_utf8(mt.title) == ex_low) {
                                dup = true;
                                break;
                            }
                        }
                        if (!dup && merged_tasks.size() < 40) {
                            TaskItem keep = ex;
                            keep.id = next_id++;
                            merged_tasks.push_back(std::move(keep));
                        }
                    } else {
                        const bool keep_undone_progress = (!ex.done && ex.completed_pomodoros > 0);
                        const bool keep_unpushed_done = (ex.done && is_unpushed_completed_id(ex.sync_id));
                        if ((keep_undone_progress || keep_unpushed_done) && merged_tasks.size() < 40) {
                            TaskItem keep = ex;
                            keep.id = next_id++;
                            merged_tasks.push_back(std::move(keep));
                        }
                    }
                }

                tasks_ = std::move(merged_tasks);
                clamp_indices();
                Storage::save_tasks(hal_, tasks_);
            } else {
                res.tasks_ok = false;
                res.error_detail = "Error Google Tasks";
            }
        }
    }

    has_synced_ = true;
    last_sync_ntp_ok_ = res.ntp_ok && (datetime_.year >= 2020);
    last_sync_ics_ok_ = res.ics_requested ? res.ics_ok : res.wifi_ok;
    last_sync_tasks_ok_ = res.tasks_requested ? res.tasks_ok : res.wifi_ok;

    const bool ok = res.wifi_ok && res.ntp_ok &&
                    (!res.ics_requested || res.ics_ok) &&
                    (!res.tasks_requested || res.tasks_ok);

    if (ok) {
        last_sync_error_.clear();
        state_.last_nightly_sync_day_key = datetime_.day_key();
        state_.last_auto_sync_epoch = hal_.get_epoch_seconds();
    } else if (!res.error_detail.empty()) {
        last_sync_error_ = res.error_detail;
    } else if (!res.wifi_ok) {
        last_sync_error_ = "Sin Wi-Fi";
    } else if (!res.ntp_ok) {
        last_sync_error_ = "Error NTP";
    } else if (res.ics_requested && !res.ics_ok) {
        last_sync_error_ = "Error Calendario";
    } else if (res.tasks_requested && !res.tasks_ok) {
        last_sync_error_ = "Error Google Tasks";
    } else {
        last_sync_error_ = "Error al sincronizar";
    }

    sensors_ = hal_.read_sensors();
    if (show_ui) {
        sync_stage_ = ok ? SyncStage::DONE_OK : SyncStage::DONE_ERROR;
        sync_result_expires_epoch_ = hal_.get_epoch_seconds() + (ok ? 4ULL : 6ULL);
        mark_dirty(true);
        sync_button_mode();
        hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
    } else {
        mark_dirty(false);
    }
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

bool AppController::update_stats(const AppStats& new_stats) {
    stats_ = new_stats;
    if (stats_.bonsai_completed_trees < 0) stats_.bonsai_completed_trees = 0;
    stats_.bonsai_species = std::clamp(stats_.bonsai_species, 0, 2);
    stats_.bonsai_vitality = std::clamp(stats_.bonsai_vitality, 0, 3);
    bool ok = Storage::save_stats(hal_, stats_);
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
    if (datetime_.year < 2020) return;
    if (config_.wifi_ssid.empty()) return;

    if (config_.nightly_sync_enabled) {
        uint32_t today = datetime_.day_key();
        if (state_.last_nightly_sync_day_key != today && datetime_.hour >= config_.nightly_sync_hour) {
            trigger_sync_now();
            return;
        }
    }

    if (config_.auto_sync_interval_hours > 0 && !config_.wifi_ssid.empty() &&
        datetime_.hour >= 8 && datetime_.hour < 23) {
        uint64_t now_ep = hal_.get_epoch_seconds();
        uint64_t interval_sec = static_cast<uint64_t>(config_.auto_sync_interval_hours) * 3600ULL;
        if (state_.last_auto_sync_epoch == 0) {
            state_.last_auto_sync_epoch = now_ep;
        } else if (now_ep >= state_.last_auto_sync_epoch + interval_sec) {
            bool ok = trigger_sync_now();
            if (!ok) {
                uint64_t backoff = std::min<uint64_t>(interval_sec, 3600ULL);
                state_.last_auto_sync_epoch = (now_ep + backoff > interval_sec)
                    ? (now_ep + backoff - interval_sec)
                    : 0ULL;
            }
        }
    }
}

void AppController::advance_elapsed(uint64_t now_epoch) {
    if (state_.last_tick_epoch == 0) {
        state_.last_tick_epoch = now_epoch;
        if (state_.last_activity_epoch == 0) state_.last_activity_epoch = now_epoch;
        if (state_.last_idle_refresh_epoch == 0) state_.last_idle_refresh_epoch = now_epoch;
        return;
    }
    if (now_epoch < state_.last_tick_epoch) {
        state_.last_tick_epoch = now_epoch;
        if (state_.last_activity_epoch > now_epoch) state_.last_activity_epoch = now_epoch;
        if (state_.last_idle_refresh_epoch > now_epoch) state_.last_idle_refresh_epoch = now_epoch;
        if (state_.web_started_epoch > now_epoch) state_.web_started_epoch = now_epoch;
        return;
    }

    if (sync_stage_ == SyncStage::DONE_OK || sync_stage_ == SyncStage::DONE_ERROR) {
        if (now_epoch >= sync_result_expires_epoch_ || now_epoch + 10ULL < sync_result_expires_epoch_) {
            sync_stage_ = SyncStage::NONE;
            sync_result_expires_epoch_ = 0;
            mark_dirty(true);
            sync_button_mode();
            hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
        }
    }

    uint64_t dt = now_epoch - state_.last_tick_epoch;
    datetime_ = hal_.get_datetime();

    constexpr uint64_t MAX_ACTIVE_DT_SEC = 3ULL * 3600ULL;
    constexpr uint64_t MAX_CLAMP_DT_SEC = 86400ULL;

    if (state_.screen == ScreenMode::POMODORO_FOCUS || state_.screen == ScreenMode::POMODORO_BREAK) {
        if (dt > 0) {
            state_.last_tick_epoch = now_epoch;
            // Guard against huge NTP / clock jumps completing a focus block as studied
            if (state_.screen == ScreenMode::POMODORO_FOCUS && dt > MAX_ACTIVE_DT_SEC) {
                state_.screen = ScreenMode::POMODORO_PAUSED;
                state_.posture_alert_active = false;
                mark_dirty(true);
                sync_button_mode();
                hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
                return;
            }
            int safe_dt = static_cast<int>(std::min<uint64_t>(dt, MAX_CLAMP_DT_SEC));
            state_.remaining_seconds -= safe_dt;
            if (state_.remaining_seconds <= 0) {
                if (state_.screen == ScreenMode::POMODORO_FOCUS) complete_focus_block();
                else complete_break_block();
                sync_button_mode();
            } else {
                int display_min = (state_.remaining_seconds + 59) / 60;
                if (display_min != state_.last_rendered_minute) {
                    state_.last_rendered_minute = display_min;
                    sensors_ = hal_.read_sensors();
                    if (state_.screen == ScreenMode::POMODORO_BREAK) {
                        state_.break_tip_idx = static_cast<uint8_t>((state_.break_tip_idx + 1) % 4);
                    }
                    bool trigger_posture = false;
                    if (state_.screen == ScreenMode::POMODORO_FOCUS &&
                        config_.posture_reminder_min > 0 && !state_.is_warmup) {
                        int elapsed_min = (state_.total_block_seconds - state_.remaining_seconds) / 60;
                        int interval = config_.posture_reminder_min;
                        int slot = (elapsed_min / interval) * interval;
                        if (elapsed_min > 0 && slot > 0 && slot != state_.last_posture_minute) {
                            state_.last_posture_minute = slot;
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
            if (dt > MAX_ACTIVE_DT_SEC) {
                state_.screen = ScreenMode::FLOWTIME_PAUSED;
                state_.posture_alert_active = false;
                mark_dirty(true);
                sync_button_mode();
                hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
                return;
            }
            int safe_dt = static_cast<int>(std::min<uint64_t>(dt, MAX_ACTIVE_DT_SEC));
            state_.flow_elapsed_seconds += safe_dt;
            int display_min = state_.flow_elapsed_seconds / 60;
            if (display_min != state_.last_rendered_minute) {
                state_.last_rendered_minute = display_min;
                sensors_ = hal_.read_sensors();
                bool trigger_posture = false;
                if (config_.posture_reminder_min > 0) {
                    int interval = config_.posture_reminder_min;
                    int slot = (display_min / interval) * interval;
                    if (display_min > 0 && slot > 0 && slot != state_.last_posture_minute) {
                        state_.last_posture_minute = slot;
                        trigger_posture = true;
                    }
                }
                if (trigger_posture) {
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

        if (config_.auto_hibernate_min > 0 &&
            now_epoch >= state_.last_activity_epoch + static_cast<uint64_t>(config_.auto_hibernate_min) * 60ULL) {
            enter_hibernate();
            return;
        }

        uint64_t refresh_sec = static_cast<uint64_t>(std::max(1, config_.idle_refresh_min)) * 60ULL;
        if (now_epoch >= state_.last_idle_refresh_epoch + refresh_sec) {
            state_.last_idle_refresh_epoch = now_epoch;
            sensors_ = hal_.read_sensors();
            pick_quote_for_tone(true);
            mark_dirty(true);
            hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
        }
    } else if (state_.screen == ScreenMode::HIBERNATE) {
        state_.last_tick_epoch = now_epoch;
        maybe_run_nightly_sync();
    } else if (state_.screen == ScreenMode::WEB_CONFIG) {
        if (state_.web_connecting) {
            if (!state_.dirty) {
                complete_pending_web_connect();
            }
            return;
        }
        state_.last_tick_epoch = now_epoch;
        uint64_t timeout_sec = net_info_.active
            ? static_cast<uint64_t>(config_.web_timeout_min) * 60ULL
            : 15ULL;
        if (now_epoch >= state_.web_started_epoch + timeout_sec) {
            toggle_web_portal();
        }
    } else if (state_.screen == ScreenMode::ZEN_BREAK ||
               (state_.screen == ScreenMode::BONSAI_VIEW &&
                state_.bonsai_return_screen == ScreenMode::POMODORO_BREAK)) {
        // Keep break timer ticking smoothly in the background without cutting off the reveal
        if (dt > 0) {
            state_.last_tick_epoch = now_epoch;
            int safe_dt = static_cast<int>(std::min<uint64_t>(dt, MAX_CLAMP_DT_SEC));
            if (state_.remaining_seconds > 0) {
                state_.remaining_seconds = std::max(0, state_.remaining_seconds - safe_dt);
            }
            if (state_.remaining_seconds <= 0) {
                complete_break_block();
                sync_button_mode();
                hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
            }
        }
    } else if (state_.screen == ScreenMode::MENU ||
               state_.screen == ScreenMode::TASKS ||
               state_.screen == ScreenMode::POMODORO_EDIT ||
               state_.screen == ScreenMode::DEADLINES ||
               state_.screen == ScreenMode::BONSAI_VIEW ||
               state_.screen == ScreenMode::STATS) {
        state_.last_tick_epoch = now_epoch;
        if (now_epoch >= state_.last_activity_epoch + 300ULL) {
            flush_pending_config_edit();
            state_.screen = ScreenMode::IDLE;
            state_.last_idle_refresh_epoch = now_epoch;
            state_.last_rendered_minute = datetime_.minute;
            mark_dirty(false);
            sync_button_mode();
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
        state_.warmup_extended = false;
        state_.warmup_action_idx = 0;
        state_.screen = ScreenMode::WARMUP_DONE;
        state_.just_completed_block = true;
        state_.block_end_flash = true;
        sensors_ = hal_.read_sensors();
        mark_dirty(true);
        return;
    }

    const auto& p = config_.current_profile();
    if (state_.warmup_extended) {
        int extra_min = std::max(0, p.focus_min - 5);
        record_completed_session(extra_min, false, 5);
        state_.warmup_extended = false;
    } else {
        record_completed_session(p.focus_min);
    }

    if (!tasks_.empty() && state_.selected_task_idx < static_cast<int>(tasks_.size())) {
        tasks_[state_.selected_task_idx].completed_pomodoros++;
        Storage::save_tasks(hal_, tasks_);
    }

    state_.return_to_flowtime = false;
    state_.is_long_break = (state_.current_cycle >= p.cycles_before_long);
    int break_min = state_.is_long_break ? p.long_break_min : p.short_break_min;
    state_.screen = ScreenMode::POMODORO_BREAK;
    state_.break_action_idx = 0;
    state_.break_tip_idx = static_cast<uint8_t>((state_.break_tip_idx + 1) % 4);
    pick_quote_for_tone(true);
    state_.total_block_seconds = break_min * 60;
    state_.remaining_seconds = state_.total_block_seconds;
    state_.last_rendered_minute = break_min;
    state_.just_completed_block = true;
    state_.zen_step = 0;
    state_.block_end_flash = true;
    state_.posture_alert_active = false;
    state_.last_posture_minute = -1;
    sensors_ = hal_.read_sensors();
    mark_dirty(true);
}

void AppController::complete_break_block() {
    state_.zen_step = 0;
    state_.block_end_flash = true;
    if (state_.return_to_flowtime) {
        start_flowtime();
        return;
    }
    const auto& p = config_.current_profile();
    if (state_.is_long_break) state_.current_cycle = 1;
    else                      state_.current_cycle++;
    state_.is_long_break = false;
    state_.is_warmup = false;
    state_.warmup_extended = false;
    state_.posture_alert_active = false;
    state_.last_posture_minute = -1;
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
    int max_gap = 1 + std::max(0, config_.streak_grace_days);
    int diff = days_ago(stats_.last_active_day_key);
    return (diff <= max_gap) ? stats_.current_streak_days : 0;
}

bool AppController::streak_broken() const {
    if (stats_.last_active_day_key == 0 || stats_.current_streak_days <= 0) return false;
    int max_gap = 1 + std::max(0, config_.streak_grace_days);
    return days_ago(stats_.last_active_day_key) > max_gap;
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

int AppController::calculate_focus_xp(int minutes) {
    if (minutes < 5)  return 0;
    if (minutes < 10) return 10;
    if (minutes < 40) return 25;
    if (minutes < 60) return 35;
    return 50;
}

void AppController::record_completed_session(int minutes, bool count_as_new_session, int prev_logged_minutes) {
    datetime_ = hal_.get_datetime();
    uint32_t today = datetime_.day_key();

    if (count_as_new_session) {
        if (stats_.last_active_day_key == 0) {
            stats_.current_streak_days = 1;
            stats_.last_active_day_key = today;
        } else if (stats_.last_active_day_key != today) {
            int64_t diff = day_key_to_serial(today) - day_key_to_serial(stats_.last_active_day_key);
            int64_t max_gap = 1 + std::max(0, config_.streak_grace_days);
            if (diff >= 1 && diff <= max_gap) {
                stats_.current_streak_days++;
                stats_.last_active_day_key = today;
            } else if (diff > max_gap) {
                stats_.current_streak_days = 1;
                stats_.last_active_day_key = today;
            }
            // If diff < 0 (clock moved backward), never overwrite last_active_day_key backward!
        }
        if (stats_.current_streak_days > stats_.best_streak_days) {
            stats_.best_streak_days = stats_.current_streak_days;
        }

        stats_.total_sessions++;
        stats_.total_minutes += minutes;
        stats_.bonsai_xp += calculate_focus_xp(minutes);
        if (stats_.bonsai_vitality < 3) stats_.bonsai_vitality++;
    } else {
        // Extension of an already-logged warmup session: add only remaining minutes & XP delta
        stats_.total_minutes += minutes;
        int xp_delta = std::max(0, calculate_focus_xp(prev_logged_minutes + minutes) -
                                   calculate_focus_xp(prev_logged_minutes));
        stats_.bonsai_xp += xp_delta;
    }

    bool found = false;
    for (auto& rec : stats_.history) {
        if (rec.day_key == today) {
            if (count_as_new_session) rec.sessions++;
            rec.focus_minutes += minutes;
            rec.weekday = datetime_.weekday;
            found = true;
            break;
        }
    }
    if (!found) {
        stats_.history.push_back({today, datetime_.weekday, count_as_new_session ? 1 : 0, minutes, 0});
        std::sort(stats_.history.begin(), stats_.history.end(),
                  [](const DailyRecord& a, const DailyRecord& b) { return a.day_key < b.day_key; });
        while (stats_.history.size() > 14) stats_.history.erase(stats_.history.begin());
    }
    Storage::save_stats(hal_, stats_);
}

void AppController::record_abandoned_session() {
    datetime_ = hal_.get_datetime();
    uint32_t today = datetime_.day_key();
    stats_.total_abandoned++;
    if (stats_.bonsai_vitality > 0) stats_.bonsai_vitality--;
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
        std::sort(stats_.history.begin(), stats_.history.end(),
                  [](const DailyRecord& a, const DailyRecord& b) { return a.day_key < b.day_key; });
        while (stats_.history.size() > 14) stats_.history.erase(stats_.history.begin());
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
    if (sync_stage_ != SyncStage::NONE) return 2U;
    switch (state_.screen) {
        case ScreenMode::POMODORO_FOCUS:
        case ScreenMode::POMODORO_BREAK:
        case ScreenMode::ZEN_BREAK: {
            int rem = state_.remaining_seconds;
            if (rem <= 0) return 1;
            int mod = rem % 60;
            return static_cast<uint32_t>(mod == 0 ? 60 : mod);
        }
        case ScreenMode::FLOWTIME_FOCUS: {
            int mod = state_.flow_elapsed_seconds % 60;
            return static_cast<uint32_t>(60 - mod);
        }
        case ScreenMode::IDLE: {
            uint32_t base = static_cast<uint32_t>(std::max(1, config_.idle_refresh_min)) * 60U;
            uint32_t auto_s = seconds_until_next_auto_sync();
            return (auto_s > 0 && auto_s < base) ? auto_s : base;
        }
        case ScreenMode::HIBERNATE: {
            uint32_t night_s = config_.nightly_sync_enabled ? seconds_until_nightly_sync() : 0U;
            uint32_t auto_s = seconds_until_next_auto_sync();
            if (night_s == 0U) return auto_s;
            if (auto_s == 0U) return night_s;
            return std::min(night_s, auto_s);
        }
        case ScreenMode::WEB_CONFIG:
            if (state_.web_connecting) return 1U;
            if (!net_info_.active) {
                uint64_t now = state_.last_tick_epoch;
                if (now >= state_.web_started_epoch + 15ULL) return 1;
                return static_cast<uint32_t>((state_.web_started_epoch + 15ULL) - now);
            }
            return 0;
        case ScreenMode::MENU:
        case ScreenMode::TASKS:
        case ScreenMode::POMODORO_EDIT:
        case ScreenMode::DEADLINES:
        case ScreenMode::STATS:
            return 300;
        case ScreenMode::BONSAI_VIEW:
            if (state_.bonsai_return_screen == ScreenMode::POMODORO_BREAK) {
                int rem = state_.remaining_seconds;
                if (rem <= 0) return 1;
                int mod = rem % 60;
                return static_cast<uint32_t>(mod == 0 ? 60 : mod);
            }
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
    if (sync_stage_ != SyncStage::NONE) return PowerHint::LIGHT_SLEEP;
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        if (state_.web_connecting) return PowerHint::LIGHT_SLEEP;
        return net_info_.active ? PowerHint::WIFI_PORTAL : PowerHint::LIGHT_SLEEP;
    }
    if (state_.screen == ScreenMode::IDLE || state_.screen == ScreenMode::HIBERNATE) {
        return PowerHint::DEEP_SLEEP;
    }
    return PowerHint::LIGHT_SLEEP;
}

// ============================================================================
// Passive Evolving Bonsai (xp, vitality hearts, seasonal species)
// ============================================================================

int AppController::bonsai_stage() const {
    if (stats_.bonsai_xp >= 700) return 4;
    if (stats_.bonsai_xp >= 350) return 3;
    if (stats_.bonsai_xp >= 150) return 2;
    if (stats_.bonsai_xp >= 50)  return 1;
    return 0;
}

const char* AppController::bonsai_stage_name() const {
    static const char* NAMES[5] = {
        "Semilla", "Brote", "Bonsái", "Floración", "Jardín Zen"
    };
    return NAMES[bonsai_stage()];
}

void AppController::bonsai_stage_bounds(int& out_cur_floor, int& out_next_xp) const {
    static const int FLOORS[5] = {0, 50, 150, 350, 700};
    static const int NEXTS[5]  = {50, 150, 350, 700, 700};
    int s = bonsai_stage();
    out_cur_floor = FLOORS[s];
    out_next_xp = NEXTS[s];
}

void AppController::open_bonsai_view(ScreenMode return_to) {
    state_.bonsai_return_screen = return_to;
    state_.screen = ScreenMode::BONSAI_VIEW;
    mark_dirty(false);
    sync_button_mode();
}

void AppController::enter_hibernate() {
    sync_stage_ = SyncStage::NONE;
    sync_result_expires_epoch_ = 0;
    flush_pending_config_edit();
    if (state_.screen == ScreenMode::WEB_CONFIG) {
        state_.web_connecting = false;
        hal_.stop_web_portal();
        net_info_ = hal_.get_network_info();
    }
    state_.screen = ScreenMode::HIBERNATE;
    state_.posture_alert_active = false;
    sensors_ = hal_.read_sensors();
    mark_dirty(true);
    sync_button_mode();
    hal_.set_power_hint(recommended_power_hint(), recommended_sleep_seconds());
}

uint32_t AppController::seconds_until_nightly_sync() const {
    int now_sec = datetime_.hour * 3600 + datetime_.minute * 60 + datetime_.second;
    int target_sec = std::clamp(config_.nightly_sync_hour, 0, 23) * 3600;
    int delta = target_sec - now_sec;
    if (delta <= 0) delta += 24 * 3600; // Next day
    return static_cast<uint32_t>(delta);
}

uint32_t AppController::seconds_until_next_auto_sync() const {
    if (config_.auto_sync_interval_hours <= 0 || config_.wifi_ssid.empty()) return 0U;
    uint64_t interval_sec = static_cast<uint64_t>(config_.auto_sync_interval_hours) * 3600ULL;
    uint64_t now_ep = state_.last_tick_epoch;
    uint64_t rem = 60ULL;
    if (state_.last_auto_sync_epoch > 0 && now_ep >= state_.last_auto_sync_epoch) {
        uint64_t target = state_.last_auto_sync_epoch + interval_sec;
        rem = (target > now_ep) ? (target - now_ep) : 60ULL;
    }
    int now_sec_of_day = datetime_.hour * 3600 + datetime_.minute * 60 + datetime_.second;
    if (now_sec_of_day >= 8 * 3600 && static_cast<uint64_t>(now_sec_of_day) + rem < 23ULL * 3600ULL) {
        return static_cast<uint32_t>(rem);
    }
    if (now_sec_of_day < 8 * 3600) {
        return static_cast<uint32_t>(8 * 3600 - now_sec_of_day);
    }
    return static_cast<uint32_t>((24 * 3600 - now_sec_of_day) + 8 * 3600);
}
