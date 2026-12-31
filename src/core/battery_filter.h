#pragma once

#include <cstddef>
#include <cstdint>

// Sag-immune 1S LiPo voltage-to-percentage filter with controlled upward recovery
// after noisy dips. Designed to persist in ESP32-S3 RTC_DATA_ATTR across deep sleep
// so transient Wi-Fi / e-Paper voltage sags never cause the battery percentage to bounce up.
namespace BatteryFilter {

struct State {
    float filtered_v = 0.0f;
    int reported_pct = 100;
    uint8_t higher_count = 0;
    bool initialized = false;
};

inline int lipo_voltage_to_pct(float v) {
    // Piecewise-linear 1S LiPo resting discharge curve
    struct Point { float v; float pct; };
    static const Point LUT[] = {
        {4.18f, 100.0f},
        {4.06f,  90.0f},
        {3.98f,  80.0f},
        {3.92f,  70.0f},
        {3.87f,  60.0f},
        {3.82f,  50.0f},
        {3.79f,  40.0f},
        {3.77f,  30.0f},
        {3.74f,  20.0f},
        {3.68f,  10.0f},
        {3.55f,   5.0f},
        {3.35f,   0.0f}
    };
    constexpr size_t N = sizeof(LUT) / sizeof(LUT[0]);
    if (v >= LUT[0].v) return 100;
    if (v <= LUT[N - 1].v) return 0;
    for (size_t i = 0; i + 1 < N; ++i) {
        if (v <= LUT[i].v && v >= LUT[i + 1].v) {
            float t = (v - LUT[i + 1].v) / (LUT[i].v - LUT[i + 1].v);
            float p = LUT[i + 1].pct + t * (LUT[i].pct - LUT[i + 1].pct);
            return static_cast<int>(p + 0.5f);
        }
    }
    return 0;
}

inline void update(State& st, float raw_v, int& out_pct, float& out_v) {
    if (!st.initialized) {
        st.filtered_v = raw_v;
        st.reported_pct = lipo_voltage_to_pct(raw_v);
        st.higher_count = 0;
        st.initialized = true;
    } else {
        const bool charging = (raw_v >= 4.21f) || (raw_v >= st.filtered_v + 0.09f);
        if (charging) {
            st.higher_count = 0;
            if (raw_v > st.filtered_v + 0.15f) {
                st.filtered_v = raw_v;
            } else {
                st.filtered_v = 0.5f * st.filtered_v + 0.5f * raw_v;
            }
            st.reported_pct = lipo_voltage_to_pct(st.filtered_v);
        } else if (raw_v > st.filtered_v + 0.025f) {
            // Allow controlled upward recovery after 3 consecutive higher readings
            // (e.g. recovering from a single noisy dip at boot without bouncing on brief sag).
            if (st.higher_count < 3) ++st.higher_count;
            if (st.higher_count >= 3) {
                st.filtered_v = 0.5f * st.filtered_v + 0.5f * raw_v;
                st.reported_pct = lipo_voltage_to_pct(st.filtered_v);
            }
        } else {
            st.higher_count = 0;
            if (raw_v < st.filtered_v) {
                st.filtered_v = 0.75f * st.filtered_v + 0.25f * raw_v;
            }
            const int cand = lipo_voltage_to_pct(st.filtered_v);
            if (cand < st.reported_pct) {
                st.reported_pct = cand;
            }
        }
    }
    out_pct = st.reported_pct;
    out_v = st.filtered_v;
}

} // namespace BatteryFilter
