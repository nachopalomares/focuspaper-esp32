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

**FocusPaper** turns a **Heltec Wireless Paper (ESP32-S3FN8)** into a dedicated, phone-free study desk companion. Designed around a **single physical `PRG` button**, a crisp `250 × 122` 1-bit *paper-first* e-Paper display, and a **1500 mAh** battery with **~20 µA** deep sleep, it runs for months on a single charge — and ships with a **native C++/SDL2 simulator for macOS**.

## Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/home.png" alt="Home Screen" width="100%" /><br />
      <sub><b>Clock-Free Home</b> — Exam countdown, adaptive quote &amp; active task</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/menu.png" alt="Two-Level Launcher Menu" width="100%" /><br />
      <sub><b>2-Level Menu</b> — 5 frequent modes + <i>More options</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/focus.png" alt="Pomodoro Focus" width="100%" /><br />
      <sub><b>Pomodoro Focus</b> — Geometric digits, progress bar &amp; <code>[SUBJ]</code> task</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/posture.png" alt="Posture & Jaw Alert" width="100%" /><br />
      <sub><b>Posture &amp; Jaw Check</b> — Paper-first alert every 5/10/15 min</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/bonsai.png" alt="Passive Seasonal Bonsai" width="100%" /><br />
      <sub><b>Passive Seasonal Bonsai</b> — 5 stages, vitality &amp; Pine/Cherry/Maple species</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/stats.png" alt="7-Day Study Statistics" width="100%" /><br />
      <sub><b>Study Statistics</b> — 7-day chart, daily goal &amp; Bonsai status</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/hibernate.png" alt="End-of-Day Hibernate" width="100%" /><br />
      <sub><b>End-of-Day Hibernate</b> — Frozen summary, <i>Tomorrow</i> task &amp; ~20 µA sleep</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/web_qr.png" alt="Local Web Portal Dual QR" width="100%" /><br />
      <sub><b>Offline Web Portal</b> — Dual QR (Wi-Fi / Portal) for config, CSV &amp; backup</sub>
    </td>
  </tr>
</table>

## Key Features

### Focus & Anti-Procrastination
- **Clock-free minimalist Home:** 3 clean zones showing your nearest exam/deadline, active task (with optional `[SUBJ]` prefix and `2/4p` progress), and **adaptive random quotes** (*tough reality-check* quotes at `0` sessions today; *motivational* quotes once you start — never repeating back-to-back).
- **2-level launcher menu:**
  - *Primary:* **Pomodoro**, **Warmup 5m**, **Flowtime**, **Tasks**, **End of Day**, and **More options**.
  - *More options:* **Deadlines**, **Bonsai**, **Stats**, **Edit Pomodoro**, and **Web Portal**.
- **Three focus modes:**
  - **On-device configurable Pomodoro** (*Focus, Short Break, Long Break, Cycles, Profile*).
  - **5-Minute Quick Start** — breaks inertia with a 5-minute micro-block, then seamlessly extends into the remaining Pomodoro or Flowtime without double-counting sessions.
  - **Flowtime Mode** — open count-up timer that automatically calculates a proportional `1/5` break.
- **Tasks with subjects & on-device toggle:** tag tasks with a short subject code (`[SUBJ]`, up to 8 UTF-8 chars) and Pomodoro goal (`0..20`), and mark them done/undone directly on the board (`L` in *Tasks*).
- **Silent posture & end-of-block visual alerts:** crisp paper-first posture/jaw reminder every `5 / 10 / 15` min, plus a brief **double invert flash** when focus or break blocks finish.
- **Anti-abandon friction screen:** protects Pomodoro sessions (and Flowtime ≥ 5 min); `1x` or `2x` safely returns to studying, and only `L` confirms abandoning (costs Bonsai vitality).

### Calm Breaks & Passive Bonsai
- **Passive seasonal Bonsai:** grows quietly in the background from your completed sessions and streak — **zero mini-games or distractions**. Progresses through 5 stages (*Seed → Sprout → Bonsai → Blossom → Zen Garden*) with vitality hearts (`0..3`). At **`700 XP`**, press **`L`** in the Bonsai view to plant a new tree in your greenhouse and rotate species (**Pine → Cherry → Maple**).
- **Calm breaks with Zen Break (`Pausa Zen`):** breaks pair the countdown with a calm quote. Press **`1x`** to walk through a 3-step recovery card (**4-4-4 Breathing → 20-20-20 Vision → Neck & Jaw**), or **`L`** to skip straight to the next focus block.

### Paper-First e-Ink Design & Power
- **Native 1-bit *paper-first* UI:** selections use a white background, **double border + 4 px left bar**, and crisp black `UI_BOLD` text (minimizing ghosting and eliminating white-on-black ink bleed). All inverted labels enforce `UI_BOLD` over a **3,904-byte** framebuffer with proportional Spanish/Latin UTF-8 bitmap fonts.
- **End-of-Day Hibernate (`Fin de jornada`) & Flexible Streak:** triggers manually or after idle timeout (persisted across deep sleep in RTC RAM), displaying a frozen Bonsai summary, next exam/deadline, and **`Tomorrow:`** first pending task before entering **indefinite deep sleep (~20 µA)**. Includes configurable grace days (`0 / 1 / 2`).
- **Apple Calendar (`.ics` / `webcal://`) & bidirectional Google Tasks sync:** streams upcoming events and tasks over **verified TLS (`esp_crt_bundle_attach`)** with **keyword filtering** (`ical_filter_keywords`), **`RRULE:FREQ=WEEKLY`** expansion (`INTERVAL`, `BYDAY`, `UNTIL`, `COUNT`), UTC → CET/CEST conversion, configurable **daytime auto-sync** (`08:00–22:59`), and Google Tasks bridged via a free Google Apps Script (`docs/google_tasks_apps_script.js`) that maps list names or `[SUBJ]` prefixes and marks tasks completed back in Google when checked off on the board.
- **Instant-response Light Sleep & Browser Web OTA:** active Pomodoro/Flowtime sessions and menus use **Light Sleep (~1 mA)** for zero-lag `PRG` button response (falling back to deep sleep after 5 min idle on paused screens), while `IDLE`/`HIBERNATE` remain in **~20 µA deep sleep**. Update firmware wirelessly from the Local Web Portal (`POST /api/ota`, preserving LittleFS).

### Local Web Portal & Security
- **Secured AP provisioning (`FocusPaper-Setup`):** generates a random **WPA2 password** shown on-screen with a **captive DNS portal** and **dual QR codes** (press **`1x`** to toggle between **Wi-Fi QR** and **Portal QR**).
- **Hardened offline HTTP API:** redacted secrets in `GET /api/state` (`wifi_password_set`, masked `ical_url`), CSRF protection (`X-FocusPaper: 1` or same-origin JSON check), security headers (`CSP`, `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, `Cache-Control: no-store`), strict length/range/JSON validation, and payload size limits (`413`).
- **Subject analytics, CSV & JSON backup/restore:** manage profiles, tasks (with subject & target), deadlines, quotes, and `.ics` keyword filters; inspect the **subject summary table**; export **UTF-8 BOM CSV** (with formula-injection neutralization); and export/restore validated **JSON backups** (`POST /api/backup`, preserving secrets when omitted).

---

## Single-Button Controls (`PRG` · GPIO 0)

| Gesture | Action |
| :---: | :--- |
| **`1x`** *(short press)* | Navigate / scroll / cycle value · Pause / Resume (*Focus/Flowtime*) · Open **Zen Break** (*Break*) · Toggle **Wi-Fi ↔ Portal QR** (*AP Web Portal*) · Safe return (*Confirm Abandon*) |
| **`L`** *(long press · 0.75 s)* | Enter / confirm / start · **Toggle task done** (*Tasks*) · Skip break (*Break*) · Confirm abandon (*Confirm Abandon*) · Replant Bonsai at `700 XP` (*Bonsai*) |
| **`2x`** *(double click)* | **Back / exit** (*More → Primary → Home*) · Anti-abandon prompt (*Focus / Flowtime ≥ 5 m*) · Safe return (*Confirm Abandon*) |
| **`3x`** *(triple click)* | Sync **Apple Calendar (`.ics`) & Google Tasks** with animated progress from *Home*, *Tasks*, *Deadlines*, or *End of Day* |
| **`4x`** *(quad click)* | Open **Local Web Portal (Wi-Fi)** directly from *Menu* |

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
| **`Space`** / click **`PRG`** | Physical button (`1x`, `2x`, `3x`, hold `0.75 s`) + clickable gesture cards |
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

> **Important:** Because LittleFS uses **`LittleFS.begin(false)`** (to prevent silent formatting on transient glitches) and atomic writes (`.tmp` + `flush` + `rename`), running **`pio run -e heltec_wp_v12 -t uploadfs` is mandatory on the first flash**. For hardware revision V1.1 boards, use `-e heltec_wp_v11`.

### Hardware Pinout (`src/config_pins.h`)

| Subsystem | Pins | Notes |
| :--- | :--- | :--- |
| **2.13" e-Paper (SPI)** | `MOSI=2`, `SCK=3`, `CS=4`, `DC=5`, `RST=6`, `BUSY=7` | `Vext=45` (active LOW), GPIO hold in deep sleep |
| **User Button** | `PRG=0` | Active LOW, `EXT0` deep-sleep wakeup, 25 ms debounce + ISR tap buffer |
| **Battery Sense** | `ADC_CTRL=19`, `BAT_ADC=20` | `ADC_CTRL` active LOW; sampled with Wi-Fi OFF + monotonic RTC filter (`ARDUINO_USB_CDC_ON_BOOT=0` frees GPIO19/20; serial logs run over UART0 CP2102) |

---

## Project Structure

```text
├── src/
│   ├── core/        # State machine, Pomodoro/Flowtime/Bonsai, LittleFS storage, JSON & .ics parser
│   ├── ui/          # 1-bit framebuffer (3,904 B), paper-first renderer, e-Ink fonts, pixel art, QR
│   ├── web/         # Hardened HTTP JSON API & embedded offline Web Portal UI
│   └── hal/         # Platform abstraction interface (IPlatformHAL)
├── platform/
│   ├── esp32s3_heltec/  # Heltec Wireless Paper driver, deep sleep, captive AP & verified TLS
│   └── native_sim/      # macOS SDL2 simulator + hardened local HTTP server
├── data/            # Default LittleFS JSON configs, tasks, deadlines & quotes
├── docs/            # Google Apps Script bridge & e-Paper UI screenshots
└── tests/           # Unit test suite (make test / make test-asan)
```
