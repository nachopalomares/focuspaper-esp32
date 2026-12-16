#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct PomodoroProfile {
    std::string name;
    int focus_min = 25;
    int short_break_min = 5;
    int long_break_min = 15;
    int cycles_before_long = 4;
};

struct TaskItem {
    uint32_t id = 0;
    std::string title;
    bool done = false;
    int completed_pomodoros = 0;
};

struct DeadlineItem {
    uint32_t id = 0;
    std::string title;
    uint32_t target_day_key = 20261224; // YYYYMMDD
};

enum class QuoteTone : uint8_t {
    MOTIVATE = 0,
    TOUGH = 1      // Direct pressure / "guilt" quotes to push you to start studying
};

enum class QuoteMode : uint8_t {
    AUTO = 0,      // Tough quotes when today_sessions == 0, motivational once you start
    TOUGH_ONLY = 1,
    MOTIVATE_ONLY = 2
};

struct QuoteItem {
    std::string text;
    std::string author;
    QuoteTone tone = QuoteTone::MOTIVATE;
};

struct DailyRecord {
    uint32_t day_key = 0;   // YYYYMMDD
    int weekday = 0;        // 0=Mon..6=Sun
    int sessions = 0;
    int focus_minutes = 0;
    int abandoned = 0;
};

struct AppConfig {
    std::vector<PomodoroProfile> profiles;
    int active_profile_idx = 0;
    int daily_goal_sessions = 6;
    int idle_refresh_min = 30;       // No clock -> 30 min quote rotation = 4-6+ months battery!
    int web_timeout_min = 5;
    int posture_reminder_min = 10;   // Periodic jaw/shoulders/posture check during focus (0 = off)
    int streak_grace_days = 1;       // Rest days allowed without breaking streak (0=strict, 1=1 day off, 2=weekend)
    int auto_hibernate_min = 120;    // Auto-hibernate after inactivity on IDLE (0 = off)
    QuoteMode quote_mode = QuoteMode::AUTO;

    // Nightly ~4s Wi-Fi sync (NTP clock + optional Apple iCloud .ics calendar)
    bool nightly_sync_enabled = true;
    int nightly_sync_hour = 4;       // 04:00 AM
    std::string ical_url;            // webcal:// or https:// iCloud public calendar (.ics)

    std::string wifi_ssid;
    std::string wifi_password;

    const PomodoroProfile& current_profile() const {
        static const PomodoroProfile fallback{"Clásico", 25, 5, 15, 4};
        if (profiles.empty()) return fallback;
        int idx = active_profile_idx;
        if (idx < 0 || idx >= static_cast<int>(profiles.size())) idx = 0;
        return profiles[idx];
    }
};

struct AppStats {
    int current_streak_days = 0;
    int best_streak_days = 0;
    uint32_t last_active_day_key = 0;
    int total_sessions = 0;
    int total_minutes = 0;
    int total_abandoned = 0;
    int bonsai_xp = 0;
    int bonsai_vitality = 3;         // 0..3 hearts
    uint32_t badges_mask = 0;        // 12-bit mask (bits 0..11)
    int challenges_won = 0;
    int crates_opened = 0;
    std::vector<DailyRecord> history; // last 14 days
};

enum class ScreenMode : uint8_t {
    IDLE = 0,
    MENU,             // Scrollable launcher menu (1x from IDLE)
    POMODORO_FOCUS,
    POMODORO_PAUSED,
    POMODORO_BREAK,
    BREAK_CHALLENGE,  // 3-round mental express challenge (break reward only)
    REWARD_CRATE,     // Mystery box & pixel-art badge reveal (break reward only)
    BONSAI_VIEW,      // Evolving Bonsai + 12-badge collection viewer
    CONFIRM_ABANDON,  // Anti-abandon friction screen ("¿Te rindes ya?")
    WARMUP_DONE,      // End of 5-min anti-procrastination warmup -> extend or Flowtime
    FLOWTIME_FOCUS,   // Count-up free focus mode -> proportional 1/5 break
    FLOWTIME_PAUSED,
    TASKS,
    POMODORO_EDIT,
    DEADLINES,        // Scrollable exam/delivery countdowns
    STATS,
    WEB_CONFIG,
    HIBERNATE         // End-of-day frozen summary + indefinite deep sleep (~20 uA)
};

// Compact runtime state (persisted in RTC_DATA_ATTR across ESP32-S3 deep sleep)
struct SessionState {
    ScreenMode screen = ScreenMode::IDLE;
    ScreenMode abandon_return_screen = ScreenMode::POMODORO_FOCUS;
    int remaining_seconds = 25 * 60;
    int total_block_seconds = 25 * 60;
    int flow_elapsed_seconds = 0;     // Used in Flowtime count-up mode
    bool return_to_flowtime = false;  // Break came from Flowtime vs Pomodoro
    bool is_warmup = false;           // 5-min anti-procrastination micro-start
    int current_cycle = 1;            // 1..cycles_before_long
    bool is_long_break = false;
    int menu_idx = 0;                 // Selected row in scrollable MENU (0..8)
    int selected_task_idx = 0;
    int selected_deadline_idx = 0;
    int edit_field_idx = 0;           // 0=Focus, 1=Short, 2=Long, 3=Cycles, 4=Profile
    int active_quote_idx = 0;
    int posture_tip_idx = 0;
    bool posture_alert_active = false;
    bool break_reward_available = false; // Unlocked only upon completing a focus block
    uint32_t challenge_seed = 1;
    int challenge_round = 0;             // 0..2
    int challenge_selected = 0;          // 0..2
    int challenge_score = 0;             // 0..3
    int challenge_last_xp = 0;
    bool crate_opened = false;
    int crate_badge_idx = 0;             // 0..11
    bool crate_badge_is_new = false;
    bool bonsai_show_collection = false;
    ScreenMode bonsai_return_screen = ScreenMode::MENU;
    int partial_refresh_count = 0;
    uint32_t last_nightly_sync_day_key = 0;
    uint64_t last_tick_epoch = 0;
    uint64_t web_started_epoch = 0;
    uint64_t last_idle_refresh_epoch = 0;
    int last_rendered_minute = -1;
    bool just_completed_block = false;
    bool dirty = true;
    bool force_full_refresh = true;
};
