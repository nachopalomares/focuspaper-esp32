#pragma once

#include "core/data_model.h"
#include "hal/platform_hal.h"
#include <functional>
#include <string>
#include <vector>

class AppController {
public:
    static constexpr int MENU_PRIMARY_COUNT = 7;
    static constexpr int MENU_SECONDARY_COUNT = 5;
    static constexpr int MENU_ITEM_COUNT = MENU_PRIMARY_COUNT;

    explicit AppController(IPlatformHAL& hal);

    void init(bool restored_from_deep_sleep = false);
    void on_button(ButtonEvent ev);
    void tick();

    // Actions callable from button, menu, or Local Web Portal
    void start_focus();
    void start_warmup();
    void continue_from_warmup();
    void start_flowtime(int initial_minutes = 0);
    void finish_flowtime();
    void toggle_pause();
    void request_abandon_or_cancel();
    void confirm_abandon();
    void cancel_session();
    void skip_break();
    void begin_web_portal_connect();
    void toggle_web_portal();
    bool close_web_portal();
    void touch_web_activity();
    void next_quote();
    void cycle_profile();
    void step_edit_field();
    void toggle_task_done(int idx);
    void select_task(int idx);
    bool set_selected_task(int idx);
    bool trigger_sync_now(bool show_ui = false);
    void enter_hibernate();
    void set_immediate_render_callback(std::function<void(bool)> cb) { immediate_render_cb_ = std::move(cb); }
    SyncStage sync_stage() const { return sync_stage_; }

    // Passive evolving Bonsai
    void open_bonsai_view(ScreenMode return_to);
    int bonsai_stage() const;
    const char* bonsai_stage_name() const;
    void bonsai_stage_bounds(int& out_cur_floor, int& out_next_xp) const;

    // Mutators for Web API
    bool update_config(const AppConfig& new_cfg);
    bool update_tasks(const std::vector<TaskItem>& new_tasks);
    bool update_deadlines(const std::vector<DeadlineItem>& new_deadlines);
    bool update_quotes(const std::vector<QuoteItem>& new_quotes);
    bool update_stats(const AppStats& new_stats);
    void reset_stats();

    // Accessors
    const AppConfig& config() const { return config_; }
    const std::vector<TaskItem>& tasks() const { return tasks_; }
    const std::vector<DeadlineItem>& deadlines() const { return deadlines_; }
    const std::vector<QuoteItem>& quotes() const { return quotes_; }
    const AppStats& stats() const { return stats_; }
    const SessionState& state() const { return state_; }
    SessionState& mutable_state() { return state_; }
    const SensorData& last_sensors() const { return sensors_; }
    const DateTime& last_datetime() const { return datetime_; }
    const NetworkInfo& network_info() const { return net_info_; }
    bool last_sync_ntp_ok() const { return last_sync_ntp_ok_; }
    bool last_sync_ics_ok() const { return last_sync_ics_ok_; }
    bool last_sync_tasks_ok() const { return last_sync_tasks_ok_; }
    bool has_synced() const { return has_synced_; }
    bool storage_ok() const { return hal_.storage_ready(); }
    const std::string& last_sync_error() const { return last_sync_error_; }

    // Helpers for UI
    int menu_item_count() const;
    int pause_action_count() const;
    PauseAction pause_action_at(int idx) const;
    PauseAction current_pause_action() const;
    int tasks_row_count() const;
    int deadlines_row_count() const;
    const char* current_break_tip() const;
    bool can_replant_bonsai() const;
    int today_sessions() const;
    int today_minutes() const;
    int today_abandoned() const;
    int effective_streak_days() const;
    bool streak_broken() const;
    int flowtime_suggested_break_min() const;
    int days_until(uint32_t target_day_key) const;
    int days_ago(uint32_t past_day_key) const;
    const DeadlineItem* nearest_deadline(int& out_days_left) const;
    const TaskItem* active_task() const;
    const QuoteItem& active_quote() const;
    uint32_t recommended_sleep_seconds() const;
    uint32_t seconds_until_nightly_sync() const;
    uint32_t seconds_until_next_auto_sync() const;
    PowerHint recommended_power_hint() const;

    bool needs_render() const { return state_.dirty; }
    bool consume_render_request(bool& out_full_refresh);
    bool consume_flash_alert();

private:
    void activate_menu_item();
    void complete_pending_web_connect();
    void replant_bonsai();
    void advance_elapsed(uint64_t now_epoch);
    void maybe_run_nightly_sync();
    void complete_focus_block();
    void complete_break_block();
    void record_completed_session(int minutes, bool count_as_new_session = true, int prev_logged_minutes = 0);
    void record_abandoned_session();
    void flush_pending_config_edit();
    static int calculate_focus_xp(int minutes);
    void clamp_indices();
    void advance_to_next_undone_task();
    void sync_button_mode();
    void mark_dirty(bool force_full = false);
    QuoteTone desired_quote_tone() const;
    void pick_quote_for_tone(bool advance_index);
    uint32_t next_random_u32();
    static int64_t day_key_to_serial(uint32_t day_key);

    IPlatformHAL& hal_;
    AppConfig config_;
    std::vector<TaskItem> tasks_;
    std::vector<DeadlineItem> deadlines_;
    std::vector<QuoteItem> quotes_;
    AppStats stats_;
    SessionState state_;
    SensorData sensors_;
    DateTime datetime_;
    NetworkInfo net_info_;
    bool config_edit_dirty_ = false;
    int last_selected_task_idx_ = 0;
    bool last_sync_ntp_ok_ = false;
    bool last_sync_ics_ok_ = false;
    bool last_sync_tasks_ok_ = false;
    bool has_synced_ = false;
    std::string last_sync_error_;
    SyncStage sync_stage_ = SyncStage::NONE;
    uint64_t sync_result_expires_epoch_ = 0;
    std::function<void(bool)> immediate_render_cb_;
    uint64_t quote_rng_state_ = 0;
};
