#pragma once

#include "core/data_model.h"
#include "hal/platform_hal.h"
#include <string>
#include <vector>

struct ChallengeQuestion {
    std::string category;
    std::string prompt;
    std::string options[3];
    int correct_idx = 0;
};

struct BadgeInfo {
    const char* name;
    const char* rarity; // "COMÚN", "RARO", "ÉPICO"
    int tier;           // 0=Común, 1=Raro, 2=Épico
};

class AppController {
public:
    static constexpr int MENU_ITEM_COUNT = 10;
    static constexpr int BADGE_COUNT = 12;

    static const BadgeInfo& badge_info(int idx);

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
    void toggle_web_portal();
    void next_quote();
    void cycle_profile();
    void step_edit_field();
    void toggle_task_done(int idx);
    void select_task(int idx);
    bool trigger_sync_now();
    void enter_hibernate();

    // Break reward: Reto Mental Express + Mystery Crate + Bonsai
    void start_break_challenge();
    void submit_challenge_answer();
    void open_reward_crate();
    void open_bonsai_view(ScreenMode return_to);
    ChallengeQuestion current_challenge_question() const;
    int bonsai_stage() const;
    const char* bonsai_stage_name() const;
    void bonsai_stage_bounds(int& out_cur_floor, int& out_next_xp) const;
    int unlocked_badges_count() const;

    // Mutators for Web API
    bool update_config(const AppConfig& new_cfg);
    bool update_tasks(const std::vector<TaskItem>& new_tasks);
    bool update_deadlines(const std::vector<DeadlineItem>& new_deadlines);
    bool update_quotes(const std::vector<QuoteItem>& new_quotes);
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

    // Helpers for UI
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
    PowerHint recommended_power_hint() const;

    bool needs_render() const { return state_.dirty; }
    bool consume_render_request(bool& out_full_refresh);

private:
    void activate_menu_item();
    void advance_elapsed(uint64_t now_epoch);
    void maybe_run_nightly_sync();
    void complete_focus_block();
    void complete_break_block();
    void record_completed_session(int minutes);
    void record_abandoned_session();
    void clamp_indices();
    void mark_dirty(bool force_full = false);
    QuoteTone desired_quote_tone() const;
    void pick_quote_for_tone(bool advance_index);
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
    uint64_t last_activity_epoch_ = 0;
};
