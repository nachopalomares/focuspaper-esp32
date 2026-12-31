#pragma once

#include "hal/platform_hal.h"
#include <algorithm>
#include <cstdint>

namespace fp {

struct ButtonFsmConfig {
    uint32_t press_debounce_ms = 45;
    uint32_t release_debounce_ms = 70;
    uint32_t long_press_ms = 850;
    uint32_t multi_click_gap_ms = 370;
    uint32_t post_long_cooldown_ms = 250;
    uint32_t stuck_low_timeout_ms = 10000;
    uint8_t  max_clicks = 2;
};

class ButtonFsm {
public:
    explicit ButtonFsm(const ButtonFsmConfig& cfg = {}) : cfg_(cfg) {}

    void set_multi_click_enabled(bool enabled) {
        if (enabled == multi_click_enabled_) return;
        multi_click_enabled_ = enabled;
        if (!multi_click_enabled_) {
            pending_clicks_ = 0;
        }
    }

    bool multi_click_enabled() const { return multi_click_enabled_; }

    // Resynchronize after sleep or blocking calls without emitting phantom gestures
    // if the button happens to be held down at the time of reset.
    void reset(bool raw_down, uint32_t now_ms) {
        raw_down_ = raw_down;
        debounced_down_ = raw_down;
        raw_change_ms_ = now_ms;
        down_ms_ = now_ms;
        last_release_ms_ = now_ms;
        cooldown_start_ms_ = now_ms;
        long_fired_ = false;
        in_cooldown_ = false;
        stuck_low_ = false;
        ignore_until_release_ = raw_down;
        pending_clicks_ = 0;
    }

    // Seed an active press that woke the MCU from sleep so holding emits LONG_PRESS
    // and releasing early emits a single SHORT_PRESS.
    void seed_wake_press(bool raw_down, uint32_t now_ms) {
        raw_down_ = raw_down;
        debounced_down_ = raw_down;
        raw_change_ms_ = now_ms;
        down_ms_ = now_ms;
        last_release_ms_ = now_ms;
        cooldown_start_ms_ = now_ms;
        long_fired_ = false;
        in_cooldown_ = false;
        stuck_low_ = false;
        ignore_until_release_ = false;
        pending_clicks_ = 0;
    }

    ButtonEvent tick(bool raw_down, uint32_t now_ms) {
        ButtonEvent ev{ButtonId::PRG, ButtonGesture::NONE};

        if (raw_down != raw_down_) {
            raw_down_ = raw_down;
            raw_change_ms_ = now_ms;
        }

        // Expire post-LONG_PRESS bounce cooldown once cleanly released.
        if (in_cooldown_ && !debounced_down_ && !raw_down_ &&
            (now_ms - cooldown_start_ms_) >= cfg_.post_long_cooldown_ms) {
            in_cooldown_ = false;
        }

        // Asymmetric debounce transitions.
        if (!debounced_down_ && raw_down_) {
            if ((now_ms - raw_change_ms_) >= cfg_.press_debounce_ms) {
                debounced_down_ = true;
                down_ms_ = raw_change_ms_;
                long_fired_ = false;
                if (in_cooldown_) {
                    // Bounce remake during post-long cooldown: ignore until released cleanly.
                    ignore_until_release_ = true;
                }
            }
        } else if (debounced_down_ && !raw_down_) {
            if ((now_ms - raw_change_ms_) >= cfg_.release_debounce_ms) {
                debounced_down_ = false;
                const bool was_stuck = stuck_low_;
                const bool was_ignored = ignore_until_release_;
                const bool was_long = long_fired_;
                stuck_low_ = false;
                ignore_until_release_ = false;
                long_fired_ = false;

                if (was_long) {
                    in_cooldown_ = true;
                    cooldown_start_ms_ = now_ms;
                    pending_clicks_ = 0;
                } else if (was_stuck || was_ignored) {
                    pending_clicks_ = 0;
                } else {
                    if (!multi_click_enabled_ || cfg_.max_clicks <= 1) {
                        pending_clicks_ = 0;
                        ev.gesture = ButtonGesture::SHORT_PRESS;
                        return ev;
                    }
                    if (pending_clicks_ < cfg_.max_clicks) {
                        pending_clicks_++;
                    }
                    last_release_ms_ = now_ms;
                    if (pending_clicks_ >= cfg_.max_clicks) {
                        ev.gesture = gesture_for_clicks(pending_clicks_);
                        pending_clicks_ = 0;
                        return ev;
                    }
                }
            }
        }

        // Stuck-LOW fault latch (checked before long press to guard against jammed wake states).
        if (debounced_down_ && raw_down_ && !stuck_low_ &&
            (now_ms - down_ms_) >= cfg_.stuck_low_timeout_ms) {
            stuck_low_ = true;
            pending_clicks_ = 0;
            return ev;
        }

        // Long press ONLY fires while both debounced AND raw pin are actively LOW.
        if (debounced_down_ && raw_down_ && !long_fired_ && !stuck_low_ &&
            !ignore_until_release_ && (now_ms - down_ms_) >= cfg_.long_press_ms) {
            long_fired_ = true;
            pending_clicks_ = 0;
            ev.gesture = ButtonGesture::LONG_PRESS;
            return ev;
        }

        // Emit buffered single/multi-click once the gap window elapses while fully released.
        if (!debounced_down_ && !raw_down_ && pending_clicks_ > 0 &&
            (now_ms - last_release_ms_) >= cfg_.multi_click_gap_ms) {
            ev.gesture = gesture_for_clicks(pending_clicks_);
            pending_clicks_ = 0;
            return ev;
        }

        return ev;
    }

    bool is_debounced_down() const { return debounced_down_; }
    bool is_stuck_low() const { return stuck_low_; }
    uint8_t pending_clicks() const { return pending_clicks_; }

    float hold_progress(uint32_t now_ms) const {
        if (!debounced_down_ || long_fired_ || stuck_low_ || ignore_until_release_ ||
            cfg_.long_press_ms == 0) {
            return 0.0f;
        }
        const uint32_t elapsed = now_ms - down_ms_;
        const float p = static_cast<float>(elapsed) / static_cast<float>(cfg_.long_press_ms);
        return std::clamp(p, 0.0f, 1.0f);
    }

private:
    static ButtonGesture gesture_for_clicks(uint8_t clicks) {
        if (clicks >= 4) return ButtonGesture::QUAD_PRESS;
        if (clicks == 3) return ButtonGesture::TRIPLE_PRESS;
        if (clicks == 2) return ButtonGesture::DOUBLE_PRESS;
        return ButtonGesture::SHORT_PRESS;
    }

    ButtonFsmConfig cfg_;
    bool multi_click_enabled_ = true;
    bool raw_down_ = false;
    bool debounced_down_ = false;
    uint32_t raw_change_ms_ = 0;
    uint32_t down_ms_ = 0;
    uint32_t last_release_ms_ = 0;
    uint32_t cooldown_start_ms_ = 0;
    bool long_fired_ = false;
    bool in_cooldown_ = false;
    bool stuck_low_ = false;
    bool ignore_until_release_ = false;
    uint8_t pending_clicks_ = 0;
};

} // namespace fp
