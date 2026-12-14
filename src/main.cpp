#include "core/app_controller.h"
#include "ui/canvas_1bit.h"
#include "ui/ui_renderer.h"

#ifdef PLATFORM_SIMULATOR

#include "sim_platform.h"
#include <SDL.h>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::string data_dir = "data";
    if (argc > 1) data_dir = argv[1];

    SimPlatform platform(data_dir);
    if (!platform.init_window()) {
        return 1;
    }

    AppController app(platform);
    Canvas1Bit canvas;
    app.init(false);

    std::cout << "=== FocusPaper Simulador — Heltec Wireless Paper / Pala Reader (250x122, 1 botón) ===\n"
              << "Controles:\n"
              << "  [Espacio] / clic PRG : 1x Corta | 2x Doble | Mantener (Larga)\n"
              << "  [W]                  : Abrir/cerrar Portal Web Local (http://localhost:8080)\n"
              << "  [1] / [5] / [D]      : Adelantar reloj +1 min / +5 min / +1 día\n"
              << "  [S]                  : Guardar captura BMP 250x122\n"
              << "  [Esc] / [Q]          : Salir\n";

    while (platform.poll_and_present(app)) {
        app.tick();
        bool full = false;
        if (app.consume_render_request(full)) {
            UiRenderer::render(app, canvas);
            platform.display_flush(canvas.data(), full);
        }
        SDL_Delay(16);
    }
    return 0;
}

#else

#include "esp32_platform.h"
#include <Arduino.h>

static Esp32HeltecPlatform g_platform;
static AppController g_app(g_platform);
static Canvas1Bit g_canvas;

void setup() {
    g_platform.begin();
    bool restored = g_platform.was_deep_sleep_wakeup() &&
                    g_platform.load_rtc_state(g_app.mutable_state());
    g_app.init(restored);

    bool full = false;
    if (g_app.consume_render_request(full)) {
        UiRenderer::render(g_app, g_canvas);
        g_platform.display_flush(g_canvas.data(), full);
    }
}

void loop() {
    g_platform.poll_button_and_web(g_app);
    g_app.tick();

    bool full = false;
    if (g_app.consume_render_request(full)) {
        UiRenderer::render(g_app, g_canvas);
        g_platform.display_flush(g_canvas.data(), full);
    }

    if (g_platform.should_enter_deep_sleep(g_app)) {
        g_platform.enter_deep_sleep(g_app.state());
    }
    delay(15);
}

#endif
