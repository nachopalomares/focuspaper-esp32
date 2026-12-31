<div align="center">

# FocusPaper

**Minimalist, distraction-free e-Paper study & focus companion for Heltec Wireless Paper (ESP32-S3)**

[![ESP32-S3](https://img.shields.io/badge/MCU-ESP32--S3FN8-E7352C?style=flat-square&logo=espressif&logoColor=white)](https://heltec.org/project/wireless-paper/)
[![Display](https://img.shields.io/badge/Display-2.13%22_e--Paper_(250%C3%97122)-181818?style=flat-square)](#screenshots)
[![Deep Sleep](https://img.shields.io/badge/Deep_Sleep-~20_%C2%B5A-2E7D32?style=flat-square)](#key-features)
[![Simulator](https://img.shields.io/badge/macOS-SDL2_Simulator-0A84FF?style=flat-square&logo=apple&logoColor=white)](#native-macos-simulator)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)](Makefile)

**English** · [Español](README.es.md)

<br />

<img src="docs/images/hero-showcase.png" alt="FocusPaper e-Paper UI Showcase" width="100%" />

</div>

---

**FocusPaper** turns a **Heltec Wireless Paper (ESP32-S3FN8)** into a dedicated, phone-free study desk companion. Designed around a **single physical `PRG` button** with a bounce-proof universal 2-gesture contract, a crisp high-legibility `250 × 122` 1-bit e-Paper display, and a **1500 mAh** battery with **~20 µA** deep sleep, it runs for months on a single charge — and ships with a **native C++/SDL2 simulator for macOS**.

## Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/home.png" alt="Study-First Home Screen" width="100%" /><br />
      <sub><b>Study-First Home</b> — Active task in <code>UI_LG</code>, bold <code>QUOTE_MD</code> quote &amp; <code>[1x] Menú | [L] Empezar 25m</code> footer</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/menu.png" alt="Two-Level Menu" width="100%" /><br />
      <sub><b>2-Level Menu</b> — <code>← Inicio</code> / <code>← Volver</code>, 20 px rows &amp; solid black <code>[&gt;]</code> selector block</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/focus.png" alt="Pomodoro Focus" width="100%" /><br />
      <sub><b>Pomodoro Focus</b> — Large digits, <code>UI_LG</code> active task &amp; clean <code>[1x] Pausar</code> dock</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/posture.png" alt="Inverted Posture Alert" width="100%" /><br />
      <sub><b>Inverted Posture Alert</b> — High-visibility <code>UI_LG</code> card readable at desk distance</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/paused.png" alt="Unified Pause Screen" width="100%" /><br />
      <sub><b>Unified Pause</b> — Pomodoro &amp; Flowtime: <code>[Reanudar]</code>, <code>[Hecha]</code>, <code>[Salir]</code>, with 60 s penalty-free grace</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/stats.png" alt="Integrated Stats and Bonsai" width="100%" /><br />
      <sub><b>Stats + Integrated Bonsai</b> — 7-day chart, daily goal, passive Bonsai, <code>9×8</code> hearts &amp; confirmed replant at <code>700 XP</code></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/hibernate.png" alt="End-of-Day Hibernate" width="100%" /><br />
      <sub><b>End-of-Day Hibernate</b> — Frozen summary, unclipped countdown, <i>Mañana:</i> &amp; <code>~20 µA</code> deep sleep</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/web_qr.png" alt="Local Web Portal with QR and PIN" width="100%" /><br />
      <sub><b>Local Web Portal</b> — Optimized <code>3x</code>-scale QR, 6-char session PIN in STA mode / dual QR in AP mode</sub>
    </td>
  </tr>
</table>

## Key Features

### Study-First Focus, Trap-Free Menu & Unified Pause
- **Study-first clock-free Home:** displays your nearest exam/deadline, the **active task** prominently in `UI_LG` (with optional `[SUBJ]` prefix and `2/4p` progress), **adaptive random quotes** in bold `QUOTE_MD` (*tough reality-check* quotes at `0` sessions today; *motivational* quotes once you start — never repeating back-to-back), and a direct `[1x] Menú | [L] Empezar 25m` action strip. From *Home* or *End of Day*, **`L`** starts Pomodoro directly in 1 gesture.
- **Trap-free 2-level menu:**
  - *Primary (7 rows):* **Warmup 5m**, **Flowtime**, **Tasks** (`Tareas`, with `▶ Estudiar` and `← Volver`), **Deadlines** (`Entregas`, with `← Volver`), **End of Day** (`Fin de jornada`), **Settings & Web >** (`Ajustes y Web >`), and **← Home** (`← Inicio`).
  - *Settings & Web (5 rows):* **Profile: \<Name\>** (inline cycle with `L`), **Sync Now** (`Sincronizar ahora`), **Stats** (`Estadísticas`, with integrated Bonsai and 2-step confirmed replant at `700 XP`), **Web Portal** (`Portal Web`, with a pre-connect `CONECTANDO WI-FI...` screen), and **← Back** (`← Volver`).
- **Three focus modes & unified pause:**
  - **Pomodoro** (profiles switchable inline in *Settings & Web* and customizable in the Web Portal), **Warmup 5m** (breaks inertia and extends into the remaining Pomodoro or Flowtime without double-counting sessions), and **Flowtime** (open count-up timer with proportional `1/5` break calculation).
  - **Identical pause dock in Pomodoro & Flowtime:** 3-option dock with **`[Reanudar]`** (Resume), **`[Hecha]`** (marks active task done and advances to the next pending task), and **`[Salir]`** (Exit, or `Desc. Xm` in Flowtime ≥ 5 min), with a **60 s penalty-free grace window** in Pomodoro and **5 min** in Flowtime before triggering the anti-abandon prompt (`¿ABANDONAR BLOQUE?`).
- **Calm breaks & passive Bonsai integrated in Stats:**
  - **Distraction-free breaks:** large countdown paired with **inline rotating calm tips** (20-20-20 vision, shoulders/jaw, water/back, 4-4 breathing) and a clean **`[Saltar] · [Inicio]`** dock.
  - **100% passive Bonsai in *Stats*:** sits alongside the 7-day bar chart and daily goal across 5 stages (*Seed → Sprout → Bonsai → Blossom → Zen Garden*) with **`9×8`** vitality hearts (`0..3`). At **`700 XP`**, a **2-step confirmed replant** rotates species (**Pine → Cherry → Maple**).
- **Desk-distance posture & end-of-block alerts:** high-contrast **inverted `UI_LG` posture/jaw card** every `5 / 10 / 15` min legible at 50 cm, plus a **partial + full refresh end-of-block flash** alert.

### High-Legibility 2.13" e-Ink, Hardened Sync & Power
- **Typography & refresh tuned for 2.13" (250×122):** new **`UI_LG`** font (`11 px` / `2.13 mm` cap height, `2 px` stems) + bold **`QUOTE_MD`** on a **3,904-byte** framebuffer with Spanish/Latin UTF-8 support; **20 px** selectable rows with a **10 px solid black `[>]` block**; automatic full refresh on quote rotation (every 30 min) and every `8` partial updates (`FULL_REFRESH_EVERY_N_PARTIALS = 8`); **`ERROR MEMORIA`** top-bar warning if LittleFS mount fails (never silently formats).
- **End-of-Day Hibernate, sleep & battery telemetry:** manual or auto-idle hibernate with frozen summary, unclipped deadline countdown, and **`Mañana: ...`** before entering **~20 µA deep sleep**; active sessions and menus use **Light Sleep (~1 mA)** with deep-sleep fallback after 5 min paused. Persistent RTC **`BatteryFilter`** (sag-immune with controlled upward recovery), **`4.30 V`** USB threshold, and pinned **`heltec-eink-modules@4.6.0`**.
- **Decoupled sync & 24 h NTP drift correction:** Apple Calendar (`.ics` / `webcal://`, LittleFS-safe **120 B UTF-8** title cap, keyword filtering, `RRULE:FREQ=WEEKLY` expansion, UTC → CET/CEST conversion) and Google Tasks (`docs/google_tasks_apps_script.js` bridge supporting up to **30 tasks**, **`doGet`/`doPost`**, and preservation of completed tasks and pomodoros) run **completely decoupled with intermediate TLS cleanup**, plus **periodic 24 h NTP resync** in RTC and configurable daytime auto-sync (`08:00–22:59`).

### Mobile-Ready Local Web Portal & Security
- **Session PIN in STA & secured AP:** in **STA** mode, displays a **random 6-character session PIN** on-screen protecting `/api/*` and `/api/ota` with constant-time validation, plus deferred portal shutdown after HTTP 200; in **AP** mode (`FocusPaper-Setup`), generates a random WPA2 password with captive DNS portal and **dual QR** (`Wi-Fi ↔ Portal`, **`3x`**-scale V2 QR with ISO quiet zone; STA toggles `IP ↔ .local`). Enforces CSRF protection (`X-FocusPaper: 1` or same-origin JSON), redacted secrets, security headers (`CSP`, `nosniff`, `DENY`, `no-store`), and payload limits (`413`).
- **Mobile-first offline workflow:** **`isDirty`** guard on `visibilitychange` (won't overwrite edits when switching apps), automatic **45 s keepalive**, **auto-save** before launching sessions, **`Cerrar Portal`** button, inline task editing + **`↑`/`↓`** reordering + **`Fijar activa`** (pin active task), **`DD/MM/YYYY`** dates, full **7-day chart** + subject summary + UTF-8 BOM CSV (formula-safe) + validated JSON backup/restore, **per-subsystem Sync breakdown** (`NTP / Calendar / Tasks`), browser **OTA** (`POST /api/ota`), and a **3-card `Dispositivo` tab** with an **integrated offline quick-setup guide**.

---

## Single-Button Controls (`PRG` · GPIO 0)

Universal **2-gesture contract** engineered to stay reliable even on flaky tactile switches:

| Gesture | Action |
| :---: | :--- |
| **`1x`** *(short press · instant `0 ms` response outside lists)* | Move / Next / Pause · Toggle QR (`Wi-Fi ↔ Portal` in AP · `IP ↔ .local` in STA) · Safe return (*Anti-abandon*) |
| **`L`** *(long press · `0.85 s`)* | Confirm / Open / Start · Cycle profile inline (*Settings & Web*) · Toggle task done/pending (*Tasks*) · Close Web Portal (`WEB_CONFIG`) · Confirm abandon or Bonsai replant |
| **`2x`** *(optional double click · `370 ms`, lists/menus only)* | Quick back shortcut — **never mandatory**, because every menu and list includes `← Volver` / `← Inicio` |

> **Hardware-tolerant button architecture (`src/core/button_fsm.h`):** unified **`5 ms` `esp_timer` FSM** (shared 1:1 with the simulator) featuring asymmetric debounce (**`45 ms`** press / **`70 ms`** release to bridge micro-dropouts), **`250 ms`** post-long cooldown, wake-bounce qualification, and **`10 s`** stuck-button protection.

---

## Native macOS Simulator

Requires `clang++` and `SDL2` (`brew install sdl2`).

```bash
make run        # Build and launch the 250x122 simulator (3x scale) + local web server
make test       # Run the C++ unit test suite
make test-asan  # Run tests with AddressSanitizer + UndefinedBehaviorSanitizer
```

| Shortcut | Action |
| :---: | :--- |
| **`Space`** / click **`PRG`** | Physical button (`1x`, optional `2x` in lists, hold `0.85 s`) + clickable gesture cards |
| **`W`** | Toggle Local Web Portal (`http://localhost:8080`) |
| **`N`** | Trigger NTP + Apple Calendar (`.ics`) sync |
| **`1` / `5` / `D` / `0`** | Fast-forward simulated clock `+1 min` / `+5 min` / `+1 day` / reset |
| **`S`** | Save exact `250 × 122` BMP screenshot to `data/screenshot.bmp` |

---

## Flashing to Heltec Wireless Paper

1. Copy `data/config.example.json` to `data/config.json` (or configure everything later from the secured AP portal `FocusPaper-Setup`).
2. Install [PlatformIO](https://platformio.org/) (`brew install platformio` or the VS Code extension).
3. Connect the board over USB-C *(if in deep sleep, hold `PRG` while plugging in USB-C)* and flash **both firmware and LittleFS filesystem**:

```bash
pio run -e heltec_wp_v12 -t upload
pio run -e heltec_wp_v12 -t uploadfs
```

> **Important:** Because LittleFS uses **`LittleFS.begin(false)`** (preventing silent formats and showing `ERROR MEMORIA` on mount failure) with atomic writes (`.tmp` + `flush` + `rename`), running **`pio run -e heltec_wp_v12 -t uploadfs` is mandatory on the first flash**. For hardware revision V1.1 boards, use `-e heltec_wp_v11`. The display dependency is pinned to `heltec-eink-modules@4.6.0`.

### Hardware Pinout (`src/config_pins.h`)

| Subsystem | Pins | Notes |
| :--- | :--- | :--- |
| **2.13" e-Paper (SPI)** | `MOSI=2`, `SCK=3`, `CS=4`, `DC=5`, `RST=6`, `BUSY=7` | `Vext=45` (active LOW), GPIO hold in deep sleep, `heltec-eink-modules@4.6.0` |
| **User Button** | `PRG=0` | Active LOW, `EXT0` deep-sleep wakeup, `5 ms` `esp_timer` FSM + `45/70 ms` asymmetric debounce |
| **Battery Sense** | `ADC_CTRL=19`, `BAT_ADC=20` | `ADC_CTRL` active LOW; sampled with Wi-Fi OFF + RTC `BatteryFilter` (`4.30 V` USB threshold; `ARDUINO_USB_CDC_ON_BOOT=0` frees GPIO19/20; serial logs run over UART0 CP2102) |

---

## Project Structure

```text
├── src/
│   ├── core/        # State machine, button_fsm.h, battery_filter.h, Pomodoro/Flowtime/Bonsai, LittleFS, JSON & .ics
│   ├── ui/          # 1-bit framebuffer (3,904 B), UI_LG / QUOTE_MD fonts, e-Ink renderer, 9×8 pixel art, QR
│   ├── web/         # PIN/CSRF-protected HTTP JSON API & embedded mobile-ready offline Web Portal
│   └── hal/         # Platform abstraction interface (IPlatformHAL)
├── platform/
│   ├── esp32s3_heltec/  # Heltec Wireless Paper driver, deep/light sleep, 5 ms esp_timer, captive AP & verified TLS
│   └── native_sim/      # macOS SDL2 simulator + hardened local HTTP server
├── data/            # Default LittleFS JSON configs, tasks, deadlines & quotes
├── docs/            # Google Apps Script bridge (doGet/doPost) & e-Paper UI screenshots
└── tests/           # Unit test suite (make test / make test-asan)
```
