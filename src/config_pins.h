#pragma once

// Exact hardware pinout for Heltec Wireless Paper (ESP32-S3FN8)
// Supports board revisions V1.0, V1.1, V1.1.1, and V1.2 (2.13" 250x122 B/W e-Paper).
namespace Pins {
    // 2.13" e-Paper SPI interface
    constexpr int EPD_MOSI = 2;
    constexpr int EPD_SCK  = 3;
    constexpr int EPD_CS   = 4;
    constexpr int EPD_DC   = 5;
    constexpr int EPD_RST  = 6;
    constexpr int EPD_BUSY = 7;
    constexpr int VEXT_PWR = 45;  // Active LOW: drive LOW to power e-Paper rail, HIGH to cut power

    // Single programmable physical button (Active LOW)
    constexpr int BTN_PRG  = 0;

    // Battery voltage sense (switched divider to eliminate deep-sleep leakage).
    // NOTE: GPIO 19/20 share silicon pads with ESP32-S3 native USB D-/D+, so
    // platformio.ini keeps ARDUINO_USB_CDC_ON_BOOT=0 and uses CP2102 UART0.
    // Verify ADC_DIVIDER_RATIO against your PCB schematic with a multimeter.
#if defined(HELTEC_WP_REV) && (HELTEC_WP_REV == 12)
    constexpr int ADC_CTRL = 19;             // V1.2: Active LOW P-MOSFET gate
    constexpr int BAT_ADC  = 20;             // V1.2: ADC2_CH9 — read ONLY while Wi-Fi is OFF!
    constexpr float ADC_DIVIDER_RATIO = 2.0f; // Calibrated: ~2114mV raw on USB/full LiPo -> ~4.23V
#elif defined(HELTEC_WP_REV) && (HELTEC_WP_REV == 111)
    constexpr int ADC_CTRL = 19;             // V1.1.1: Active LOW P-MOSFET gate
    constexpr int BAT_ADC  = 20;             // V1.1.1: ADC2_CH9 — read ONLY while Wi-Fi is OFF!
    constexpr float ADC_DIVIDER_RATIO = 2.0f; // Calibrated: ~2114mV raw on USB/full LiPo -> ~4.23V
#elif defined(HELTEC_WP_REV) && (HELTEC_WP_REV == 11)
    constexpr int ADC_CTRL = 19;             // V1.1: Active LOW P-MOSFET gate
    constexpr int BAT_ADC  = 20;             // V1.1: ADC2_CH9 — read ONLY while Wi-Fi is OFF!
    constexpr float ADC_DIVIDER_RATIO = 2.0f; // Calibrated: ~2114mV raw on USB/full LiPo -> ~4.23V
#else
    constexpr int ADC_CTRL = 19;             // Default / V1.0: Active LOW P-MOSFET gate
    constexpr int BAT_ADC  = 20;             // Default / V1.0: ADC2_CH9 — read ONLY while Wi-Fi is OFF!
    constexpr float ADC_DIVIDER_RATIO = 2.0f; // Calibrated: ~2114mV raw on USB/full LiPo -> ~4.23V
#endif
}

namespace DisplaySpec {
    constexpr int WIDTH  = 250;
    constexpr int HEIGHT = 122;
    constexpr int ROW_BYTES = (WIDTH + 7) / 8;        // 32 bytes/row (standard GFX 1-bit alignment)
    constexpr int BUFFER_BYTES = ROW_BYTES * HEIGHT;  // 3,904 bytes (< 4 KB RAM!)
    constexpr int FULL_REFRESH_EVERY_N_PARTIALS = 8;
}
