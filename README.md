<div align="center">

# FocusPaper

**Minimalist, distraction-free e-Paper study & focus companion for Heltec Wireless Paper / Pala Reader**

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

**FocusPaper** turns a **Heltec Wireless Paper (ESP32-S3FN8)** / **Pala Reader** into a dedicated, phone-free study desk companion. Designed around a **single physical `PRG` button**, a crisp `250 × 122` 1-bit e-Paper display, and a **1500 mAh** battery with **~20 µA** deep sleep, it runs for months on a single charge — and ships with a **native C++/SDL2 simulator for macOS**.

## Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/home.png" alt="Home Screen" width="100%" /><br />
      <sub><b>Clock-Free Home</b> — Exam countdown, adaptive quote &amp; active task</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/menu.png" alt="Launcher Menu" width="100%" /><br />
      <sub><b>Launcher Menu</b> — Frequency-ordered modes &amp; quick actions</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/focus.png" alt="Pomodoro Focus" width="100%" /><br />
      <sub><b>Pomodoro Focus</b> — Geometric digits, progress bar &amp; active task</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/posture.png" alt="Posture & Jaw Alert" width="100%" /><br />
      <sub><b>Posture &amp; Jaw Check</b> — High-contrast silent alert every 5/10/15 min</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/bonsai.png" alt="Evolving Bonsai" width="100%" /><br />
      <sub><b>Evolving Pixel-Art Bonsai</b> — 5 stages, XP bar &amp; vitality hearts</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/challenge.png" alt="Mental Express Challenge" width="100%" /><br />
      <sub><b>Break-Only Mental Challenge</b> — 3-round quick math &amp; logic quiz</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/crate.png" alt="Mystery Crate Reward" width="100%" /><br />
      <sub><b>Mystery Crate</b> — 12 collectible pixel-art badges (Common / Rare / Epic)</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/stats.png" alt="7-Day Study Statistics" width="100%" /><br />
      <sub><b>Study Statistics</b> — 7-day bar chart, daily goal &amp; flexible streak</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/hibernate.png" alt="End-of-Day Hibernate" width="100%" /><br />
      <sub><b>End-of-Day Hibernate</b> — Frozen Bonsai summary &amp; ~20 µA deep sleep</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/web_qr.png" alt="Local Web Portal QR" width="100%" /><br />
      <sub><b>Offline Web Portal</b> — Scannable QR for tasks, quotes, CSV &amp; backup</sub>
    </td>
  </tr>
</table>

## Key Features

### Focus & Anti-Procrastination
- **Clock-free minimalist Home:** 3 clean zones showing your nearest exam/deadline, active task, and **adaptive quotes** (*tough reality-check* quotes when you are at `0` sessions today or broke your streak; *motivational* quotes once you get moving).
- **Three focus modes:**
  - **On-device configurable Pomodoro** (*Focus, Short Break, Long Break, Cycles, Profile*).
  - **5-Minute Quick Start** — breaks inertia with a 5-minute micro-block, then seamlessly extends into a full session or Flowtime.
  - **Flowtime Mode** — open count-up timer that automatically calculates a proportional `1/5` break.
- **Periodic posture & jaw relaxation alerts:** high-contrast inverted card with a silent full e-Paper refresh flash every `5 / 10 / 15` minutes (configurable in the Web Portal).
- **Anti-abandon friction screen:** asks for confirmation before quitting mid-session and logs abandonments (quitting costs Bonsai vitality).

### Break-Only Dopamine Loop
- **Evolving Pixel-Art Bonsai:** earn XP across 5 stages (*Seed → Sprout → Bonsai → Blossom → Zen Garden*).
- **Mental Express Challenge & Mystery Crate:** completing a focus block unlocks a 3-round mini-challenge (*Quick Math, Logic Sequence, Final Challenge*) and a Mystery Crate with **12 collectible pixel-art badges** (*Common, Rare, Epic*). Strictly playable during breaks so it never distracts you.

### Ultra-Low Power, Sync & Offline Portal
- **End-of-Day Hibernate (`Fin de jornada`) & Flexible Streak:** manually or after 2 hours idle, freezes a clean end-of-day summary and enters **indefinite deep sleep (~20 µA)** until `PRG` is pressed. Includes configurable rest-day grace (`0 / 1 / 2` days) so taking a day off doesn't wipe your streak.
- **Crisp 1-bit e-Ink typography:** proportional **Verdana 10 pt & 12 pt** bitmap fonts with native monochrome hinting and full UTF-8 Spanish/Latin support in an exact **3,904-byte** framebuffer.
- **Apple Calendar (`.ics` / `webcal://`) sync:** pulls upcoming exams and deadlines from an iCloud public calendar over HTTPS in ~4 s of Wi-Fi (nightly at 04:00 AM or on-demand with **`3x`**).
- **Local Web Portal with QR code:** embedded zero-dependency HTTP server to manage profiles, tasks, deadlines, quotes, CSV exports, and 1-click JSON backups.

---

## Single-Button Controls (`PRG` · GPIO 0)

Every screen follows the same universal one-button grammar:

| Gesture | Action |
| :---: | :--- |
| **`1x`** *(short press)* | Navigate / scroll / adjust value / pause |
| **`L`** *(long press · 0.75 s)* | Enter / confirm / start / mark task done |
| **`2x`** *(double click)* | **Always back / exit** (triggers anti-abandon during focus) |
| **`3x`** *(triple click)* | Sync **Apple Calendar (`.ics`)** from *Home* or *Deadlines* |

---

## Native macOS Simulator

Requires `clang++` and `SDL2` (`brew install sdl2`).

```bash
make run     # Build and launch the 250x122 simulator (3x scale) + local web server
make test    # Run the C++ unit test suite
```

| Shortcut | Action |
| :---: | :--- |
| **`Space`** / click **`PRG`** | Physical button (`1x`, `2x`, `3x`, hold `0.75 s`) + clickable gesture cards |
| **`W`** | Toggle Local Web Portal (`http://localhost:8080`) |
| **`N`** | Trigger NTP + Apple Calendar (`.ics`) sync |
| **`1` / `5` / `D` / `0`** | Fast-forward simulated clock `+1 min` / `+5 min` / `+1 day` / reset |
| **`S`** | Save exact `250 × 122` BMP screenshot to `data/screenshot.bmp` |

---

## Flashing to Heltec Wireless Paper / Pala Reader

1. Copy `data/config.example.json` to `data/config.json` (or configure everything later from the Local Web Portal in AP mode `FocusPaper-Setup`).
2. Install [PlatformIO](https://platformio.org/) (`brew install platformio` or the VS Code extension).
3. Connect the board over USB-C *(if in deep sleep, hold `PRG` while plugging in USB-C)* and flash firmware + LittleFS filesystem:

```bash
pio run -e heltec_wp_v12 -t upload
pio run -e heltec_wp_v12 -t uploadfs
```

> **Note:** For hardware revision V1.1 boards, use `-e heltec_wp_v11`.

### Hardware Pinout (`src/config_pins.h`)

| Subsystem | Pins | Notes |
| :--- | :--- | :--- |
| **2.13" e-Paper (SPI)** | `MOSI=2`, `SCK=3`, `CS=4`, `DC=5`, `RST=6`, `BUSY=7` | `Vext=45` (active LOW) |
| **User Button** | `PRG=0` | Active LOW, `EXT0` deep-sleep wakeup |
| **Battery Sense** | `ADC_CTRL=19`, `BAT_ADC=20` | `ADC_CTRL` active LOW; sampled only while Wi-Fi is OFF |

---

## Project Structure

```text
├── src/
│   ├── core/        # State machine, Pomodoro/Flowtime/Bonsai logic, storage, .ics parser
│   ├── ui/          # 1-bit framebuffer (3,904 B), e-Ink fonts, pixel art, QR generator
│   ├── web/         # Offline HTTP JSON API & embedded Web Portal UI
│   └── hal/         # Platform abstraction interface (IPlatformHAL)
├── platform/
│   ├── esp32s3_heltec/  # Heltec Wireless Paper / Pala Reader driver & deep sleep
│   └── native_sim/      # macOS SDL2 simulator + local HTTP server
├── data/            # Default LittleFS JSON configs, tasks, deadlines & quotes
└── tests/           # Unit test suite (make test)
```
