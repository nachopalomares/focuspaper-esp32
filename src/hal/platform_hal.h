#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Heltec Wireless Paper has 1 programmable physical button (PRG, GPIO 0)
enum class ButtonId : uint8_t {
    PRG = 0
};

enum class ButtonGesture : uint8_t {
    NONE = 0,
    SHORT_PRESS,   // 1x
    DOUBLE_PRESS,  // 2x
    TRIPLE_PRESS,  // 3x (quick sync on Deadlines / Home)
    QUAD_PRESS,    // 4x (quick Wi-Fi Portal from Menu)
    LONG_PRESS     // Hold (~0.75s)
};

struct ButtonEvent {
    ButtonId id = ButtonId::PRG;
    ButtonGesture gesture = ButtonGesture::NONE;
};

struct DateTime {
    int year = 2026;
    int month = 12;      // 1..12
    int day = 14;        // 1..31
    int hour = 19;       // 0..23
    int minute = 0;      // 0..59
    int second = 0;      // 0..59
    int weekday = 0;     // 0=Mon .. 6=Sun

    uint32_t day_key() const {
        return static_cast<uint32_t>(year * 10000 + month * 100 + day);
    }
};

struct SensorData {
    int battery_pct = 90;
    float battery_v = 4.08f;
    bool usb_powered = false;
    bool time_synced = true;

    // Step in 5% increments above 10% (100, 95, 90, ..., 15), and 1-by-1 at <= 10% (10..0)
    int display_battery_pct() const {
        int p = battery_pct;
        if (p < 0) p = 0;
        if (p > 100) p = 100;
        if (p <= 10) return p;
        return ((p + 4) / 5) * 5;
    }
};

struct NetworkInfo {
    bool active = false;
    bool ap_mode = false;
    std::string ssid;
    std::string ap_password;
    std::string ip;
    std::string url;
    std::string portal_pin;
};

struct SyncResult {
    bool wifi_ok = false;
    bool ntp_ok = false;
    bool ics_ok = false;
    bool tasks_ok = false;
    bool ics_requested = false;
    bool tasks_requested = false;
    std::string ics_raw;
    std::string tasks_raw;
    std::string error_detail;
};

enum class PowerHint : uint8_t {
    DEEP_SLEEP,      // ~20 uA on Heltec Wireless Paper (IDLE / HIBERNATE)
    LIGHT_SLEEP,     // ~1 mA on Heltec Wireless Paper (instant wakeup in active sessions / menus)
    ACTIVE_RENDER,   // ~40 mA brief wakeup for e-Paper refresh
    WIFI_PORTAL      // ~110 mA local HTTP config portal active
};

enum class SyncStage : uint8_t {
    NONE = 0,
    WIFI,        // 25%: connecting Wi-Fi
    NTP,         // 55%: syncing NTP clock
    FETCHING,    // 80%: fetching Apple Calendar & Google Tasks
    DONE_OK,     // 100%: synced confirmation card (~2s)
    DONE_ERROR   // Error card (~3s)
};

// Minimal, zero-overhead Hardware Abstraction Layer shared by Mac Simulator & Heltec Wireless Paper
class IPlatformHAL {
public:
    virtual ~IPlatformHAL() = default;

    // Display (250x122 1-bit row-padded MSB-first framebuffer, 3,904 bytes; 1=white, 0=black)
    virtual void display_flush(const uint8_t* framebuffer, bool full_refresh) = 0;

    // Time & battery
    virtual DateTime get_datetime() = 0;
    virtual uint64_t get_epoch_seconds() = 0;
    virtual SensorData read_sensors() = 0;

    // File storage (LittleFS on ESP32-S3, ./data/ on Mac)
    virtual bool storage_ready() const { return true; }
    virtual bool read_file(const std::string& name, std::string& out_content) = 0;
    virtual bool write_file(const std::string& name, const std::string& content) = 0;

    // On-demand Wi-Fi / HTTP portal
    virtual NetworkInfo start_web_portal() = 0;
    virtual void stop_web_portal() = 0;
    virtual NetworkInfo get_network_info() = 0;

    // Brief (~4s) Wi-Fi sync: NTP clock + optional iCloud .ics calendar + optional bidirectional Google Tasks
    virtual bool run_nightly_sync(const std::string& wifi_ssid,
                                  const std::string& wifi_pass,
                                  const std::string& ical_url,
                                  std::string& out_ics_payload,
                                  const std::string& tasks_sync_url,
                                  const std::vector<std::string>& completed_sync_ids,
                                  std::string& out_tasks_json) = 0;

    // Decoupled per-subsystem sync (defaults to wrapping run_nightly_sync for MockHAL/SimPlatform)
    virtual SyncResult run_sync_detailed(const std::string& wifi_ssid,
                                         const std::string& wifi_pass,
                                         const std::string& ical_url,
                                         const std::string& tasks_sync_url,
                                         const std::vector<std::string>& completed_sync_ids,
                                         std::function<void(SyncStage)> progress_cb = nullptr) {
        SyncResult res;
        res.ics_requested = !ical_url.empty();
        res.tasks_requested = !tasks_sync_url.empty();
        if (progress_cb) set_sync_progress_callback(progress_cb);
        bool ok = run_nightly_sync(wifi_ssid, wifi_pass,
                                   ical_url, res.ics_raw,
                                   tasks_sync_url, completed_sync_ids,
                                   res.tasks_raw);
        if (progress_cb) set_sync_progress_callback(nullptr);
        res.wifi_ok = ok;
        res.ntp_ok = ok;
        res.ics_ok = res.ics_requested ? (ok && !res.ics_raw.empty()) : ok;
        res.tasks_ok = res.tasks_requested ? (ok && !res.tasks_raw.empty()) : ok;
        return res;
    }

    // Optional progress callback during manual sync (for on-screen e-Paper animation)
    virtual void set_sync_progress_callback(std::function<void(SyncStage)> cb) { (void)cb; }

    // Enable or disable multi-click buffering (false => 0 ms SHORT_PRESS latency on release)
    virtual void set_button_multi_click_enabled(bool /*enabled*/) {}

    // Power & deep sleep scheduling
    virtual void set_power_hint(PowerHint hint, uint32_t next_wakeup_seconds) = 0;
};
