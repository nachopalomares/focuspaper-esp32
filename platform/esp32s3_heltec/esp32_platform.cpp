#ifndef PLATFORM_SIMULATOR

#include "esp32_platform.h"
#include "config_pins.h"
#include "core/battery_filter.h"
#include "core/button_fsm.h"
#include "core/ics_parser.h"
#include "core/json_tiny.h"
#include "core/task_sync_parser.h"
#include "web/web_api.h"
#include "web/web_portal_html.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_http_client.h>

// Arduino-ESP32's WiFiClientSecure/esp_crt_bundle.h shadows ESP-IDF's header with
// arduino_esp_crt_bundle_attach (whose bundle pointer stays NULL unless manually set).
// Declare ESP-IDF's real esp_crt_bundle_attach from libmbedtls.a directly (embeds Mozilla CAs
// including DigiCert Global Root G3 used by Apple iCloud).
extern "C" {
esp_err_t esp_crt_bundle_attach(void* conf);
}
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <soc/usb_serial_jtag_reg.h>
#include <heltec-eink-modules.h>
#include <memory>

// Select your exact Heltec Wireless Paper hardware revision in platformio.ini (-DHELTEC_WP_REV=12 / 111 / 11 / 10)
#ifndef HELTEC_WP_REV
#define HELTEC_WP_REV 12
#endif

namespace {

constexpr uint32_t RTC_MAGIC = 0xF0C52131u;
constexpr uint32_t RTC_VERSION = 3u;

constexpr size_t MAX_FILE_BYTES = 131072u;   // 128 KB cap for LittleFS reads/writes
constexpr size_t MAX_POST_BYTES = 65536u;    // 64 KB cap for HTTP POST body
constexpr size_t MAX_ICS_BYTES  = 131072u;   // 128 KB streaming cap for .ics payload
constexpr size_t MAX_TASKS_BYTES = 65536u;   // 64 KB streaming cap for Google Tasks JSON
constexpr size_t MAX_OTA_BYTES  = 3145728u;  // 3 MB cap for OTA firmware image (fits 3.18 MB partition)
constexpr uint32_t RTC_FB_MAGIC = 0xF0C5FB01u;
constexpr uint32_t RTC_BAT_MAGIC = 0xF0C5BA02u;

constexpr float LOW_BATTERY_NO_WIFI_V = 3.40f;
constexpr float LOW_BATTERY_NO_OTA_V  = 3.55f;
constexpr float USB_POWERED_THRESHOLD_V = 4.30f;

constexpr uint64_t BTN_TIMER_PERIOD_US = 5000ULL;
constexpr size_t   BTN_QUEUE_CAP = 4;
constexpr uint32_t IDLE_AWAKE_GRACE_MS = 4000;
constexpr uint32_t LIGHT_SLEEP_GRACE_MS = 1500;
constexpr uint32_t PAUSED_DEEP_SLEEP_FALLBACK_MS = 300000; // 5 min idle on paused/confirm -> deep sleep

bool battery_voltage_safe(float volts, bool usb_powered, float min_v) {
    if (usb_powered) return true;
    // Fail-closed on invalid/disconnected ADC readings when not USB-powered.
    if (volts <= 0.5f) return false;
    return volts >= min_v;
}

constexpr const char* CSP_HEADER_VALUE =
    "default-src 'self'; script-src 'self' 'unsafe-inline'; "
    "style-src 'self' 'unsafe-inline'; img-src 'self' data:; "
    "connect-src 'self'; frame-ancestors 'none'";

const char* COLLECTED_HEADERS[] = {
    "X-FocusPaper",
    "X-FocusPaper-Pin",
    "Origin",
    "Host",
    "Content-Type"
};

uint32_t crc32_compute(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint32_t>(data[i]);
        for (int b = 0; b < 8; ++b) {
            if (crc & 1u) crc = (crc >> 1) ^ 0xEDB88320u;
            else          crc >>= 1;
        }
    }
    return ~crc;
}

struct RtcPayload {
    uint32_t magic;
    uint32_t version;
    uint32_t crc32;
    SessionState state;
};

RTC_DATA_ATTR RtcPayload g_rtc_state = {0, 0, 0, {}};

struct RtcFramebuffer {
    uint32_t magic;
    uint32_t crc32;
    uint8_t buf[DisplaySpec::BUFFER_BYTES];
};

RTC_DATA_ATTR RtcFramebuffer g_rtc_fb = {0, 0, {}};

struct RtcBattery {
    uint32_t magic;
    BatteryFilter::State st;
};

RTC_DATA_ATTR RtcBattery g_rtc_bat = {0, {}};
RTC_DATA_ATTR int64_t g_last_ntp_sync_epoch = 0;

bool rtc_fb_valid(const RtcFramebuffer& fb) {
    return fb.magic == RTC_FB_MAGIC &&
           fb.crc32 == crc32_compute(fb.buf, sizeof(fb.buf));
}

void save_rtc_fb(const uint8_t* src) {
    std::memcpy(g_rtc_fb.buf, src, sizeof(g_rtc_fb.buf));
    g_rtc_fb.magic = RTC_FB_MAGIC;
    g_rtc_fb.crc32 = crc32_compute(g_rtc_fb.buf, sizeof(g_rtc_fb.buf));
}

uint32_t rtc_expected_crc(const RtcPayload& p) {
    return crc32_compute(reinterpret_cast<const uint8_t*>(&p.state), sizeof(p.state));
}

bool rtc_payload_valid(const RtcPayload& p) {
    return p.magic == RTC_MAGIC &&
           p.version == RTC_VERSION &&
           p.crc32 == rtc_expected_crc(p);
}

#if HELTEC_WP_REV == 12
using BaseEpdType = EInkDisplay_WirelessPaperV1_2;
#elif HELTEC_WP_REV == 111
using BaseEpdType = EInkDisplay_WirelessPaperV1_1_1;
#elif HELTEC_WP_REV == 11
using BaseEpdType = EInkDisplay_WirelessPaperV1_1;
#else
using BaseEpdType = EInkDisplay_WirelessPaperV1;
#endif

class FocusPaperEpd : public BaseEpdType {
public:
    // Quietly seed the panel's 0x26 previous-frame RAM after deep sleep so
    // the next differential partial refresh produces zero full-screen flash
    // and zero overlapped ink.
    void seed_previous_frame(const uint8_t* prev_fb) {
        fastmodeOn(false);
        drawBitmap(0, 0, prev_fb, DisplaySpec::WIDTH, DisplaySpec::HEIGHT, WHITE, BLACK);
        fastmode_secondpass = true;
        writePage();
#if HELTEC_WP_REV != 11
        endImageTxQuiet();
#endif
        fastmode_secondpass = false;
    }
};

FocusPaperEpd g_epd;

WebServer g_server(80);
DNSServer g_dns;
bool g_server_active = false;
bool g_dns_active = false;
bool g_in_web_request = false;
bool g_deferred_stop_portal = false;
AppController* g_web_app = nullptr;
Esp32HeltecPlatform* g_platform_instance = nullptr;

// Unified 5 ms esp_timer-driven Button FSM & portMUX-guarded event ring buffer (capacity 4)
portMUX_TYPE g_btn_mux = portMUX_INITIALIZER_UNLOCKED;
fp::ButtonFsm g_btn_fsm;
esp_timer_handle_t g_btn_timer = nullptr;
bool g_btn_timer_running = false;
ButtonEvent g_btn_queue[BTN_QUEUE_CAP] = {};
size_t g_btn_q_head = 0;
size_t g_btn_q_tail = 0;
size_t g_btn_q_count = 0;

void clear_btn_queue_locked() {
    g_btn_q_head = 0;
    g_btn_q_tail = 0;
    g_btn_q_count = 0;
}

void push_btn_event_locked(const ButtonEvent& ev) {
    if (g_btn_q_count >= BTN_QUEUE_CAP) {
        return; // Drop excess bounce events while preserving the first queued gestures
    }
    g_btn_queue[g_btn_q_tail] = ev;
    g_btn_q_tail = (g_btn_q_tail + 1) % BTN_QUEUE_CAP;
    g_btn_q_count++;
}

bool pop_btn_event(ButtonEvent& out) {
    bool ok = false;
    portENTER_CRITICAL(&g_btn_mux);
    if (g_btn_q_count > 0) {
        out = g_btn_queue[g_btn_q_head];
        g_btn_q_head = (g_btn_q_head + 1) % BTN_QUEUE_CAP;
        g_btn_q_count--;
        ok = true;
    }
    portEXIT_CRITICAL(&g_btn_mux);
    return ok;
}

void btn_timer_cb(void*) {
    const bool raw_down = (gpio_get_level(static_cast<gpio_num_t>(Pins::BTN_PRG)) == 0);
    const uint32_t now = millis();
    portENTER_CRITICAL(&g_btn_mux);
    const ButtonEvent ev = g_btn_fsm.tick(raw_down, now);
    if (ev.gesture != ButtonGesture::NONE) {
        push_btn_event_locked(ev);
    }
    portEXIT_CRITICAL(&g_btn_mux);
}

void start_btn_timer() {
    if (g_btn_timer == nullptr) {
        esp_timer_create_args_t args{};
        args.callback = btn_timer_cb;
        args.arg = nullptr;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "fp_btn";
        args.skip_unhandled_events = true;
        if (esp_timer_create(&args, &g_btn_timer) != ESP_OK) {
            Serial.println("[BTN] esp_timer_create failed");
            return;
        }
    }
    if (!g_btn_timer_running) {
        if (esp_timer_start_periodic(g_btn_timer, BTN_TIMER_PERIOD_US) == ESP_OK) {
            g_btn_timer_running = true;
        }
    }
}

void stop_btn_timer() {
    if (g_btn_timer != nullptr && g_btn_timer_running) {
        esp_timer_stop(g_btn_timer);
        g_btn_timer_running = false;
    }
}

void reset_btn_fsm_to_pin() {
    const bool raw_down = (gpio_get_level(static_cast<gpio_num_t>(Pins::BTN_PRG)) == 0);
    const uint32_t now = millis();
    portENTER_CRITICAL(&g_btn_mux);
    g_btn_fsm.reset(raw_down, now);
    clear_btn_queue_locked();
    portEXIT_CRITICAL(&g_btn_mux);
}

std::string generate_ap_password() {
    // 8-char alphanumeric WPA2 passphrase (unambiguous alphabet), seeded from eFuse MAC + TRNG
    static const char ALPHABET[] = "ACDEFGHJKLMNPQRTUVWXYZ234679";
    constexpr size_t ALPH_LEN = sizeof(ALPHABET) - 1;
    uint64_t mac = ESP.getEfuseMac();
    uint32_t r1 = esp_random() ^ static_cast<uint32_t>(mac);
    uint32_t r2 = esp_random() ^ static_cast<uint32_t>(mac >> 32);
    std::string pass;
    pass.reserve(8);
    for (int i = 0; i < 4; ++i) {
        pass.push_back(ALPHABET[r1 % ALPH_LEN]);
        r1 /= ALPH_LEN;
    }
    for (int i = 0; i < 4; ++i) {
        pass.push_back(ALPHABET[r2 % ALPH_LEN]);
        r2 /= ALPH_LEN;
    }
    return pass;
}

std::string generate_portal_pin() {
    // 6-char unambiguous session PIN (no 0/O/1/I/5/S/8/B) generated with hardware TRNG
    static const char ALPHABET[] = "ACDEFGHJKLMNPQRTUVWXYZ234679";
    constexpr size_t ALPH_LEN = sizeof(ALPHABET) - 1;
    std::string pin;
    pin.reserve(6);
    for (int i = 0; i < 6; ++i) {
        pin.push_back(ALPHABET[esp_random() % ALPH_LEN]);
    }
    return pin;
}

RequestMeta build_request_meta() {
    RequestMeta meta;
    meta.x_focuspaper = g_server.header("X-FocusPaper").c_str();
    meta.origin = g_server.header("Origin").c_str();
    meta.host = g_server.header("Host").c_str();
    meta.content_type = g_server.header("Content-Type").c_str();
    meta.pin = g_server.header("X-FocusPaper-Pin").c_str();
    return meta;
}

void append_sync_error(std::string& dst, const char* msg) {
    if (!msg || !msg[0]) return;
    if (!dst.empty()) dst += " · ";
    dst += msg;
}

std::string to_lower_ascii(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

std::string http_method_name(HTTPMethod m) {
    switch (m) {
        case HTTP_GET:     return "GET";
        case HTTP_POST:    return "POST";
        case HTTP_HEAD:    return "HEAD";
        case HTTP_PUT:     return "PUT";
        case HTTP_DELETE:  return "DELETE";
        case HTTP_OPTIONS: return "OPTIONS";
        case HTTP_PATCH:   return "PATCH";
        default:           return "GET";
    }
}

void send_security_headers() {
    g_server.sendHeader("Cache-Control", "no-store");
    g_server.sendHeader("X-Content-Type-Options", "nosniff");
    g_server.sendHeader("X-Frame-Options", "DENY");
    g_server.sendHeader("Content-Security-Policy", CSP_HEADER_VALUE);
}

bool origin_matches_host(const String& origin, const String& host) {
    if (origin.isEmpty() || host.isEmpty()) return false;
    std::string orig_l = to_lower_ascii(origin.c_str());
    std::string host_l = to_lower_ascii(host.c_str());
    return orig_l == ("http://" + host_l) || orig_l == ("https://" + host_l);
}

bool validate_post_csrf() {
    if (g_server.hasHeader("X-FocusPaper") && g_server.header("X-FocusPaper") == "1") {
        return true;
    }
    std::string ctype = to_lower_ascii(g_server.header("Content-Type").c_str());
    bool is_json = (ctype.find("application/json") != std::string::npos);
    if (is_json && origin_matches_host(g_server.header("Origin"), g_server.header("Host"))) {
        return true;
    }
    return false;
}

void handle_root_portal() {
    send_security_headers();
    if (g_server.method() == HTTP_HEAD) {
        g_server.send_P(200, "text/html; charset=utf-8", "");
        return;
    }
    g_server.send_P(200, "text/html; charset=utf-8", WEB_PORTAL_HTML);
}

void handle_captive_redirect() {
    send_security_headers();
    g_server.sendHeader("Location", "http://192.168.4.1/");
    g_server.send(302, "text/plain", "");
}

void route_web_request() {
    send_security_headers();
    if (!g_web_app) {
        g_server.send(503, "text/plain", "Not ready");
        return;
    }

    std::string method = http_method_name(g_server.method());
    std::string path = g_server.uri().c_str();

    if (method == "POST" && !validate_post_csrf()) {
        g_server.send(403, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"csrf rejected\"}");
        return;
    }

    std::string body;
    if (g_server.hasArg("plain")) {
        const String& plain = g_server.arg("plain");
        if (plain.length() > MAX_POST_BYTES) {
            g_server.send(413, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"payload too large\"}");
            return;
        }
        body.assign(plain.c_str(), plain.length());
    }

    RequestMeta meta = build_request_meta();
    g_in_web_request = true;
    g_deferred_stop_portal = false;
    HttpResponse res = WebApi::handle_request(*g_web_app, method, path, body, meta);
    if (method == "HEAD") {
        g_server.send(res.status_code, res.content_type.c_str(), "");
    } else {
        g_server.send(res.status_code, res.content_type.c_str(), res.body.c_str());
    }
    g_server.client().flush();
    g_in_web_request = false;

    if (g_deferred_stop_portal) {
        g_deferred_stop_portal = false;
        delay(120);
        if (g_platform_instance) {
            g_platform_instance->stop_web_portal();
        }
    }
}

// Browser OTA upload state
bool g_ota_csrf_ok = false;
bool g_ota_pin_ok = false;
bool g_ota_ok = false;
bool g_ota_started = false;
size_t g_ota_total = 0;
int g_ota_status_code = 400;
std::string g_ota_error;
float g_ota_bat_v = 4.0f;

void handle_ota_upload() {
    HTTPUpload& upload = g_server.upload();
    if (upload.status == UPLOAD_FILE_START) {
        if (g_ota_started) {
            Update.abort();
            g_ota_started = false;
        }
        g_ota_csrf_ok = validate_post_csrf();
        g_ota_pin_ok = false;
        g_ota_ok = false;
        g_ota_started = false;
        g_ota_total = 0;
        g_ota_status_code = 400;
        g_ota_error.clear();

        if (!g_ota_csrf_ok) {
            g_ota_status_code = 403;
            g_ota_error = "csrf rejected";
            return;
        }
        if (!g_web_app) {
            g_ota_status_code = 503;
            g_ota_error = "Not ready";
            return;
        }
        RequestMeta meta = build_request_meta();
        g_ota_pin_ok = WebApi::validate_pin(*g_web_app, meta);
        if (!g_ota_pin_ok) {
            g_ota_status_code = 401;
            g_ota_error = "PIN requerido o inválido";
            return;
        }
        bool ota_usb = (g_ota_bat_v >= USB_POWERED_THRESHOLD_V);
        if (g_platform_instance) {
            SensorData bat = g_platform_instance->read_sensors();
            g_ota_bat_v = bat.battery_v;
            ota_usb = bat.usb_powered;
        }
        if (!battery_voltage_safe(g_ota_bat_v, ota_usb, LOW_BATTERY_NO_OTA_V)) {
            g_ota_status_code = 400;
            g_ota_error = "Bateria baja para OTA (conecta USB-C)";
            return;
        }
        g_web_app->touch_web_activity();
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
            g_ota_status_code = 500;
            g_ota_error = "Update.begin fallo";
            return;
        }
        g_ota_started = true;
        Serial.printf("[OTA] Start file=%s\n", upload.filename.c_str());
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (!g_ota_csrf_ok || !g_ota_pin_ok || !g_ota_started || !g_ota_error.empty()) return;
        if (g_web_app) g_web_app->touch_web_activity();
        if (g_ota_total == 0 && upload.currentSize > 0) {
            if (upload.buf[0] != 0xE9) {
                Update.abort();
                g_ota_started = false;
                g_ota_status_code = 400;
                g_ota_error = "Archivo .bin no valido (ESP32)";
                return;
            }
        }
        if (g_ota_total + upload.currentSize > MAX_OTA_BYTES) {
            Update.abort();
            g_ota_started = false;
            g_ota_status_code = 413;
            g_ota_error = "Firmware demasiado grande";
            return;
        }
        size_t written = Update.write(upload.buf, upload.currentSize);
        if (written != upload.currentSize) {
            Update.abort();
            g_ota_started = false;
            g_ota_status_code = 500;
            g_ota_error = "Error escribiendo flash";
            return;
        }
        g_ota_total += written;
    } else if (upload.status == UPLOAD_FILE_END) {
        if (!g_ota_csrf_ok || !g_ota_pin_ok || !g_ota_started || !g_ota_error.empty()) return;
        if (g_ota_total > 0 && Update.end(true)) {
            g_ota_ok = true;
            g_ota_started = false;
            Serial.printf("[OTA] OK bytes=%u\n", static_cast<unsigned>(g_ota_total));
        } else {
            Update.abort();
            g_ota_started = false;
            g_ota_status_code = 500;
            g_ota_error = "Update.end fallo";
        }
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        if (g_ota_started) {
            Update.abort();
            g_ota_started = false;
        }
        g_ota_status_code = 400;
        if (g_ota_error.empty()) g_ota_error = "Subida abortada";
    }
}

void handle_ota_finish() {
    send_security_headers();
    if (!g_ota_csrf_ok || !g_ota_pin_ok || !g_ota_ok) {
        std::string msg = g_ota_error.empty() ? "OTA fallida" : g_ota_error;
        std::string body = "{\"ok\":false,\"error\":\"" + TinyJson::escape(msg) + "\"";
        if (g_ota_status_code == 401) {
            body += ",\"pin_required\":true";
        }
        body += "}";
        g_server.send(g_ota_status_code, "application/json; charset=utf-8", body.c_str());
        return;
    }
    if (g_platform_instance && g_web_app) {
        g_platform_instance->save_rtc_state(g_web_app->state());
    }
    g_server.send(200, "application/json; charset=utf-8", "{\"ok\":true,\"rebooting\":true}");
    g_server.client().flush();
    delay(400);
    Serial.flush();
    ESP.restart();
}

struct IcsStreamCtx {
    std::string* out = nullptr;
    size_t max_bytes = MAX_ICS_BYTES;
    bool overflow = false;
};

esp_err_t ics_http_event_handler(esp_http_client_event_t* evt) {
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->user_data != nullptr && evt->data_len > 0) {
        auto* ctx = static_cast<IcsStreamCtx*>(evt->user_data);
        if (!ctx->out || ctx->overflow) return ESP_OK;
        int status = esp_http_client_get_status_code(evt->client);
        if (status != 200) return ESP_OK;
        if (ctx->out->size() + static_cast<size_t>(evt->data_len) > ctx->max_bytes) {
            ctx->overflow = true;
            return ESP_FAIL;
        }
        ctx->out->append(static_cast<const char*>(evt->data), static_cast<size_t>(evt->data_len));
    }
    return ESP_OK;
}

void set_spi_pins_low_power() {
    constexpr int SPI_PINS[] = {
        Pins::EPD_MOSI,
        Pins::EPD_SCK,
        Pins::EPD_CS,
        Pins::EPD_DC,
        Pins::EPD_RST
    };
    for (int pin : SPI_PINS) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }
    pinMode(Pins::EPD_BUSY, INPUT);
}

} // namespace

Esp32HeltecPlatform::Esp32HeltecPlatform() {
    g_platform_instance = this;
}

void Esp32HeltecPlatform::begin() {
    Serial.begin(115200);

    // 0. Release deep-sleep GPIO holds before touching Vext / ADC_CTRL
    gpio_hold_dis(static_cast<gpio_num_t>(Pins::VEXT_PWR));
    gpio_hold_dis(static_cast<gpio_num_t>(Pins::ADC_CTRL));
    gpio_deep_sleep_hold_dis();

    // 1. Single user button PRG (GPIO 0, active LOW)
    pinMode(Pins::BTN_PRG, INPUT_PULLUP);

    // 2. Keep Wi-Fi & BT OFF at boot for ~20 uA deep sleep and safe ADC2 battery reading
    WiFi.mode(WIFI_OFF);
    btStop();

    // 3. Configure Spain/CET timezone for internal RTC
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();

    // 4. Disable ESP32-S3 USB_SERIAL_JTAG internal D+/D- pad & DP pull-up on GPIO 19/20
    //    (board uses CP2102 UART0; default DP_PULLUP=1 pulls GPIO 20 up to ~2.1V!).
    CLEAR_PERI_REG_MASK(USB_SERIAL_JTAG_CONF0_REG,
                        USB_SERIAL_JTAG_USB_PAD_ENABLE | USB_SERIAL_JTAG_DP_PULLUP);
    gpio_reset_pin(static_cast<gpio_num_t>(Pins::BAT_ADC));
    gpio_set_pull_mode(static_cast<gpio_num_t>(Pins::BAT_ADC), GPIO_FLOATING);

    //    Measure battery BEFORE any Wi-Fi init (GPIO 20 is ADC2!)
    analogReadResolution(12);
    analogSetPinAttenuation(Pins::BAT_ADC, ADC_11db);
    read_battery_safe(cached_bat_pct_, cached_bat_v_);

    // 5. Internal 8MB Flash (LittleFS): NEVER silently format on transient mount errors
    fs_mounted_ = LittleFS.begin(false);
    if (!fs_mounted_) {
        Serial.println("[FS] LittleFS mount failed; skipping silent format to preserve user data.");
    }

    // 6. Track wakeup source & qualify EXT0 button press before starting the 5 ms timer FSM.
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    timer_wakeup_ = (cause == ESP_SLEEP_WAKEUP_TIMER);

    const uint32_t now = millis();
    const bool pin_low = (gpio_get_level(static_cast<gpio_num_t>(Pins::BTN_PRG)) == 0);
    ever_pressed_since_wake_ = false;
    portENTER_CRITICAL(&g_btn_mux);
    clear_btn_queue_locked();
    if (cause == ESP_SLEEP_WAKEUP_EXT0) {
        ever_pressed_since_wake_ = true;
        if (pin_low) {
            // User is actively holding PRG after waking: allow smooth LONG_PRESS or SHORT_PRESS.
            g_btn_fsm.seed_wake_press(true, now);
        } else {
            // Deep-sleep EXT0 boot takes ~150-200 ms, so an intentional short tap (80-200 ms)
            // normally releases before begin() runs; queue 1 SHORT_PRESS here (unlike Light Sleep).
            g_btn_fsm.reset(false, now);
            push_btn_event_locked({ButtonId::PRG, ButtonGesture::SHORT_PRESS});
        }
    } else {
        g_btn_fsm.reset(pin_low, now);
    }
    portEXIT_CRITICAL(&g_btn_mux);
    start_btn_timer();

    epd_initialized_ = false;
    epd_fastmode_ = -1;
    last_button_ms_ = now;
    Serial.printf("[BOOT] wake=%d fs=%d bat=%.2fV (%d%%, raw=%dmV)\n",
                  static_cast<int>(cause),
                  fs_mounted_ ? 1 : 0,
                  cached_bat_v_,
                  cached_bat_pct_,
                  static_cast<int>(cached_bat_v_ * 1000.0f / Pins::ADC_DIVIDER_RATIO));
}

bool Esp32HeltecPlatform::was_deep_sleep_wakeup() const {
    return esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED &&
           rtc_payload_valid(g_rtc_state);
}

void Esp32HeltecPlatform::save_rtc_state(const SessionState& st) {
    g_rtc_state.magic = RTC_MAGIC;
    g_rtc_state.version = RTC_VERSION;
    g_rtc_state.state = st;
    g_rtc_state.crc32 = rtc_expected_crc(g_rtc_state);
}

bool Esp32HeltecPlatform::load_rtc_state(SessionState& st) {
    if (!rtc_payload_valid(g_rtc_state)) return false;
    st = g_rtc_state.state;
    return true;
}

void Esp32HeltecPlatform::display_flush(const uint8_t* framebuffer, bool full_refresh) {
    if (!epd_initialized_) {
        // Enable Vext power rail (GPIO 45 LOW = ON) once per awake cycle
        pinMode(Pins::VEXT_PWR, OUTPUT);
        digitalWrite(Pins::VEXT_PWR, LOW);
        delay(25);
        // Landscape rotated 180 deg from library default (setRotation(3)) so PRG button sits on top
        g_epd.setRotation(1);
        epd_initialized_ = true;
        epd_fastmode_ = -1;
        // If we have a CRC-verified previous frame in RTC RAM and this is a partial refresh,
        // quietly reload controller 0x26 RAM so ticks stay flicker-free without overlapping ink.
        if (!full_refresh && rtc_fb_valid(g_rtc_fb)) {
            g_epd.seed_previous_frame(g_rtc_fb.buf);
            epd_fastmode_ = 1;
        } else {
            full_refresh = true;
        }
    }

    // Only switch fastmode when needed to avoid unnecessary hardware resets on every partial frame.
    if (full_refresh) {
        if (epd_fastmode_ != 0) {
            g_epd.fastmodeOff();
            epd_fastmode_ = 0;
        }
    } else {
        if (epd_fastmode_ != 1) {
            g_epd.fastmodeOn(false);
            epd_fastmode_ = 1;
        }
    }

    // Canvas1Bit uses 1=white, 0=black, row-aligned 32 bytes/row -> matches full framebuffer 1:1
    // The 5 ms esp_timer continues sampling PRG cleanly throughout g_epd.update().
    g_epd.drawBitmap(0, 0, framebuffer, DisplaySpec::WIDTH, DisplaySpec::HEIGHT, WHITE, BLACK);
    g_epd.update();
    save_rtc_fb(framebuffer);
    uint32_t post_ms = millis();
    if (!last_wake_was_timer_ && (!timer_wakeup_ || ever_pressed_since_wake_)) {
        last_button_ms_ = post_ms;
    }
}

void Esp32HeltecPlatform::read_battery_safe(int& pct, float& volts) {
    // Never touch ADC2 (GPIO 20) while Wi-Fi is active or right after Wi-Fi sag (<5s)
    if (WiFi.getMode() != WIFI_OFF ||
        (last_wifi_off_ms_ != 0 && (millis() - last_wifi_off_ms_) < 5000)) {
        pct = cached_bat_pct_;
        volts = cached_bat_v_;
        return;
    }

    // Enable battery voltage divider via P-MOSFET (GPIO 19 LOW)
    pinMode(Pins::ADC_CTRL, OUTPUT);
    digitalWrite(Pins::ADC_CTRL, LOW);
    delay(10);

    // Discard first sample to settle S&H capacitor across high-impedance divider
    (void)analogReadMilliVolts(Pins::BAT_ADC);
    delay(2);

    constexpr int SAMPLES = 16;
    uint32_t sum = 0;
    uint32_t min_mv = UINT32_MAX;
    uint32_t max_mv = 0;
    for (int i = 0; i < SAMPLES; ++i) {
        uint32_t s = analogReadMilliVolts(Pins::BAT_ADC);
        sum += s;
        if (s < min_mv) min_mv = s;
        if (s > max_mv) max_mv = s;
    }

    // Cut voltage divider cleanly (keep output HIGH instead of floating)
    digitalWrite(Pins::ADC_CTRL, HIGH);

    const uint32_t trimmed = sum - min_mv - max_mv;
    const float raw_v = (static_cast<float>(trimmed) / static_cast<float>(SAMPLES - 2)) *
                        Pins::ADC_DIVIDER_RATIO / 1000.0f;

    if (g_rtc_bat.magic != RTC_BAT_MAGIC) {
        g_rtc_bat.magic = RTC_BAT_MAGIC;
        g_rtc_bat.st = {};
    }
    BatteryFilter::update(g_rtc_bat.st, raw_v, pct, volts);
    cached_bat_pct_ = pct;
    cached_bat_v_ = volts;
}

bool Esp32HeltecPlatform::is_battery_safe_for_wifi() const {
    const bool usb_powered = (cached_bat_v_ >= USB_POWERED_THRESHOLD_V);
    return battery_voltage_safe(cached_bat_v_, usb_powered, LOW_BATTERY_NO_WIFI_V);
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
    time_t now = time(nullptr);
    return (now > 0) ? static_cast<uint64_t>(now) : 0ULL;
}

SensorData Esp32HeltecPlatform::read_sensors() {
    SensorData s;
    read_battery_safe(s.battery_pct, s.battery_v);
    s.usb_powered = (s.battery_v >= USB_POWERED_THRESHOLD_V);
    s.time_synced = (time(nullptr) > 1700000000);
    return s;
}

bool Esp32HeltecPlatform::read_file(const std::string& name, std::string& out_content) {
    if (!fs_mounted_ || name.empty()) return false;
    std::string path = "/" + name;
    File f = LittleFS.open(path.c_str(), "r");
    if (!f) return false;

    size_t sz = f.size();
    if (sz > MAX_FILE_BYTES) {
        f.close();
        return false;
    }

    out_content.clear();
    out_content.resize(sz);
    size_t read_bytes = 0;
    if (sz > 0) {
        read_bytes = f.read(reinterpret_cast<uint8_t*>(&out_content[0]), sz);
    }
    f.close();
    if (read_bytes != sz) {
        out_content.clear();
        return false;
    }
    return true;
}

bool Esp32HeltecPlatform::write_file(const std::string& name, const std::string& content) {
    if (!fs_mounted_ || name.empty() || content.size() > MAX_FILE_BYTES) return false;
    std::string target = "/" + name;
    std::string tmp_path = target + ".tmp";

    File f = LittleFS.open(tmp_path.c_str(), "w");
    if (!f) return false;

    size_t written = 0;
    if (!content.empty()) {
        written = f.write(reinterpret_cast<const uint8_t*>(content.data()), content.size());
    }
    f.flush();
    bool ok = (written == content.size());
    size_t flushed_size = f.size();
    f.close();

    if (!ok || flushed_size != content.size()) {
        LittleFS.remove(tmp_path.c_str());
        return false;
    }

    if (!LittleFS.rename(tmp_path.c_str(), target.c_str())) {
        // Fallback if target replacement requires explicit unlink on older LittleFS wrapper
        LittleFS.remove(target.c_str());
        if (!LittleFS.rename(tmp_path.c_str(), target.c_str())) {
            LittleFS.remove(tmp_path.c_str());
            return false;
        }
    }
    return true;
}

void Esp32HeltecPlatform::sync_ntp_if_connected() {
    if (WiFi.status() == WL_CONNECTED) {
        configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
    }
}

NetworkInfo Esp32HeltecPlatform::start_web_portal() {
    net_info_ = {};

    // Gate Wi-Fi start on battery health to prevent brownout loops
    read_battery_safe(cached_bat_pct_, cached_bat_v_);
    g_ota_bat_v = cached_bat_v_;
    if (!is_battery_safe_for_wifi()) {
        Serial.printf("[PWR] Refusing Wi-Fi portal: low battery %.2fV\n", cached_bat_v_);
        return net_info_;
    }

    // Try saved Wi-Fi STA first (also syncs NTP clock!); fall back to WPA2 AP mode
    bool sta_ok = false;
    if (g_web_app && !g_web_app->config().wifi_ssid.empty()) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(g_web_app->config().wifi_ssid.c_str(),
                   g_web_app->config().wifi_password.c_str());
        uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) {
            delay(100);
        }
        sta_ok = (WiFi.status() == WL_CONNECTED);
    }

    if (sta_ok) {
        const time_t prev_epoch = time(nullptr);
        sync_ntp_if_connected();
        if (prev_epoch < 1700000000) {
            uint32_t nt0 = millis();
            while (time(nullptr) < 1700000000 && (millis() - nt0) < 2500) {
                delay(100);
            }
            const time_t synced_epoch = time(nullptr);
            if (synced_epoch >= 1700000000) {
                g_last_ntp_sync_epoch = static_cast<int64_t>(synced_epoch);
            }
        }
        MDNS.begin("focuspaper");
        net_info_.ap_mode = false;
        net_info_.ssid = WiFi.SSID().c_str();
        net_info_.ap_password.clear();
        net_info_.portal_pin = generate_portal_pin();
        net_info_.ip = WiFi.localIP().toString().c_str();
        net_info_.url = "http://" + net_info_.ip;
    } else {
        WiFi.mode(WIFI_AP);
        const char* ap_ssid = "FocusPaper-Setup";
        std::string ap_pass = generate_ap_password();
        WiFi.softAP(ap_ssid, ap_pass.c_str());
        delay(150);
        IPAddress ap_ip = WiFi.softAPIP();
        g_dns.start(53, "*", ap_ip);
        g_dns_active = true;
        MDNS.begin("focuspaper");
        net_info_.ap_mode = true;
        net_info_.ssid = ap_ssid;
        net_info_.ap_password = ap_pass;
        net_info_.portal_pin.clear();
        net_info_.ip = ap_ip.toString().c_str();
        net_info_.url = "http://192.168.4.1";
    }

    g_server.collectHeaders(COLLECTED_HEADERS, sizeof(COLLECTED_HEADERS) / sizeof(COLLECTED_HEADERS[0]));
    g_server.on("/", handle_root_portal);
    g_server.on("/index.html", handle_root_portal);

    // Captive portal probes (iOS, Android, Windows)
    g_server.on("/generate_204", handle_captive_redirect);
    g_server.on("/gen_204", handle_captive_redirect);
    g_server.on("/hotspot-detect.html", handle_captive_redirect);
    g_server.on("/canonical.html", handle_captive_redirect);
    g_server.on("/connecttest.txt", handle_captive_redirect);
    g_server.on("/redirect", handle_captive_redirect);

    g_server.on("/api/ota", HTTP_POST, handle_ota_finish, handle_ota_upload);
    g_server.onNotFound(route_web_request);
    g_server.begin();
    g_server_active = true;
    net_info_.active = true;
    reset_btn_fsm_to_pin();
    return net_info_;
}

void Esp32HeltecPlatform::stop_web_portal() {
    if (g_in_web_request) {
        g_deferred_stop_portal = true;
        return;
    }
    g_deferred_stop_portal = false;
    if (g_dns_active) {
        g_dns.stop();
        g_dns_active = false;
    }
    if (g_server_active) {
        g_server.stop();
        g_server_active = false;
    }
    MDNS.end();
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(false);
    WiFi.mode(WIFI_OFF);
    last_wifi_off_ms_ = millis();
    net_info_ = {};
}

NetworkInfo Esp32HeltecPlatform::get_network_info() {
    return net_info_;
}

SyncResult Esp32HeltecPlatform::run_sync_detailed(const std::string& wifi_ssid,
                                                  const std::string& wifi_pass,
                                                  const std::string& ical_url,
                                                  const std::string& tasks_sync_url,
                                                  const std::vector<std::string>& completed_sync_ids,
                                                  std::function<void(SyncStage)> progress_cb) {
    SyncResult res;
    if (wifi_ssid.empty()) {
        res.error_detail = "Sin Wi-Fi";
        return res;
    }

    read_battery_safe(cached_bat_pct_, cached_bat_v_);
    if (!is_battery_safe_for_wifi()) {
        Serial.printf("[PWR] Refusing Wi-Fi sync: low battery %.2fV\n", cached_bat_v_);
        res.error_detail = "Batería baja";
        return res;
    }

    const bool was_portal = g_server_active;
    const bool was_ap_portal = was_portal && net_info_.ap_mode;
    if (progress_cb) progress_cb(SyncStage::WIFI);
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.mode(was_ap_portal ? WIFI_AP_STA : WIFI_STA);
        WiFi.begin(wifi_ssid.c_str(), wifi_pass.c_str());
        uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) {
            delay(100);
        }
    }

    res.wifi_ok = (WiFi.status() == WL_CONNECTED);

    if (res.wifi_ok) {
        // 1. Periodic 24h NTP sync to eliminate RTC drift across weeks of deep sleep
        if (progress_cb) progress_cb(SyncStage::NTP);
        const time_t now_epoch = time(nullptr);
        const bool need_ntp = (now_epoch < 1700000000) ||
                              (g_last_ntp_sync_epoch <= 0) ||
                              (static_cast<int64_t>(now_epoch) - g_last_ntp_sync_epoch >= 86400);
        if (!need_ntp) {
            res.ntp_ok = true;
        } else {
            sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
            sync_ntp_if_connected();
            uint32_t nt0 = millis();
            while (millis() - nt0 < 8000) {
                const time_t cur = time(nullptr);
                if (cur >= 1700000000 &&
                    (now_epoch < 1700000000 || sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED)) {
                    res.ntp_ok = true;
                    g_last_ntp_sync_epoch = static_cast<int64_t>(cur);
                    break;
                }
                delay(100);
            }
        }
        if (!res.ntp_ok) {
            append_sync_error(res.error_detail, "Error NTP");
        }
        Serial.printf("[SYNC] wifi=%d ntp=%d epoch=%ld last_ntp=%lld\n",
                      res.wifi_ok ? 1 : 0,
                      res.ntp_ok ? 1 : 0,
                      static_cast<long>(time(nullptr)),
                      static_cast<long long>(g_last_ntp_sync_epoch));

        if ((!ical_url.empty() || !tasks_sync_url.empty()) && progress_cb) {
            progress_cb(SyncStage::FETCHING);
        }

        // 2. Fetch Apple iCloud calendar (.ics) in its own scope so TLS buffers (~40 KB)
        //    are completely freed before starting the Google Tasks HTTPS request.
        if (!ical_url.empty()) {
            res.ics_requested = true;
            {
                std::string url = IcsParser::normalize_url(ical_url);
                if (IcsParser::starts_with_ci(url, "https://")) {
                    IcsStreamCtx ctx;
                    ctx.out = &res.ics_raw;
                    ctx.max_bytes = MAX_ICS_BYTES;
                    ctx.overflow = false;

                    auto cfg = std::unique_ptr<esp_http_client_config_t>(new esp_http_client_config_t{});
                    cfg->url = url.c_str();
                    cfg->event_handler = ics_http_event_handler;
                    cfg->user_data = &ctx;
                    cfg->crt_bundle_attach = esp_crt_bundle_attach;
                    cfg->timeout_ms = 12000;
                    cfg->max_redirection_count = 4;
                    cfg->disable_auto_redirect = false;
                    cfg->buffer_size = 4096;
                    cfg->buffer_size_tx = 1024;

                    esp_http_client_handle_t client = esp_http_client_init(cfg.get());
                    if (client) {
                        esp_err_t err = esp_http_client_perform(client);
                        int status = esp_http_client_get_status_code(client);
                        esp_http_client_cleanup(client);
                        Serial.printf("[SYNC] http err=%d status=%d bytes=%u overflow=%d\n",
                                      static_cast<int>(err),
                                      status,
                                      static_cast<unsigned>(res.ics_raw.size()),
                                      ctx.overflow ? 1 : 0);
                        if (err == ESP_OK && status == 200 && !ctx.overflow) {
                            res.ics_ok = true;
                        } else {
                            res.ics_raw.clear();
                            res.ics_raw.shrink_to_fit();
                        }
                    }
                }
            }
            if (!res.ics_ok) {
                append_sync_error(res.error_detail, "Error Calendario");
            }
        }

        // 3. Fetch Google Tasks over HTTPS via Apps Script web app (follows 302 to script.googleusercontent.com)
        if (!tasks_sync_url.empty()) {
            res.tasks_requested = true;
            {
                if (IcsParser::starts_with_ci(tasks_sync_url, "https://")) {
                    std::string req_url = tasks_sync_url;
                    std::string done_csv;
                    size_t done_sent = 0;
                    for (const auto& cid : completed_sync_ids) {
                        if (done_sent >= 12) break;
                        if (cid.empty()) continue;
                        std::string enc = TaskSyncParser::url_encode(cid);
                        size_t extra = (done_csv.empty() ? 6 : 1) + enc.size();
                        if (req_url.size() + done_csv.size() + extra >= 1850) break;
                        if (!done_csv.empty()) done_csv.push_back(',');
                        done_csv += enc;
                        done_sent++;
                    }
                    if (!done_csv.empty()) {
                        req_url += (req_url.find('?') == std::string::npos) ? "?done=" : "&done=";
                        req_url += done_csv;
                    }

                    IcsStreamCtx ctx;
                    ctx.out = &res.tasks_raw;
                    ctx.max_bytes = MAX_TASKS_BYTES;
                    ctx.overflow = false;

                    auto cfg = std::unique_ptr<esp_http_client_config_t>(new esp_http_client_config_t{});
                    cfg->url = req_url.c_str();
                    cfg->event_handler = ics_http_event_handler;
                    cfg->user_data = &ctx;
                    cfg->crt_bundle_attach = esp_crt_bundle_attach;
                    cfg->timeout_ms = 15000;
                    cfg->max_redirection_count = 5;
                    cfg->disable_auto_redirect = false;
                    cfg->buffer_size = 4096;
                    cfg->buffer_size_tx = 2048;

                    esp_http_client_handle_t client = esp_http_client_init(cfg.get());
                    if (client) {
                        esp_http_client_set_header(client, "Accept", "application/json");
                        esp_err_t err = esp_http_client_perform(client);
                        int status = esp_http_client_get_status_code(client);
                        esp_http_client_cleanup(client);
                        const bool has_error_key = (res.tasks_raw.find("\"error\"") != std::string::npos);
                        Serial.printf("[SYNC] tasks err=%d status=%d bytes=%u done_sent=%u overflow=%d err_json=%d\n",
                                      static_cast<int>(err),
                                      status,
                                      static_cast<unsigned>(res.tasks_raw.size()),
                                      static_cast<unsigned>(done_sent),
                                      ctx.overflow ? 1 : 0,
                                      has_error_key ? 1 : 0);
                        if (err == ESP_OK && status == 200 && !ctx.overflow &&
                            !res.tasks_raw.empty() && !has_error_key) {
                            res.tasks_ok = true;
                        } else {
                            res.tasks_raw.clear();
                            res.tasks_raw.shrink_to_fit();
                        }
                    }
                }
            }
            if (!res.tasks_ok) {
                append_sync_error(res.error_detail, "Error Tasks");
            }
        }
    } else {
        res.error_detail = "Sin Wi-Fi";
        Serial.printf("[SYNC] wifi=0 ntp=0 epoch=%ld\n", static_cast<long>(time(nullptr)));
    }

    if (!was_portal) {
        WiFi.disconnect(false);
        WiFi.mode(WIFI_OFF);
        last_wifi_off_ms_ = millis();
    } else if (was_ap_portal) {
        // Restore pure AP mode without disrupting the running SoftAP so phone portal stays stable
        WiFi.disconnect(false);
        WiFi.mode(WIFI_AP);
    }
    reset_btn_fsm_to_pin();
    return res;
}

bool Esp32HeltecPlatform::run_nightly_sync(const std::string& wifi_ssid,
                                           const std::string& wifi_pass,
                                           const std::string& ical_url,
                                           std::string& out_ics_payload,
                                           const std::string& tasks_sync_url,
                                           const std::vector<std::string>& completed_sync_ids,
                                           std::string& out_tasks_json) {
    SyncResult res = run_sync_detailed(
        wifi_ssid, wifi_pass, ical_url, tasks_sync_url, completed_sync_ids, sync_progress_cb_);
    out_ics_payload = std::move(res.ics_raw);
    out_tasks_json = std::move(res.tasks_raw);
    return res.wifi_ok && res.ntp_ok &&
           (!res.ics_requested || res.ics_ok) &&
           (!res.tasks_requested || res.tasks_ok);
}

void Esp32HeltecPlatform::set_button_multi_click_enabled(bool enabled) {
    portENTER_CRITICAL(&g_btn_mux);
    g_btn_fsm.set_multi_click_enabled(enabled);
    portEXIT_CRITICAL(&g_btn_mux);
}

void Esp32HeltecPlatform::set_power_hint(PowerHint hint, uint32_t next_wakeup_seconds) {
    power_hint_ = hint;
    next_wakeup_sec_ = next_wakeup_seconds;
}

void Esp32HeltecPlatform::poll_button_and_web(AppController& app) {
    g_web_app = &app;
    if (g_dns_active) {
        g_dns.processNextRequest();
    }
    if (g_server_active) {
        g_server.handleClient();
    }

    ButtonEvent ev;
    for (size_t i = 0; i < BTN_QUEUE_CAP && pop_btn_event(ev); ++i) {
        ever_pressed_since_wake_ = true;
        last_wake_was_timer_ = false;
        last_button_ms_ = millis();
        app.on_button(ev);
    }

    portENTER_CRITICAL(&g_btn_mux);
    const bool active_hold = g_btn_fsm.is_debounced_down() && !g_btn_fsm.is_stuck_low();
    portEXIT_CRITICAL(&g_btn_mux);
    if (active_hold) {
        ever_pressed_since_wake_ = true;
        last_wake_was_timer_ = false;
        last_button_ms_ = millis();
    }
}

bool Esp32HeltecPlatform::should_enter_deep_sleep(const AppController& app) const {
    if (power_hint_ == PowerHint::WIFI_PORTAL || g_server_active) return false;
    if (app.needs_render()) return false;
    portENTER_CRITICAL(&g_btn_mux);
    const bool btn_busy = (g_btn_q_count > 0) ||
                          (g_btn_fsm.pending_clicks() > 0) ||
                          (g_btn_fsm.is_debounced_down() && !g_btn_fsm.is_stuck_low());
    portEXIT_CRITICAL(&g_btn_mux);
    if (btn_busy) return false;
    if (power_hint_ == PowerHint::LIGHT_SLEEP) {
        return next_wakeup_sec_ == 0 &&
               (millis() - last_button_ms_) >= PAUSED_DEEP_SLEEP_FALLBACK_MS;
    }
    // Skip idle grace delay on pure RTC timer wakeups so idle/sync ticks sleep immediately
    if (timer_wakeup_ && !ever_pressed_since_wake_) return true;
    return (millis() - last_button_ms_) >= IDLE_AWAKE_GRACE_MS;
}

bool Esp32HeltecPlatform::should_enter_light_sleep(const AppController& app) const {
    if (power_hint_ != PowerHint::LIGHT_SLEEP || g_server_active) return false;
    if (app.needs_render()) return false;
    portENTER_CRITICAL(&g_btn_mux);
    const bool btn_busy = (g_btn_q_count > 0) ||
                          (g_btn_fsm.pending_clicks() > 0) ||
                          (g_btn_fsm.is_debounced_down() && !g_btn_fsm.is_stuck_low());
    portEXIT_CRITICAL(&g_btn_mux);
    if (btn_busy) return false;
    if (last_wake_was_timer_) return true;
    return (millis() - last_button_ms_) >= LIGHT_SLEEP_GRACE_MS;
}

void Esp32HeltecPlatform::enter_light_sleep(AppController&) {
    stop_btn_timer();

    const gpio_num_t btn_gpio = static_cast<gpio_num_t>(Pins::BTN_PRG);
    portENTER_CRITICAL(&g_btn_mux);
    const bool stuck_low = g_btn_fsm.is_stuck_low();
    portEXIT_CRITICAL(&g_btn_mux);

    const bool pin_low_before = (gpio_get_level(btn_gpio) == 0);
    if (pin_low_before && !stuck_low) {
        start_btn_timer();
        last_wake_was_timer_ = false;
        last_button_ms_ = millis();
        return;
    }

    // Never arm low-level GPIO wakeup when PRG is fault-latched stuck LOW (prevents wake loop).
    const bool arm_gpio_wake = !stuck_low;
    if (arm_gpio_wake) {
        gpio_wakeup_enable(btn_gpio, GPIO_INTR_LOW_LEVEL);
        esp_sleep_enable_gpio_wakeup();
    }

    uint32_t sleep_s = (next_wakeup_sec_ > 0) ? next_wakeup_sec_ : 300U;
    esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(sleep_s) * 1000000ULL);

    Serial.flush();
    esp_light_sleep_start();

    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    if (arm_gpio_wake) {
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
        gpio_wakeup_disable(btn_gpio);
    }

    const uint32_t now = millis();
    const bool pin_low_after = (gpio_get_level(btn_gpio) == 0);
    if (cause == ESP_SLEEP_WAKEUP_GPIO) {
        portENTER_CRITICAL(&g_btn_mux);
        clear_btn_queue_locked();
        if (pin_low_after) {
            g_btn_fsm.seed_wake_press(true, now);
            last_wake_was_timer_ = false;
            ever_pressed_since_wake_ = true;
            last_button_ms_ = now;
        } else {
            // Light Sleep wakes in ~1 ms; reading HIGH immediately indicates a micro-bounce
            // glitch rather than an intentional human tap, so do NOT synthesize a click.
            g_btn_fsm.reset(false, now);
            last_wake_was_timer_ = true;
        }
        portEXIT_CRITICAL(&g_btn_mux);
    } else {
        last_wake_was_timer_ = true;
        if (!(stuck_low && pin_low_after)) {
            portENTER_CRITICAL(&g_btn_mux);
            clear_btn_queue_locked();
            g_btn_fsm.reset(pin_low_after, now);
            portEXIT_CRITICAL(&g_btn_mux);
        }
    }

    start_btn_timer();
}

void Esp32HeltecPlatform::enter_deep_sleep(const SessionState& st) {
    save_rtc_state(st);

    // Official heltec-eink-modules shutdown sequence (puts panel/board into ~18 uA sleep)
    Platform::prepareToSleep();
    // Restore AUTO for RTC_PERIPH because Platform::prepareToSleep() forces OFF on IDF 4.x,
    // which would interfere with EXT0 wakeup / internal RTC pull-up on GPIO 0 (PRG).
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_AUTO);
    epd_initialized_ = false;
    epd_fastmode_ = -1;

    // Prevent SPI back-powering through e-Paper ESD diodes while Vext is cut
    set_spi_pins_low_power();

    // Hold VEXT_PWR HIGH (panel OFF) and ADC_CTRL HIGH (P-MOSFET OFF) across deep sleep
    pinMode(Pins::VEXT_PWR, OUTPUT);
    digitalWrite(Pins::VEXT_PWR, HIGH);
    pinMode(Pins::ADC_CTRL, OUTPUT);
    digitalWrite(Pins::ADC_CTRL, HIGH);
    gpio_hold_en(static_cast<gpio_num_t>(Pins::VEXT_PWR));
    gpio_hold_en(static_cast<gpio_num_t>(Pins::ADC_CTRL));
    gpio_deep_sleep_hold_en();

    // Stop 5 ms button timer before waiting for PRG release and configuring sleep wakeup
    stop_btn_timer();

    // Wait briefly for PRG release so deep sleep doesn't glitch mid-press
    uint32_t release_wait_t0 = millis();
    while (digitalRead(Pins::BTN_PRG) == LOW && (millis() - release_wait_t0) < 2000) {
        delay(10);
    }

    const gpio_num_t btn_gpio = static_cast<gpio_num_t>(Pins::BTN_PRG);
    const bool still_low = (gpio_get_level(btn_gpio) == 0);
    if (!still_low) {
        // Wake on single PRG button (GPIO 0 LOW) with explicit RTC pull-up
        rtc_gpio_pullup_en(btn_gpio);
        rtc_gpio_pulldown_dis(btn_gpio);
        esp_sleep_enable_ext0_wakeup(btn_gpio, 0);
    } else {
        // Stuck LOW after 2 s wait: skip EXT0 to prevent an infinite deep-sleep wake loop
        Serial.println("[PWR] PRG still LOW after 2s; skipping EXT0 wake (timer only)");
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_EXT0);
    }

    if (next_wakeup_sec_ > 0) {
        esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(next_wakeup_sec_) * 1000000ULL);
    } else if (still_low) {
        // Ensure device can recover periodically if a jammed button is later freed
        esp_sleep_enable_timer_wakeup(900ULL * 1000000ULL);
    } else {
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    }

    Serial.flush();
    esp_deep_sleep_start();
}

#endif // PLATFORM_SIMULATOR
