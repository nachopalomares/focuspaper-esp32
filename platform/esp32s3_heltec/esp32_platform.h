#pragma once

#ifndef PLATFORM_SIMULATOR

#include "core/app_controller.h"
#include "hal/platform_hal.h"
#include <cstdint>
#include <string>

// Hardware Abstraction Layer for Heltec Wireless Paper (ESP32-S3FN8)
class Esp32HeltecPlatform : public IPlatformHAL {
public:
    Esp32HeltecPlatform();
    ~Esp32HeltecPlatform() override = default;

    void begin();
    bool was_deep_sleep_wakeup() const;
    void save_rtc_state(const SessionState& st);
    bool load_rtc_state(SessionState& st);

    void poll_button_and_web(AppController& app);
    bool should_enter_deep_sleep(const AppController& app) const;
    void enter_deep_sleep(const SessionState& st);
    bool should_enter_light_sleep(const AppController& app) const;
    void enter_light_sleep(AppController& app);

    // IPlatformHAL overrides
    void display_flush(const uint8_t* framebuffer, bool full_refresh) override;
    DateTime get_datetime() override;
    uint64_t get_epoch_seconds() override;
    SensorData read_sensors() override;
    bool read_file(const std::string& name, std::string& out_content) override;
    bool write_file(const std::string& name, const std::string& content) override;
    bool storage_ready() const override { return fs_mounted_; }
    NetworkInfo start_web_portal() override;
    void stop_web_portal() override;
    NetworkInfo get_network_info() override;
    SyncResult run_sync_detailed(const std::string& wifi_ssid,
                                 const std::string& wifi_pass,
                                 const std::string& ical_url,
                                 const std::string& tasks_sync_url,
                                 const std::vector<std::string>& completed_sync_ids,
                                 std::function<void(SyncStage)> progress_cb = nullptr) override;
    bool run_nightly_sync(const std::string& wifi_ssid,
                          const std::string& wifi_pass,
                          const std::string& ical_url,
                          std::string& out_ics_payload,
                          const std::string& tasks_sync_url,
                          const std::vector<std::string>& completed_sync_ids,
                          std::string& out_tasks_json) override;
    void set_sync_progress_callback(std::function<void(SyncStage)> cb) override {
        sync_progress_cb_ = std::move(cb);
    }
    void set_button_multi_click_enabled(bool enabled) override;
    void set_power_hint(PowerHint hint, uint32_t next_wakeup_seconds) override;

private:
    void read_battery_safe(int& pct, float& volts);
    bool is_battery_safe_for_wifi() const;
    void sync_ntp_if_connected();

    PowerHint power_hint_ = PowerHint::DEEP_SLEEP;
    uint32_t next_wakeup_sec_ = 900;
    NetworkInfo net_info_;
    uint32_t last_button_ms_ = 0;
    uint32_t last_wifi_off_ms_ = 0;
    int cached_bat_pct_ = 85;
    float cached_bat_v_ = 4.0f;
    bool fs_mounted_ = false;
    bool epd_initialized_ = false;
    int epd_fastmode_ = -1; // -1=unset, 0=full(fastmodeOff), 1=partial(fastmodeOn)
    bool timer_wakeup_ = false;
    bool last_wake_was_timer_ = false;
    bool ever_pressed_since_wake_ = false;
    std::function<void(SyncStage)> sync_progress_cb_;
};

#endif // PLATFORM_SIMULATOR
