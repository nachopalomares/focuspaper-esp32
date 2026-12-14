#ifndef PLATFORM_SIMULATOR

#include "esp32_platform.h"
#include "config_pins.h"
#include "core/ics_parser.h"
#include "web/web_api.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ctime>
#include <esp_sleep.h>
#include <heltec-eink-modules.h>

// Select your exact Heltec Wireless Paper hardware revision in platformio.ini (-DHELTEC_WP_REV=12 / 111 / 11 / 10)
#ifndef HELTEC_WP_REV
#define HELTEC_WP_REV 12
#endif

namespace {

struct RtcPersistedState {
    uint32_t magic;
    SessionState state;
};

RTC_DATA_ATTR RtcPersistedState g_rtc_state = {0, {}};
constexpr uint32_t RTC_MAGIC = 0xF0C52130;

#if HELTEC_WP_REV == 12
EInkDisplay_WirelessPaperV1_2 g_epd;
#elif HELTEC_WP_REV == 111
EInkDisplay_WirelessPaperV1_1_1 g_epd;
#elif HELTEC_WP_REV == 11
EInkDisplay_WirelessPaperV1_1 g_epd;
#else
EInkDisplay_WirelessPaperV1 g_epd;
#endif

WebServer g_server(80);
bool g_server_active = false;
AppController* g_web_app = nullptr;

// Single physical PRG button (GPIO 0) gesture state
struct PrgButton {
    bool down = false;
    uint32_t down_ms = 0;
    bool long_fired = false;
    int clicks = 0;
    uint32_t release_ms = 0;
};

PrgButton g_prg;
constexpr uint32_t LONG_MS = 750;
constexpr uint32_t DOUBLE_MS = 320;
constexpr uint32_t IDLE_AWAKE_GRACE_MS = 2200;

void route_web_request() {
    if (!g_web_app) {
        g_server.send(503, "text/plain", "Not ready");
        return;
    }
    std::string method = (g_server.method() == HTTP_POST) ? "POST" : "GET";
    std::string path = g_server.uri().c_str();
    std::string body = g_server.hasArg("plain") ? g_server.arg("plain").c_str() : "";
    HttpResponse res = WebApi::handle_request(*g_web_app, method, path, body);
    g_server.send(res.status_code, res.content_type.c_str(), res.body.c_str());
}

} // namespace

Esp32HeltecPlatform::Esp32HeltecPlatform() = default;

void Esp32HeltecPlatform::begin() {
    // 1. Single user button PRG (GPIO 0, active LOW)
    pinMode(Pins::BTN_PRG, INPUT_PULLUP);

    // 2. Keep Wi-Fi & BT OFF at boot for ~20 uA deep sleep and safe ADC2 battery reading
    WiFi.mode(WIFI_OFF);
    btStop();

    // 3. Configure Spain/CET timezone for internal RTC
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();

    // 4. Measure battery BEFORE any Wi-Fi init (GPIO 20 is ADC2!)
    analogReadResolution(12);
    read_battery_safe(cached_bat_pct_, cached_bat_v_);

    // 5. Internal 8MB Flash (LittleFS)
    LittleFS.begin(true);

    // 6. Capture button press that woke us from EXT0 deep sleep so the first tap is NEVER lost!
    uint32_t now = millis();
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
        if (digitalRead(Pins::BTN_PRG) == LOW) {
            // Still held down: account for ~150ms ESP32 boot time so long-press feels snappy
            g_prg.down = true;
            g_prg.down_ms = (now > 150) ? (now - 150) : 0;
            g_prg.long_fired = false;
        } else {
            // User already released during boot: queue the short click immediately
            g_prg.down = false;
            g_prg.clicks = 1;
            g_prg.release_ms = now;
        }
    }

    last_button_ms_ = now;
}

bool Esp32HeltecPlatform::was_deep_sleep_wakeup() const {
    return esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED &&
           g_rtc_state.magic == RTC_MAGIC;
}

void Esp32HeltecPlatform::save_rtc_state(const SessionState& st) {
    g_rtc_state.magic = RTC_MAGIC;
    g_rtc_state.state = st;
}

bool Esp32HeltecPlatform::load_rtc_state(SessionState& st) {
    if (g_rtc_state.magic != RTC_MAGIC) return false;
    st = g_rtc_state.state;
    return true;
}

void Esp32HeltecPlatform::display_flush(const uint8_t* framebuffer, bool full_refresh) {
    // Enable Vext power rail (GPIO 45 LOW = ON)
    pinMode(Pins::VEXT_PWR, OUTPUT);
    digitalWrite(Pins::VEXT_PWR, LOW);
    delay(20);

    g_epd.landscape();
    if (full_refresh) g_epd.fastmodeOff();
    else              g_epd.fastmodeOn(true);

    // Canvas1Bit uses 1=white, 0=black, row-aligned 32 bytes/row -> matches drawBitmap 1:1
    g_epd.clearMemory();
    g_epd.drawBitmap(0, 0, framebuffer, DisplaySpec::WIDTH, DisplaySpec::HEIGHT, WHITE, BLACK);
    g_epd.update();

    // Cut Vext power to e-Paper immediately after refresh (~20 uA deep sleep!)
    digitalWrite(Pins::VEXT_PWR, HIGH);
}

void Esp32HeltecPlatform::read_battery_safe(int& pct, float& volts) {
    // Never touch ADC2 (GPIO 20) while Wi-Fi is active
    if (WiFi.getMode() != WIFI_OFF) {
        pct = cached_bat_pct_;
        volts = cached_bat_v_;
        return;
    }

    // Enable battery voltage divider via P-MOSFET (GPIO 19 LOW)
    pinMode(Pins::ADC_CTRL, OUTPUT);
    digitalWrite(Pins::ADC_CTRL, LOW);
    delay(8);

    uint32_t mv = 0;
    for (int i = 0; i < 4; ++i) mv += analogReadMilliVolts(Pins::BAT_ADC);

    // Cut voltage divider immediately to avoid sleep current drain
    digitalWrite(Pins::ADC_CTRL, HIGH);
    pinMode(Pins::ADC_CTRL, INPUT);

    // Heltec Wireless Paper resistor divider (390k / 100k -> ~4.9x)
    volts = (static_cast<float>(mv) / 4.0f) * 4.9f / 1000.0f;
    float p = (volts - 3.30f) / (4.18f - 3.30f) * 100.0f;
    if (p < 0.0f) p = 0.0f;
    if (p > 100.0f) p = 100.0f;
    pct = static_cast<int>(p + 0.5f);
    cached_bat_pct_ = pct;
    cached_bat_v_ = volts;
}

DateTime Esp32HeltecPlatform::get_datetime() {
    time_t now = time(nullptr);
    struct tm lt{};
    localtime_r(&now, &lt);
    DateTime dt;
    dt.year = lt.tm_year + 1900;
    dt.month = lt.tm_mon + 1;
    dt.day = lt.tm_mday;
    dt.hour = lt.tm_hour;
    dt.minute = lt.tm_min;
    dt.second = lt.tm_sec;
    dt.weekday = (lt.tm_wday == 0) ? 6 : (lt.tm_wday - 1);
    return dt;
}

uint64_t Esp32HeltecPlatform::get_epoch_seconds() {
    // ESP32-S3 internal RTC time(nullptr) keeps ticking accurately across deep sleep,
    // even before the first NTP sync (unlike esp_timer_get_time() which resets on wake).
    time_t now = time(nullptr);
    return (now > 0) ? static_cast<uint64_t>(now) : 0ULL;
}

SensorData Esp32HeltecPlatform::read_sensors() {
    SensorData s;
    read_battery_safe(s.battery_pct, s.battery_v);
    s.usb_powered = (s.battery_v > 4.22f);
    s.time_synced = (time(nullptr) > 1700000000);
    return s;
}

bool Esp32HeltecPlatform::read_file(const std::string& name, std::string& out_content) {
    File f = LittleFS.open(("/" + name).c_str(), "r");
    if (!f) return false;
    out_content.clear();
    while (f.available()) out_content.push_back(static_cast<char>(f.read()));
    f.close();
    return true;
}

bool Esp32HeltecPlatform::write_file(const std::string& name, const std::string& content) {
    File f = LittleFS.open(("/" + name).c_str(), "w");
    if (!f) return false;
    size_t written = f.write(reinterpret_cast<const uint8_t*>(content.data()), content.size());
    f.close();
    return written == content.size();
}

void Esp32HeltecPlatform::sync_ntp_if_connected() {
    if (WiFi.status() == WL_CONNECTED) {
        configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
    }
}

NetworkInfo Esp32HeltecPlatform::start_web_portal() {
    net_info_ = {};

    // Try saved Wi-Fi STA first (also syncs NTP clock!); fall back to AP mode
    bool sta_ok = false;
    if (g_web_app && !g_web_app->config().wifi_ssid.empty()) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(g_web_app->config().wifi_ssid.c_str(),
                   g_web_app->config().wifi_password.c_str());
        uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 6000) {
            delay(100);
        }
        sta_ok = (WiFi.status() == WL_CONNECTED);
    }

    if (sta_ok) {
        sync_ntp_if_connected();
        MDNS.begin("focuspaper");
        net_info_.ap_mode = false;
        net_info_.ssid = WiFi.SSID().c_str();
        net_info_.ip = WiFi.localIP().toString().c_str();
        net_info_.url = "http://focuspaper.local";
    } else {
        WiFi.mode(WIFI_AP);
        const char* ap_ssid = "FocusPaper-Setup";
        WiFi.softAP(ap_ssid);
        delay(150);
        MDNS.begin("focuspaper");
        net_info_.ap_mode = true;
        net_info_.ssid = ap_ssid;
        net_info_.ip = WiFi.softAPIP().toString().c_str();
        net_info_.url = "http://192.168.4.1";
    }

    g_server.onNotFound(route_web_request);
    g_server.begin();
    g_server_active = true;
    net_info_.active = true;
    return net_info_;
}

void Esp32HeltecPlatform::stop_web_portal() {
    if (g_server_active) {
        g_server.stop();
        g_server_active = false;
    }
    MDNS.end();
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    net_info_ = {};
}

NetworkInfo Esp32HeltecPlatform::get_network_info() {
    return net_info_;
}

bool Esp32HeltecPlatform::run_nightly_sync(const std::string& wifi_ssid,
                                           const std::string& wifi_pass,
                                           const std::string& ical_url,
                                           std::string& out_ics_payload) {
    out_ics_payload.clear();
    if (wifi_ssid.empty()) return false;

    bool was_portal = g_server_active;
    if (!was_portal) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(wifi_ssid.c_str(), wifi_pass.c_str());
        uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 6000) {
            delay(100);
        }
    }

    bool ok = (WiFi.status() == WL_CONNECTED);
    if (ok) {
        // 1. Sync internal RTC via NTP
        sync_ntp_if_connected();
        uint32_t nt0 = millis();
        while (time(nullptr) < 1700000000 && millis() - nt0 < 2500) {
            delay(100);
        }

        // 2. Fetch Apple iCloud public calendar (.ics) over HTTPS if configured
        if (!ical_url.empty()) {
            std::string url = IcsParser::normalize_url(ical_url);
            WiFiClientSecure client;
            client.setInsecure(); // Avoid breakage when iCloud rotates root CA
            HTTPClient http;
            http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
            http.setTimeout(6000);
            if (http.begin(client, url.c_str()) && http.GET() == 200) {
                String payload = http.getString();
                out_ics_payload.assign(payload.c_str(), payload.length());
            }
            http.end();
        }
    }

    if (!was_portal) {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    }
    return ok;
}

void Esp32HeltecPlatform::set_power_hint(PowerHint hint, uint32_t next_wakeup_seconds) {
    power_hint_ = hint;
    next_wakeup_sec_ = next_wakeup_seconds;
}

void Esp32HeltecPlatform::poll_button_and_web(AppController& app) {
    g_web_app = &app;
    if (g_server_active) {
        g_server.handleClient();
    }

    uint32_t now = millis();
    bool pressed = (digitalRead(Pins::BTN_PRG) == LOW);

    if (pressed && !g_prg.down) {
        g_prg.down = true;
        g_prg.down_ms = now;
        g_prg.long_fired = false;
        last_button_ms_ = now;
    } else if (!pressed && g_prg.down) {
        g_prg.down = false;
        if (!g_prg.long_fired) {
            g_prg.clicks++;
            g_prg.release_ms = now;
            last_button_ms_ = now;
        }
    }

    if (g_prg.down && !g_prg.long_fired && (now - g_prg.down_ms >= LONG_MS)) {
        g_prg.long_fired = true;
        g_prg.clicks = 0;
        last_button_ms_ = now;
        app.on_button({ButtonId::PRG, ButtonGesture::LONG_PRESS});
    }

    if (!g_prg.down && g_prg.clicks > 0 && (now - g_prg.release_ms >= DOUBLE_MS)) {
        ButtonGesture g = (g_prg.clicks >= 3) ? ButtonGesture::TRIPLE_PRESS
                        : (g_prg.clicks == 2) ? ButtonGesture::DOUBLE_PRESS
                        : ButtonGesture::SHORT_PRESS;
        g_prg.clicks = 0;
        last_button_ms_ = now;
        app.on_button({ButtonId::PRG, g});
    }
}

bool Esp32HeltecPlatform::should_enter_deep_sleep(const AppController& app) const {
    if (power_hint_ == PowerHint::WIFI_PORTAL || g_server_active) return false;
    if (app.needs_render()) return false;
    if (g_prg.down || g_prg.clicks > 0) return false;
    return (millis() - last_button_ms_) >= IDLE_AWAKE_GRACE_MS;
}

void Esp32HeltecPlatform::enter_deep_sleep(const SessionState& st) {
    save_rtc_state(st);

    // Cut Vext power rail to panel + ADC divider
    digitalWrite(Pins::VEXT_PWR, HIGH);
    pinMode(Pins::ADC_CTRL, INPUT);

    // Wake on single PRG button (GPIO 0 LOW) + RTC timer
    esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(Pins::BTN_PRG), 0);
    if (next_wakeup_sec_ > 0) {
        esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(next_wakeup_sec_) * 1000000ULL);
    }
    esp_deep_sleep_start();
}

#endif // PLATFORM_SIMULATOR
