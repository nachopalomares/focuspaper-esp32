# FocusPaper — Heltec Wireless Paper / Pala Reader (ESP32-S3 · 2.13" e-Paper)

[English](README.md) | **Español**

Compañero minimalista de estudio y concentración para **Heltec Wireless Paper (ESP32-S3FN8)** / **Pala Reader** (`250 × 122`, **1 solo botón físico `PRG`**, batería de **1500 mAh** con *deep sleep* de **~20 µA** y varios meses de autonomía) + **simulador nativo en C++/SDL2 para macOS**.

## Características principales
* **Inicio minimalista sin reloj:** 3 zonas limpias centradas en tus próximos exámenes/entregas, tu **tarea activa** y **frases inteligentes** (frases de presión cuando llevas `0` sesiones hoy o rompiste tu racha; frases de disciplina y empuje en cuanto arrancas).
* **Modo *Fin de jornada* (hibernación real) y racha flexible:** manual desde el menú o automático tras 2 horas sin uso; congela un resumen limpio con tu Bonsái y entra en ***deep sleep* indefinido (~20 µA)** hasta que vuelvas a pulsar `PRG` (o a las 04:00 AM si tienes sync nocturna). Incluye margen de días libres (`0 / 1 / 2` días) para no perder la racha por descansar.
* **Tipografía 1-bit optimizada para e-Ink:** fuentes bitmap proporcionales **Verdana 10 pt y 12 pt** con *hinting* monocromo nativo (trazos uniformes de 1 píxel, descendentes reales y UTF-8 español completo) en un framebuffer exacto de **3.904 bytes**.
* **Modos de enfoque:**
  * **Pomodoro configurable en el propio dispositivo** (*Enfoque, Descanso corto, Descanso largo, Ciclos y Perfil*).
  * **Arranque rápido 5 min** (regla de los 5 min para romper la pereza, con extensión directa a bloque completo o Flowtime).
  * **Modo Flowtime** (cronómetro libre hacia arriba con cálculo automático de descanso proporcional `1/5`).
  * **Avisos periódicos de postura y mandíbula** durante las sesiones de enfoque (tarjeta negra de alto contraste + parpadeo silencioso de refresco completo cada `5 / 10 / 15` min, configurable desde el Portal Web).
  * **Recompensa de descanso sin móvil (Bonsái pixel-art + Reto Mental Express + Caja Sorpresa):** al completar un bloque se desbloquea en el descanso un reto de 3 rondas (*Cálculo, Secuencia lógica, Reto final*) y una Caja Sorpresa con **12 medallas coleccionables pixel-art** (*Común, Raro, Épico*) que dan XP para evolucionar tu Bonsái en 5 fases (*Semilla → Brote → Bonsái → Floración → Jardín Zen*). Solo jugable durante los descansos.
  * **Pantalla anti-abandono (`¿TE RINDES YA?`)** con registro de abandonos en estadísticas (rendirse resta vitalidad al Bonsái).
* **Sincronización con Apple Calendar (`.ics` / `webcal://`):** descarga tus exámenes y entregas futuras desde iCloud en ~4 s de Wi-Fi (cada madrugada a las 04:00 AM o manualmente con **`3x`**).
* **Portal Web Local con QR escaneable:** servidor HTTP embebido sin nube ni dependencias externas para gestionar perfiles, tareas, entregas, frases (tono *presión* o *motivación*), estadísticas en CSV y backup JSON.

---

## Controles de 1 solo botón (`PRG` · GPIO 0)

Regla universal en todas las pantallas:
* **`1x` (un pulso):** navegar / bajar / cambiar valor / pausar.
* **`L` (pulso alargado · 0.75 s):** entrar / confirmar / empezar.
* **`2x` (doble clic):** **siempre salir / volver atrás**.
* **`3x` (triple clic):** sincronizar **Apple Calendar (`.ics`)** desde *Exámenes y entregas* o *Inicio*.

---

## 1. Simulador nativo en macOS

Requisitos: `clang++` y `SDL2` (`brew install sdl2`).

```bash
make run     # Compila y lanza el simulador 250x122 (escala 3x) + servidor web local
make test    # Ejecuta la suite de tests unitarios
```

Atajos en el simulador:
* **`Espacio`** / clic en **`PRG`**: botón físico (`1x`, `2x`, `3x`, mantener `0.75 s`) + tarjetas directas clicables.
* **`W`**: abrir/cerrar Portal Web Local (`http://localhost:8080`).
* **`N`**: probar sincronización NTP + Apple Calendar (`.ics`).
* **`1` / `5` / `D` / `0`**: adelantar reloj `+1 min` / `+5 min` / `+1 día` / volver a fecha real.
* **`S`**: guardar captura exacta `250 × 122` en `data/screenshot.bmp`.

---

## 2. Flashear en Heltec Wireless Paper / Pala Reader

1. Copia `data/config.example.json` a `data/config.json` (o configúralo después desde el Portal Web en modo AP `FocusPaper-Setup`).
2. Instala [PlatformIO](https://platformio.org/) (`brew install platformio` o extensión de VS Code).
3. Conecta la placa por USB-C (si está en *deep sleep*, mantén pulsado `PRG` al conectar) y flashea:

```bash
pio run -e heltec_wp_v12 -t upload
pio run -e heltec_wp_v12 -t uploadfs
```
*(Si tu placa es revisión V1.1, usa `-e heltec_wp_v11`.)*

### Pinout (`src/config_pins.h`)
* **e-Paper 2.13" (SPI):** `MOSI=2`, `SCK=3`, `CS=4`, `DC=5`, `RST=6`, `BUSY=7`, `Vext=45` (activo en LOW)
* **Botón único:** `PRG=0` (activo en LOW, wakeup `EXT0`)
* **Batería:** `ADC_CTRL=19` (activo en LOW), `BAT_ADC=20` (ADC2, leído solo con Wi-Fi apagado)
