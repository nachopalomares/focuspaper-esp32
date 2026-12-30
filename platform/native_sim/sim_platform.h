#pragma once

#include "config_pins.h"
#include "core/app_controller.h"
#include "hal/platform_hal.h"
#include "sim_http_server.h"
#include <SDL.h>
#include <cstdint>
#include <string>

struct SimButtonTracker {
    bool is_down = false;
    bool raw_down = false;
    bool mouse_pressed_prg = false;
    uint32_t raw_change_ms = 0;
    uint32_t down_ms = 0;
    bool long_fired = false;
    int pending_clicks = 0;
    uint32_t last_release_ms = 0;
};

class SimPlatform : public IPlatformHAL {
public:
    explicit SimPlatform(const std::string& data_dir);
    ~SimPlatform() override;

    bool init_window();
    void shutdown();

    bool poll_and_present(AppController& app);

    // IPlatformHAL overrides
    void display_flush(const uint8_t* framebuffer, bool full_refresh) override;
    DateTime get_datetime() override;
    uint64_t get_epoch_seconds() override;
    SensorData read_sensors() override;
    bool read_file(const std::string& name, std::string& out_content) override;
    bool write_file(const std::string& name, const std::string& content) override;
    NetworkInfo start_web_portal() override;
    void stop_web_portal() override;
    NetworkInfo get_network_info() override;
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
    void set_power_hint(PowerHint hint, uint32_t next_wakeup_seconds) override;
    void present_frame(const AppController& app) { render_window(app); }

    void fast_forward_seconds(int64_t delta_sec);
    bool save_epaper_bmp(const std::string& path) const;

private:
    void dispatch_gesture(ButtonGesture g, AppController& app);
    void handle_raw_button(bool raw_down, uint32_t now_ms);
    void handle_button_down(uint32_t now_ms);
    void handle_button_up(uint32_t now_ms);
    void flush_button_gestures(uint32_t now_ms, AppController& app);
    void draw_overlay_text(int x, int y, const std::string& text, int scale, SDL_Color col);
    void render_window(const AppController& app);

    std::string data_dir_;
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* epd_tex_ = nullptr;

    uint8_t last_fb_[DisplaySpec::BUFFER_BYTES];
    uint32_t flash_until_ms_ = 0;
    int full_refresh_total_ = 0;
    int partial_refresh_total_ = 0;

    int64_t time_offset_sec_ = 0;
    PowerHint power_hint_ = PowerHint::DEEP_SLEEP;
    uint32_t next_wakeup_sec_ = 900;
    float sim_battery_pct_ = 90.0f;

    std::string last_event_text_ = "Pulsa PRG (Espacio / clic) para empezar";
    uint32_t last_event_ms_ = 0;

    SimButtonTracker prg_btn_;
    SimHttpServer http_;
    std::function<void(SyncStage)> sync_progress_cb_;

    // Layout: 250x122 scaled 3x -> 750x366 crisp landscape Heltec Wireless Paper
    static constexpr int WIN_W = 840;
    static constexpr int WIN_H = 600;
    static constexpr int EPD_SCALE = 3;
    static constexpr int EPD_X = 45;
    static constexpr int EPD_Y = 44;
    static constexpr int EPD_W = DisplaySpec::WIDTH * EPD_SCALE;   // 750
    static constexpr int EPD_H = DisplaySpec::HEIGHT * EPD_SCALE;  // 366

    // Single physical button on the top-right edge of the Heltec Wireless Paper casing + big click pad
    SDL_Rect edge_prg_rect_{670, 12, 96, 16};
    SDL_Rect main_prg_rect_{26, 444, 152, 74};

    // Direct gesture test buttons ordered by priority: 1x (navigate), L (enter/confirm), 2x (back)
    SDL_Rect g1_rect_{194, 444, 156, 74};
    SDL_Rect gL_rect_{362, 444, 156, 74};
    SDL_Rect g2_rect_{530, 444, 156, 74};

    // Quick time-skip column on the right
    SDL_Rect skip_1m_rect_{700, 444, 114, 22};
    SDL_Rect skip_5m_rect_{700, 470, 114, 22};
    SDL_Rect skip_1d_rect_{700, 496, 114, 22};
};
