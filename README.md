# FocusPaper — Heltec Wireless Paper / Pala Reader (ESP32-S3 · 2.13" e-Paper)

**English** | [Español](README.es.md)

Minimalist, distraction-free study & focus companion for **Heltec Wireless Paper (ESP32-S3FN8)** / **Pala Reader** (`250 × 122`, **single physical `PRG` button**, **1500 mAh** battery with **~20 µA** deep sleep and months of autonomy) + **native C++/SDL2 simulator for macOS**.

## Key Features
* **Clock-free minimalist Home screen:** 3 clean zones focused exclusively on your upcoming exam/deadline, **active next task**, and **adaptive quotes** (tough reality-check quotes when you are at `0` sessions today or broke your streak; motivational/discipline quotes once you get moving).
* **End-of-day Hibernate (`Fin de jornada`) & Flexible Streak:** manually or after 2 hours idle, freezes a peaceful end-of-day Bonsai summary and enters **indefinite deep sleep (~20 µA)** until you press `PRG` (or wake once at 04:00 AM for calendar sync). Includes configurable rest-day grace (`0 / 1 / 2` days) so days off don't break your streak.
* **Crisp 1-bit e-Ink typography:** proportional **Verdana 10 pt & 12 pt** bitmap fonts rendered with native monochrome hinting (uniform 1-pixel strokes, true descenders, full UTF-8 Spanish/Latin support) in an exact **3,904-byte** 1-bit framebuffer.
* **Focus modes:**
  * **On-device configurable Pomodoro** (*Focus, Short Break, Long Break, Cycles, and Profile*).
  * **5-Minute Quick Start** (5-minute rule to break procrastination, seamlessly extending into a full block or Flowtime).
  * **Flowtime Mode** (free count-up timer with automatic proportional `1/5` break calculation).
  * **Periodic posture & jaw relaxation alerts** during focus sessions (high-contrast inverted card + silent full e-Paper refresh flash every `5 / 10 / 15` min, configurable in the Web Portal).
  * **Break-only dopamine loop (Evolving Pixel-Art Bonsai + Mental Express Challenge + Mystery Crate):** completing a focus block unlocks a 3-round mental mini-challenge (*Quick Math, Logic Sequence, Final Challenge*) and a Mystery Crate with **12 collectible pixel-art badges** (*Common, Rare, Epic*) that earn XP to evolve your Bonsai through 5 stages (*Seed → Sprout → Bonsai → Blossom → Zen Garden*). Only playable during breaks so it never distracts you.
  * **Anti-abandon friction screen** with daily/total abandonment tracking (abandoning reduces your Bonsai's vitality).
* **Apple Calendar (`.ics` / `webcal://`) sync:** fetches upcoming exams and deadlines from an iCloud public calendar over HTTPS in ~4 s of Wi-Fi (automatically at 04:00 AM or manually via **`3x`**).
* **Local Web Portal with scannable QR code:** offline embedded HTTP server with zero cloud or external dependencies to manage profiles, tasks, deadlines, quotes (*tough* vs *motivate* tone), CSV export, and 1-click JSON backup.

---

## Single-Button Controls (`PRG` · GPIO 0)

Universal rule across every screen:
* **`1x` (short press):** navigate / scroll / adjust value / pause.
* **`L` (long press · 0.75 s):** enter / confirm / start.
* **`2x` (double click):** **always back / exit**.
* **`3x` (triple click):** sync **Apple Calendar (`.ics`)** from *Deadlines* or *Home*.

---

## 1. Native macOS Simulator

Requirements: `clang++` and `SDL2` (`brew install sdl2`).

```bash
make run     # Build and launch the 250x122 simulator (3x scale) + local web server
make test    # Run the unit test suite
```

Simulator shortcuts:
* **`Space`** / click **`PRG`**: physical button (`1x`, `2x`, `3x`, hold `0.75 s`) + direct clickable gesture cards.
* **`W`**: toggle Local Web Portal (`http://localhost:8080`).
* **`N`**: trigger NTP + Apple Calendar (`.ics`) sync.
* **`1` / `5` / `D` / `0`**: fast-forward simulated clock `+1 min` / `+5 min` / `+1 day` / reset to real time.
* **`S`**: save exact `250 × 122` BMP screenshot to `data/screenshot.bmp`.

---

## 2. Flashing to Heltec Wireless Paper / Pala Reader

1. Copy `data/config.example.json` to `data/config.json` (or configure everything from the Local Web Portal in AP mode `FocusPaper-Setup`).
2. Install [PlatformIO](https://platformio.org/) (`brew install platformio` or VS Code extension).
3. Connect the board over USB-C (if in deep sleep, hold `PRG` while plugging in USB-C) and flash:

```bash
pio run -e heltec_wp_v12 -t upload
pio run -e heltec_wp_v12 -t uploadfs
```
*(If your board is hardware revision V1.1, use `-e heltec_wp_v11`.)*

### Hardware Pinout (`src/config_pins.h`)
* **2.13" e-Paper (SPI):** `MOSI=2`, `SCK=3`, `CS=4`, `DC=5`, `RST=6`, `BUSY=7`, `Vext=45` (active LOW)
* **User button:** `PRG=0` (active LOW, `EXT0` deep-sleep wakeup)
* **Battery sense:** `ADC_CTRL=19` (active LOW), `BAT_ADC=20` (ADC2, sampled only while Wi-Fi is OFF)
