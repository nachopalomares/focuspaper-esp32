#include "sim_platform.h"
#include "core/ics_parser.h"
#include "ui/font_bitmap.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/stat.h>

namespace {

constexpr uint32_t LONG_PRESS_MS = 750;
constexpr uint32_t DOUBLE_CLICK_MS = 320;
constexpr uint32_t DEBOUNCE_MS = 35;

struct SingleButtonHelp {
    const char* short_act;
    const char* long_act;
    const char* double_act;
};

SingleButtonHelp help_for_screen(ScreenMode mode) {
    switch (mode) {
        case ScreenMode::IDLE:
            return {"Abrir Menú", "Empezar Pomodoro", "— (ya en Inicio)"};
        case ScreenMode::MENU:
            return {"Mover fila", "Entrar / Más opc.", "Atrás / Inicio"};
        case ScreenMode::POMODORO_FOCUS:
            return {"Pausar sesión", "Marcar tarea hecha", "Confirmar abandono"};
        case ScreenMode::POMODORO_PAUSED:
            return {"Sin acción (seguro)", "Reanudar sesión", "Salir (confirmar)"};
        case ScreenMode::CONFIRM_ABANDON:
            return {"Seguir estudiando", "Rendirme (registra)", "Seguir estudiando"};
        case ScreenMode::WARMUP_DONE:
            return {"Seguir en Flowtime", "Extender bloque", "Volver a Inicio"};
        case ScreenMode::FLOWTIME_FOCUS:
            return {"Pausar flujo", "Terminar y descansar", "Salir (>=5m conf.)"};
        case ScreenMode::FLOWTIME_PAUSED:
            return {"Reanudar flujo", "Terminar y descansar", "Salir (>=5m conf.)"};
        case ScreenMode::POMODORO_BREAK:
            return {"Pausa Zen (3 pasos)", "Saltar descanso", "Volver a Inicio"};
        case ScreenMode::ZEN_BREAK:
            return {"Siguiente paso", "Siguiente / Volver", "Volver al descanso"};
        case ScreenMode::BONSAI_VIEW:
            return {"-", "Nuevo (si >=700 XP)", "Volver atrás"};
        case ScreenMode::TASKS:
            return {"Deslizar tarea", "Hecha / Pendiente", "Volver a Inicio"};
        case ScreenMode::POMODORO_EDIT:
            return {"Subir valor / Perfil", "Siguiente / Empezar", "Guardar y volver"};
        case ScreenMode::DEADLINES:
            return {"Deslizar entrega", "Empezar Pomodoro", "Volver al Menú"};
        case ScreenMode::STATS:
            return {"Ver Mi Bonsái", "Ver Mi Bonsái", "Volver al Menú"};
        case ScreenMode::WEB_CONFIG:
            return {"QR Wi-Fi / Portal", "Cerrar Portal Web", "Salir (Cerrar Web)"};
        case ScreenMode::HIBERNATE:
            return {"Despertar a Inicio", "Empezar Pomodoro", "Despertar a Inicio"};
    }
    return {"-", "-", "-"};
}

} // namespace

SimPlatform::SimPlatform(const std::string& data_dir) : data_dir_(data_dir) {
    std::memset(last_fb_, 0xFF, sizeof(last_fb_));
    ::mkdir(data_dir_.c_str(), 0755);
}

SimPlatform::~SimPlatform() {
    shutdown();
}

bool SimPlatform::init_window() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "[SIM] SDL_Init error: " << SDL_GetError() << "\n";
        return false;
    }
    window_ = SDL_CreateWindow(
        "FocusPaper Simulador — Heltec Wireless Paper (250x122, 1 botón)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WIN_W, WIN_H, SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!window_) {
        std::cerr << "[SIM] SDL_CreateWindow error: " << SDL_GetError() << "\n";
        return false;
    }
    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) {
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    }
    SDL_RenderSetLogicalSize(renderer_, WIN_W, WIN_H);
    epd_tex_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                 DisplaySpec::WIDTH, DisplaySpec::HEIGHT);
    return epd_tex_ != nullptr;
}

void SimPlatform::shutdown() {
    http_.stop();
    if (epd_tex_) { SDL_DestroyTexture(epd_tex_); epd_tex_ = nullptr; }
    if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
    if (window_) { SDL_DestroyWindow(window_); window_ = nullptr; }
    SDL_Quit();
}

void SimPlatform::display_flush(const uint8_t* framebuffer, bool full_refresh) {
    std::memcpy(last_fb_, framebuffer, DisplaySpec::BUFFER_BYTES);
    sim_battery_pct_ = std::max(1.0f, sim_battery_pct_ - (full_refresh ? 0.010f : 0.003f));

    if (full_refresh) {
        full_refresh_total_++;
        flash_until_ms_ = SDL_GetTicks() + 150;
    } else {
        partial_refresh_total_++;
    }

    if (!epd_tex_) return;
    uint32_t pixels[DisplaySpec::WIDTH * DisplaySpec::HEIGHT];
    constexpr uint32_t PAPER = 0xFFECEAE1;
    constexpr uint32_t INK   = 0xFF191918;

    for (int y = 0; y < DisplaySpec::HEIGHT; ++y) {
        for (int x = 0; x < DisplaySpec::WIDTH; ++x) {
            int idx = y * DisplaySpec::ROW_BYTES + (x >> 3);
            uint8_t mask = static_cast<uint8_t>(0x80 >> (x & 7));
            bool is_white = (last_fb_[idx] & mask) != 0;
            pixels[y * DisplaySpec::WIDTH + x] = is_white ? PAPER : INK;
        }
    }
    SDL_UpdateTexture(epd_tex_, nullptr, pixels, DisplaySpec::WIDTH * sizeof(uint32_t));
}

uint64_t SimPlatform::get_epoch_seconds() {
    std::time_t t = std::time(nullptr);
    int64_t adj = static_cast<int64_t>(t) + time_offset_sec_;
    return adj > 0 ? static_cast<uint64_t>(adj) : 0;
}

DateTime SimPlatform::get_datetime() {
    std::time_t t = static_cast<std::time_t>(get_epoch_seconds());
    std::tm lt{};
    localtime_r(&t, &lt);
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

SensorData SimPlatform::read_sensors() {
    SensorData s;
    s.battery_pct = static_cast<int>(sim_battery_pct_ + 0.5f);
    s.battery_v = 3.3f + (sim_battery_pct_ / 100.0f) * 0.9f;
    s.usb_powered = false;
    s.time_synced = true;
    return s;
}

bool SimPlatform::read_file(const std::string& name, std::string& out_content) {
    std::ifstream ifs(data_dir_ + "/" + name);
    if (!ifs.is_open()) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    out_content = ss.str();
    return true;
}

bool SimPlatform::write_file(const std::string& name, const std::string& content) {
    std::ofstream ofs(data_dir_ + "/" + name, std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << content;
    return ofs.good();
}

NetworkInfo SimPlatform::start_web_portal() {
    http_.start(8080);
    std::cout << "[SIM] Portal Web Local activo en: " << http_.url() << "\n";
    return get_network_info();
}

void SimPlatform::stop_web_portal() {
    if (http_.is_running()) {
        std::cout << "[SIM] Portal Web Local apagado (Wi-Fi OFF -> Deep Sleep ~20 uA)\n";
    }
    http_.stop();
}

NetworkInfo SimPlatform::get_network_info() {
    NetworkInfo ni;
    ni.active = http_.is_running();
    ni.ap_mode = false;
    ni.ssid = "Mac-Local";
    ni.ip = "127.0.0.1:" + std::to_string(http_.port());
    ni.url = http_.url();
    return ni;
}

bool SimPlatform::run_nightly_sync(const std::string& wifi_ssid, const std::string&,
                                   const std::string& ical_url,
                                   std::string& out_ics_payload,
                                   const std::string& tasks_sync_url,
                                   const std::vector<std::string>& completed_sync_ids,
                                   std::string& out_tasks_json) {
    out_ics_payload.clear();
    out_tasks_json.clear();
    if (wifi_ssid.empty()) {
        last_event_text_ = "Falta SSID Wi-Fi para sincronizar";
        last_event_ms_ = SDL_GetTicks();
        std::cout << "[SIM] Sync abortada: falta Wi-Fi SSID\n";
        return false;
    }

    bool ok = true;
    if (sync_progress_cb_) {
        sync_progress_cb_(SyncStage::WIFI);
        SDL_Delay(180);
        sync_progress_cb_(SyncStage::NTP);
        SDL_Delay(180);
    }
    if ((!ical_url.empty() || !tasks_sync_url.empty()) && sync_progress_cb_) {
        sync_progress_cb_(SyncStage::FETCHING);
        SDL_Delay(180);
    }
    if (!ical_url.empty()) {
        std::string url = IcsParser::normalize_url(ical_url);
        // Require https:// after webcal:// normalization and block shell metacharacters
        bool safe = (url.compare(0, 8, "https://") == 0);
        for (char c : url) {
            if (c == '\'' || c == '"' || c == ';' || c == '`' || c == '$' ||
                c == '|' || c == '&' || c == '\n' || c == '\r') {
                safe = false;
                break;
            }
        }
        int exit_status = -1;
        if (safe) {
            std::string cmd = "curl -fsSL --max-time 6 '" + url + "' 2>/dev/null";
            FILE* fp = ::popen(cmd.c_str(), "r");
            if (fp) {
                char buf[2048];
                while (size_t n = std::fread(buf, 1, sizeof(buf), fp)) {
                    out_ics_payload.append(buf, n);
                    if (out_ics_payload.size() > 262144) break;
                }
                exit_status = ::pclose(fp);
            }
        }
        if (safe && exit_status == 0 && !out_ics_payload.empty()) {
            last_event_text_ = "Apple Calendar sincronizado OK";
            std::cout << "[SIM] Apple Calendar (.ics) descargado (" << out_ics_payload.size() << " bytes)\n";
        } else {
            ok = false;
            out_ics_payload.clear();
            last_event_text_ = safe ? "Error descargando calendario .ics"
                                    : "URL .ics no válida (use https:// o webcal://)";
            std::cout << "[SIM] No se pudo descargar el .ics desde: " << url << "\n";
        }
    } else {
        last_event_text_ = "Sync nocturna NTP OK (sin URL .ics)";
        std::cout << "[SIM] Sync nocturna simulada: hora NTP sincronizada\n";
    }
    if (!tasks_sync_url.empty()) {
        std::cout << "[SIM] Google Tasks sync omitida en simulador local (usa la placa ESP32-S3 para HTTPS; completadas pendientes: "
                  << completed_sync_ids.size() << ")\n";
    }
    last_event_ms_ = SDL_GetTicks();
    return ok;
}

void SimPlatform::set_power_hint(PowerHint hint, uint32_t next_wakeup_seconds) {
    power_hint_ = hint;
    next_wakeup_sec_ = next_wakeup_seconds;
}

void SimPlatform::fast_forward_seconds(int64_t delta_sec) {
    time_offset_sec_ += delta_sec;
    if (delta_sec == 60) last_event_text_ = "Reloj adelantado +1 min";
    else if (delta_sec == 300) last_event_text_ = "Reloj adelantado +5 min";
    else if (delta_sec == 86400) last_event_text_ = "Reloj adelantado +1 día";
    last_event_ms_ = SDL_GetTicks();
}

void SimPlatform::dispatch_gesture(ButtonGesture g, AppController& app) {
    const char* gname = (g == ButtonGesture::SHORT_PRESS)  ? "1x Corta"
                      : (g == ButtonGesture::DOUBLE_PRESS) ? "2x Doble"
                      : (g == ButtonGesture::TRIPLE_PRESS) ? "3x Triple"
                      : (g == ButtonGesture::QUAD_PRESS)   ? "4x Wi-Fi"
                      : "Larga";
    last_event_text_ = std::string("Botón PRG -> ") + gname;
    last_event_ms_ = SDL_GetTicks();
    app.on_button({ButtonId::PRG, g});
}

void SimPlatform::handle_raw_button(bool raw_down, uint32_t now_ms) {
    if (raw_down != prg_btn_.raw_down) {
        prg_btn_.raw_down = raw_down;
        prg_btn_.raw_change_ms = now_ms;
    }
}

void SimPlatform::handle_button_down(uint32_t now_ms) {
    handle_raw_button(true, now_ms);
}

void SimPlatform::handle_button_up(uint32_t now_ms) {
    handle_raw_button(false, now_ms);
}

void SimPlatform::flush_button_gestures(uint32_t now_ms, AppController& app) {
    if (prg_btn_.raw_down != prg_btn_.is_down &&
        (now_ms - prg_btn_.raw_change_ms >= DEBOUNCE_MS)) {
        prg_btn_.is_down = prg_btn_.raw_down;
        if (prg_btn_.is_down) {
            prg_btn_.down_ms = now_ms;
            prg_btn_.long_fired = false;
        } else if (!prg_btn_.long_fired) {
            prg_btn_.pending_clicks++;
            prg_btn_.last_release_ms = now_ms;
        }
    }

    if (prg_btn_.is_down && !prg_btn_.long_fired && (now_ms - prg_btn_.down_ms >= LONG_PRESS_MS)) {
        prg_btn_.long_fired = true;
        prg_btn_.pending_clicks = 0;
        dispatch_gesture(ButtonGesture::LONG_PRESS, app);
    }
    if (!prg_btn_.is_down && prg_btn_.pending_clicks > 0 &&
        (now_ms - prg_btn_.last_release_ms >= DOUBLE_CLICK_MS)) {
        ButtonGesture g = (prg_btn_.pending_clicks >= 4) ? ButtonGesture::QUAD_PRESS
                        : (prg_btn_.pending_clicks == 3) ? ButtonGesture::TRIPLE_PRESS
                        : (prg_btn_.pending_clicks == 2) ? ButtonGesture::DOUBLE_PRESS
                        : ButtonGesture::SHORT_PRESS;
        prg_btn_.pending_clicks = 0;
        dispatch_gesture(g, app);
    }
}

bool SimPlatform::poll_and_present(AppController& app) {
    SDL_Event ev;
    uint32_t now_ms = SDL_GetTicks();

    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) return false;

        if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
            SDL_Keycode k = ev.key.keysym.sym;
            bool shift = (ev.key.keysym.mod & KMOD_SHIFT) != 0;
            if (k == SDLK_ESCAPE || k == SDLK_q) return false;
            else if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_p) {
                if (shift) dispatch_gesture(ButtonGesture::LONG_PRESS, app);
                else handle_button_down(now_ms);
            } else if (k == SDLK_w) {
                app.toggle_web_portal();
                last_event_text_ = "Atajo [W] -> Portal Web Local";
                last_event_ms_ = now_ms;
            } else if (k == SDLK_n) {
                app.trigger_sync_now();
            } else if (k == SDLK_1) {
                fast_forward_seconds(60);
            } else if (k == SDLK_5) {
                fast_forward_seconds(5 * 60);
            } else if (k == SDLK_d) {
                fast_forward_seconds(24 * 3600);
            } else if (k == SDLK_0) {
                time_offset_sec_ = 0;
                last_event_text_ = "Reloj simulado devuelto a fecha real";
                last_event_ms_ = now_ms;
            } else if (k == SDLK_s) {
                std::string path = data_dir_ + "/screenshot.bmp";
                if (save_epaper_bmp(path)) {
                    last_event_text_ = "Captura 250x122 guardada en data/screenshot.bmp";
                    last_event_ms_ = now_ms;
                }
            }
        } else if (ev.type == SDL_KEYUP) {
            SDL_Keycode k = ev.key.keysym.sym;
            if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_p) handle_button_up(now_ms);
        } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
            SDL_Point pt{ev.button.x, ev.button.y};
            if (SDL_PointInRect(&pt, &edge_prg_rect_) || SDL_PointInRect(&pt, &main_prg_rect_)) {
                prg_btn_.mouse_pressed_prg = true;
                handle_button_down(now_ms);
            } else if (SDL_PointInRect(&pt, &g1_rect_)) {
                dispatch_gesture(ButtonGesture::SHORT_PRESS, app);
            } else if (SDL_PointInRect(&pt, &g2_rect_)) {
                dispatch_gesture(ButtonGesture::DOUBLE_PRESS, app);
            } else if (SDL_PointInRect(&pt, &gL_rect_)) {
                dispatch_gesture(ButtonGesture::LONG_PRESS, app);
            } else if (SDL_PointInRect(&pt, &skip_1m_rect_)) {
                fast_forward_seconds(60);
            } else if (SDL_PointInRect(&pt, &skip_5m_rect_)) {
                fast_forward_seconds(5 * 60);
            } else if (SDL_PointInRect(&pt, &skip_1d_rect_)) {
                fast_forward_seconds(24 * 3600);
            }
        } else if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) {
            if (prg_btn_.mouse_pressed_prg) {
                prg_btn_.mouse_pressed_prg = false;
                handle_button_up(now_ms);
            }
        }
    }

    flush_button_gestures(SDL_GetTicks(), app);
    http_.poll(app);
    render_window(app);
    return true;
}

void SimPlatform::draw_overlay_text(int x, int y, const std::string& text, int scale, SDL_Color col) {
    SDL_SetRenderDrawColor(renderer_, col.r, col.g, col.b, col.a);
    int cx = x;
    size_t i = 0;
    while (i < text.size()) {
        uint32_t cp = 0;
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x80) { cp = c; i += 1; }
        else if ((c & 0xE0) == 0xC0 && i + 1 < text.size()) {
            cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3F);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < text.size()) {
            cp = ((c & 0x0F) << 12) |
                 ((static_cast<unsigned char>(text[i + 1]) & 0x3F) << 6) |
                 (static_cast<unsigned char>(text[i + 2]) & 0x3F);
            i += 3;
        } else { i += 1; continue; }

        const uint8_t* glyph = Font5x7::lookup(cp);
        for (int gx = 0; gx < 5; ++gx) {
            uint8_t bits = glyph[gx];
            for (int gy = 0; gy < 7; ++gy) {
                if (bits & (1 << gy)) {
                    SDL_Rect r{cx + gx * scale, y + gy * scale, scale, scale};
                    SDL_RenderFillRect(renderer_, &r);
                }
            }
        }
        cx += 6 * scale;
    }
}

void SimPlatform::render_window(const AppController& app) {
    uint32_t now_ms = SDL_GetTicks();

    // Desk backdrop
    SDL_SetRenderDrawColor(renderer_, 26, 28, 33, 255);
    SDL_RenderClear(renderer_);

    // Top feedback toast
    bool recent = (now_ms - last_event_ms_) < 2200;
    draw_overlay_text(28, 10, "Ultimo gesto: " + last_event_text_, 1,
                      recent ? SDL_Color{132, 232, 172, 255} : SDL_Color{146, 152, 164, 255});

    // Top edge physical PRG button protruding from the Heltec Wireless Paper casing
    SDL_Rect edge = prg_btn_.is_down
        ? SDL_Rect{edge_prg_rect_.x, edge_prg_rect_.y + 4, edge_prg_rect_.w, edge_prg_rect_.h}
        : edge_prg_rect_;
    SDL_SetRenderDrawColor(renderer_, prg_btn_.is_down ? 112 : 196,
                           prg_btn_.is_down ? 214 : 192,
                           prg_btn_.is_down ? 156 : 182, 255);
    SDL_RenderFillRect(renderer_, &edge);
    SDL_SetRenderDrawColor(renderer_, 90, 88, 82, 255);
    SDL_RenderDrawRect(renderer_, &edge);
    draw_overlay_text(edge.x + 16, edge.y + 4, "PRG (IO0)", 1, {24, 26, 28, 255});

    // Sleek 3D-printed matte Heltec Wireless Paper enclosure
    SDL_Rect casing{EPD_X - 20, EPD_Y - 16, EPD_W + 40, EPD_H + 32};
    SDL_SetRenderDrawColor(renderer_, 238, 236, 229, 255);
    SDL_RenderFillRect(renderer_, &casing);
    SDL_SetRenderDrawColor(renderer_, 170, 167, 158, 255);
    SDL_RenderDrawRect(renderer_, &casing);

    // Recessed e-Paper bezel
    SDL_Rect bezel{EPD_X - 4, EPD_Y - 4, EPD_W + 8, EPD_H + 8};
    SDL_SetRenderDrawColor(renderer_, 38, 38, 36, 255);
    SDL_RenderFillRect(renderer_, &bezel);

    // 250x122 e-Paper display scaled 3x (750x366)
    SDL_Rect dst{EPD_X, EPD_Y, EPD_W, EPD_H};
    if (now_ms < flash_until_ms_) {
        uint32_t rem = flash_until_ms_ - now_ms;
        SDL_SetRenderDrawColor(renderer_, rem > 75 ? 24 : 236, rem > 75 ? 24 : 234, rem > 75 ? 23 : 225, 255);
        SDL_RenderFillRect(renderer_, &dst);
    } else if (epd_tex_) {
        SDL_RenderCopy(renderer_, epd_tex_, nullptr, &dst);
    }

    // === Interactive 1-Button Control Deck below the hardware ===
    SingleButtonHelp help = help_for_screen(app.state().screen);

    // 1. Main tactile PRG simulator button (supports real press/double/hold!)
    SDL_SetRenderDrawColor(renderer_, prg_btn_.is_down ? 64 : 44,
                           prg_btn_.is_down ? 120 : 48,
                           prg_btn_.is_down ? 88 : 56, 255);
    SDL_RenderFillRect(renderer_, &main_prg_rect_);
    SDL_SetRenderDrawColor(renderer_, 120, 214, 158, 255);
    SDL_RenderDrawRect(renderer_, &main_prg_rect_);
    draw_overlay_text(main_prg_rect_.x + 14, main_prg_rect_.y + 12, "BOTÓN PRG (IO0)", 1, {120, 214, 158, 255});
    draw_overlay_text(main_prg_rect_.x + 14, main_prg_rect_.y + 28, "Clic o [Espacio]", 1, {235, 238, 244, 255});
    draw_overlay_text(main_prg_rect_.x + 14, main_prg_rect_.y + 42, "1x / 2x / Mantener", 1, {160, 168, 180, 255});

    // Hold progress bar inside main PRG button
    SDL_Rect bar_bg{main_prg_rect_.x + 12, main_prg_rect_.y + 58, main_prg_rect_.w - 24, 6};
    SDL_SetRenderDrawColor(renderer_, 60, 66, 76, 255);
    SDL_RenderFillRect(renderer_, &bar_bg);
    if (prg_btn_.is_down) {
        float prog = std::min(1.0f, static_cast<float>(now_ms - prg_btn_.down_ms) / static_cast<float>(LONG_PRESS_MS));
        SDL_Rect bar_fg{bar_bg.x, bar_bg.y, static_cast<int>(bar_bg.w * prog), bar_bg.h};
        SDL_SetRenderDrawColor(renderer_, 120, 214, 158, 255);
        SDL_RenderFillRect(renderer_, &bar_fg);
    }

    // 2. Three direct clickable gesture cards showing exact current actions
    auto draw_gesture_card = [&](const SDL_Rect& r, const char* badge, const char* desc, SDL_Color accent) {
        SDL_SetRenderDrawColor(renderer_, 38, 41, 48, 255);
        SDL_RenderFillRect(renderer_, &r);
        SDL_SetRenderDrawColor(renderer_, 76, 82, 96, 255);
        SDL_RenderDrawRect(renderer_, &r);

        SDL_Rect hdr{r.x, r.y, r.w, 22};
        SDL_SetRenderDrawColor(renderer_, accent.r, accent.g, accent.b, 255);
        SDL_RenderFillRect(renderer_, &hdr);
        draw_overlay_text(r.x + 10, r.y + 7, badge, 1, {20, 22, 26, 255});
        draw_overlay_text(r.x + 10, r.y + 34, desc, 1, {236, 240, 246, 255});
        draw_overlay_text(r.x + 10, r.y + 54, "(clic para probar)", 1, {132, 140, 154, 255});
    };

    draw_gesture_card(g1_rect_, "1x  NAVEGAR / MOVER", help.short_act,  {120, 214, 158, 255});
    draw_gesture_card(gL_rect_, "L   ENTRAR (0.75s)",  help.long_act,   {238, 192, 118, 255});
    draw_gesture_card(g2_rect_, "2x  SALIR / ATRÁS",   help.double_act, {132, 184, 242, 255});

    // 3. Quick time-skip buttons
    auto draw_mini = [&](const SDL_Rect& r, const char* label) {
        SDL_SetRenderDrawColor(renderer_, 46, 50, 58, 255);
        SDL_RenderFillRect(renderer_, &r);
        SDL_SetRenderDrawColor(renderer_, 86, 92, 106, 255);
        SDL_RenderDrawRect(renderer_, &r);
        draw_overlay_text(r.x + 12, r.y + 7, label, 1, {230, 234, 242, 255});
    };
    draw_mini(skip_1m_rect_, "[1] +1 min");
    draw_mini(skip_5m_rect_, "[5] +5 min");
    draw_mini(skip_1d_rect_, "[D] +1 día");

    // Telemetry & shortcuts footer
    const char* mode_str = (power_hint_ == PowerHint::WIFI_PORTAL) ? "WI-FI WEB (~110mA)"
                         : (power_hint_ == PowerHint::LIGHT_SLEEP) ? "LIGHT SLEEP (~1mA)"
                                                                   : "DEEP SLEEP (~20uA)";
    DateTime sim_dt = get_datetime();
    char line1[160];
    std::snprintf(line1, sizeof(line1),
                  "Heltec 2.13\" (250x122) | %02d/%02d/%04d | %s | Full:%d Parc:%d | RAM:%d B",
                  sim_dt.day, sim_dt.month, sim_dt.year, mode_str,
                  full_refresh_total_, partial_refresh_total_, DisplaySpec::BUFFER_BYTES);
    draw_overlay_text(26, 534, line1, 1, {205, 210, 218, 255});

    if (http_.is_running()) {
        draw_overlay_text(26, 556, "Portal Web Local activo -> " + http_.url() + "   (Pulsa [W], L o 2x para cerrar)",
                          1, {132, 232, 172, 255});
    } else {
        char line2[140];
        std::snprintf(line2, sizeof(line2),
                      "Atajos: [Espacio] PRG  [W] Web  [N] Sync NTP  [1/5/D] Reloj  [S] BMP  | Perfil: %s %d/%d",
                      app.config().current_profile().name.c_str(),
                      app.config().current_profile().focus_min,
                      app.config().current_profile().short_break_min);
        draw_overlay_text(26, 556, line2, 1, {138, 146, 160, 255});
    }

    SDL_RenderPresent(renderer_);
}

bool SimPlatform::save_epaper_bmp(const std::string& path) const {
    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(
        0, DisplaySpec::WIDTH, DisplaySpec::HEIGHT, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surf) return false;
    uint32_t* px = static_cast<uint32_t*>(surf->pixels);
    for (int y = 0; y < DisplaySpec::HEIGHT; ++y) {
        for (int x = 0; x < DisplaySpec::WIDTH; ++x) {
            int idx = y * DisplaySpec::ROW_BYTES + (x >> 3);
            uint8_t mask = static_cast<uint8_t>(0x80 >> (x & 7));
            bool is_white = (last_fb_[idx] & mask) != 0;
            px[y * DisplaySpec::WIDTH + x] = is_white ? 0xFFECEAE1 : 0xFF191918;
        }
    }
    bool ok = (SDL_SaveBMP(surf, path.c_str()) == 0);
    SDL_FreeSurface(surf);
    return ok;
}
