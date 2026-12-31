<div align="center">

# FocusPaper

**Compañero minimalista de estudio y concentración en e-Paper para Heltec Wireless Paper (ESP32-S3)**

[![ESP32-S3](https://img.shields.io/badge/MCU-ESP32--S3FN8-E7352C?style=flat-square&logo=espressif&logoColor=white)](https://heltec.org/project/wireless-paper/)
[![Display](https://img.shields.io/badge/Pantalla-2.13%22_e--Paper_(250%C3%97122)-181818?style=flat-square)](#capturas-de-pantalla)
[![Deep Sleep](https://img.shields.io/badge/Deep_Sleep-~20_%C2%B5A-2E7D32?style=flat-square)](#características-principales)
[![Simulator](https://img.shields.io/badge/macOS-Simulador_SDL2-0A84FF?style=flat-square&logo=apple&logoColor=white)](#simulador-nativo-en-macos)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)](Makefile)

[English](README.md) · **Español**

<br />

<img src="docs/images/hero-showcase.png" alt="FocusPaper — Capturas de la interfaz e-Paper" width="100%" />

</div>

---

**FocusPaper** convierte una placa **Heltec Wireless Paper (ESP32-S3FN8)** en un compañero de escritorio dedicado al estudio sin distracciones ni móvil. Diseñado alrededor de **un solo botón físico `PRG`** con contrato universal de 2 gestos a prueba de rebotes, pantalla e-Paper de `250 × 122` en 1-bit de alta legibilidad y batería de **1500 mAh** con *deep sleep* de **~20 µA** (meses de autonomía), incluye además un **simulador nativo en C++/SDL2 para macOS**.

## Capturas de pantalla

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/home.png" alt="Pantalla de Inicio" width="100%" /><br />
      <sub><b>Inicio orientado a estudiar</b> — Tarea activa en <code>UI_LG</code>, frase en <code>QUOTE_MD</code> gruesa y pie <code>[1x] Menú | [L] Empezar 25m</code></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/menu.png" alt="Menú de 2 niveles" width="100%" /><br />
      <sub><b>Menú de 2 niveles</b> — <code>← Inicio</code> / <code>← Volver</code>, filas de 20 px y bloque selector negro <code>[&gt;]</code></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/focus.png" alt="Enfoque Pomodoro" width="100%" /><br />
      <sub><b>Enfoque Pomodoro</b> — Dígitos grandes, tarea en <code>UI_LG</code> y dock limpio <code>[1x] Pausar</code></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/posture.png" alt="Aviso de postura y mandíbula" width="100%" /><br />
      <sub><b>Aviso de postura invertido</b> — Tarjeta en <code>UI_LG</code> de alta visibilidad a distancia de escritorio</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/paused.png" alt="Pausa unificada en Pomodoro y Flowtime" width="100%" /><br />
      <sub><b>Pausa unificada</b> — Pomodoro y Flowtime: <code>[Reanudar]</code>, <code>[Hecha]</code>, <code>[Salir]</code>, con 60 s de gracia sin penalización</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/stats.png" alt="Estadísticas y Bonsái integrados" width="100%" /><br />
      <sub><b>Estadísticas + Bonsái integrados</b> — Gráfica 7 días, meta diaria, Bonsái pasivo, corazones <code>9×8</code> y replante confirmado a <code>700 XP</code></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/hibernate.png" alt="Fin de jornada" width="100%" /><br />
      <sub><b>Fin de jornada</b> — Resumen congelado, cuenta atrás sin recortes, <i>Mañana:</i> y deep sleep <code>~20 µA</code></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/web_qr.png" alt="Portal Web Local con QR y PIN" width="100%" /><br />
      <sub><b>Portal Web Local</b> — QR optimizado a escala <code>3x</code>, PIN de sesión de 6 caracteres en STA / doble QR en AP</sub>
    </td>
  </tr>
</table>

## Características principales

### Enfoque, menú sin trampas y pausa unificada
- **Inicio orientado a estudiar (sin reloj):** muestra tu próximo examen/entrega, la **tarea activa** destacada en `UI_LG` (con prefijo `[SUBJ]` opcional y progreso `2/4p`), **frases inteligentes aleatorias** en `QUOTE_MD` gruesa (*presión* cuando llevas `0` sesiones hoy; *motivación* al arrancar, sin repetir seguidas) y pie directo `[1x] Menú | [L] Empezar 25m`. Desde *Inicio* o *Fin de jornada*, **`L`** lanza Pomodoro directamente en 1 gesto.
- **Menú de 2 niveles sin trampas:**
  - *Principal (7 filas):* **Warmup 5m**, **Flowtime**, **Tareas** (con `▶ Estudiar` y `← Volver`), **Entregas** (`← Volver`), **Fin de jornada**, **Ajustes y Web >** y **← Inicio**.
  - *Ajustes y Web (5 filas):* **Perfil: \<Nombre\>** (cambio en línea con `L`), **Sincronizar ahora**, **Estadísticas** (con Bonsái integrado y replante confirmado en 2 pasos a `700 XP`), **Portal Web** (con pantalla previa `CONECTANDO WI-FI...`) y **← Volver**.
- **Tres modos de enfoque y pausa unificada:**
  - **Pomodoro** (perfiles seleccionables en línea en *Ajustes y Web* y editables desde el Portal Web), **Warmup 5m** (rompe la inercia y extiende al resto del Pomodoro o a Flowtime sin duplicar sesiones) y **Flowtime** (cronómetro ascendente con descanso proporcional `1/5`).
  - **Pausa idéntica en Pomodoro y Flowtime:** dock de 3 acciones **`[Reanudar]`**, **`[Hecha]`** (completa la tarea activa y salta a la siguiente pendiente) y **`[Salir]`** (`Desc. Xm` en Flowtime ≥ 5 min), con **60 s de gracia sin penalización** en Pomodoro y **5 min** en Flowtime antes de pedir confirmación anti-abandono (`¿ABANDONAR BLOQUE?`).
- **Descansos tranquilos y Bonsái pasivo integrado:**
  - **Descansos sin distracciones:** temporizador grande junto a **consejos tranquilos rotativos en línea** (vista 20-20-20, hombros/mandíbula, agua/espalda, respiración 4-4) y dock claro **`[Saltar] · [Inicio]`**.
  - **Bonsái 100% pasivo en *Estadísticas*:** crece junto a la gráfica de 7 días y tu meta diaria a través de 5 fases (*Semilla → Brote → Bonsái → Floración → Jardín Zen*) con corazones de vitalidad **`9×8`** (`0..3`). Al alcanzar **`700 XP`**, ofrece un **replante confirmado en 2 pasos** para rotar especie (**Pino → Cerezo → Arce**).
- **Postura visible a 50 cm y alerta de fin de bloque:** tarjeta de postura/mandíbula **invertida en `UI_LG`** cada `5 / 10 / 15` min para verse de reojo a distancia de escritorio, más **alerta visual de fin de bloque** (inversión parcial rápida + refresco completo nítido).

### Interfaz legible en 2.13", sincronización y energía endurecidos
- **Tipografía y refresco optimizados para e-Ink (250×122):** nueva fuente **`UI_LG`** (`11 px` / `2.13 mm`, trazos de `2 px`) + **`QUOTE_MD`** gruesa sobre un framebuffer de **3.904 bytes** con soporte UTF-8 para español; filas seleccionables de **20 px** con **bloque negro `[>]` de 10 px**; refresco completo automático al rotar citas (cada 30 min) y cada `8` parciales (`FULL_REFRESH_EVERY_N_PARTIALS = 8`); indicador **`ERROR MEMORIA`** en la barra superior si falla LittleFS (sin formateo silencioso).
- **Fin de jornada, energía y telemetría de batería:** hibernación manual o automática con resumen congelado, cuenta atrás de entrega sin recortes y **`Mañana: ...`** antes de entrar en ***deep sleep* (~20 µA)**; sesiones activas y menús en **Light Sleep (~1 mA)** con caída a *deep sleep* tras 5 min en pausa. **`BatteryFilter`** persistente en RTC (inmune a caídas transitorias y con recuperación ascendente), umbral USB **`4.30 V`** y dependencia fijada **`heltec-eink-modules@4.6.0`**.
- **Sync desacoplada y NTP cada 24 h:** Apple Calendar (`.ics` / `webcal://`, tope UTF-8 seguro de **120 B** por título para LittleFS, filtro por palabras clave, expansión `RRULE:FREQ=WEEKLY` y conversión UTC → CET/CEST) y Google Tasks (puente `docs/google_tasks_apps_script.js` con hasta **30 tareas**, **`doGet`/`doPost`** y preservación de tareas completadas y pomodoros) se ejecutan **completamente desacoplados con liberación intermedia de TLS**, junto con **resincronización NTP periódica cada 24 h** en RTC y auto-sync diurno (`08:00–22:59`).

### Portal Web Local móvil y seguridad
- **PIN de sesión en STA y AP protegido:** en modo **STA** muestra un **PIN aleatorio de 6 caracteres** en pantalla que protege `/api/*` y `/api/ota` con validación en tiempo constante, con cierre diferido del portal tras enviar HTTP 200; en modo **AP** (`FocusPaper-Setup`) genera clave WPA2 aleatoria con portal cautivo DNS y **doble QR** (`Wi-Fi ↔ Portal`, escala **`3x`** con zona de silencio ISO; en STA alterna `IP ↔ .local`). Mantiene protección CSRF (`X-FocusPaper: 1` o JSON mismo origen), secretos redactados, cabeceras de seguridad (`CSP`, `nosniff`, `DENY`, `no-store`) y límite de payload (`413`).
- **Pensado para móvil y trabajo offline:** protección **`isDirty`** en `visibilitychange`, **keepalive automático cada 45 s**, **auto-guardado** antes de lanzar sesiones, botón **`Cerrar Portal`**, edición *inline* + reordenado **`↑`/`↓`** + **`Fijar activa`** en tareas, fechas **`DD/MM/YYYY`**, gráfica completa de **7 días** con resumen por asignatura, exportación CSV (BOM UTF-8 con neutralización de fórmulas) y backup/restauración JSON, **desglose por subsistema en Sync** (`NTP / Calendario / Tasks`), actualización **OTA** desde el navegador (`POST /api/ota`) y pestaña **`Dispositivo`** organizada en **3 tarjetas** con **guía rápida offline integrada**.

---

## Controles de 1 solo botón (`PRG` · GPIO 0)

Contrato universal de **2 gestos** pensado para botones físicos táctiles exigentes:

| Gesto | Acción |
| :---: | :--- |
| **`1x`** *(un pulso · respuesta instantánea `0 ms` fuera de listas)* | Mover / Siguiente / Pausar · Alternar QR (`Wi-Fi ↔ Portal` en AP · `IP ↔ .local` en STA) · Volver seguro (*Anti-abandono*) |
| **`L`** *(pulso largo · `0.85 s`)* | Confirmar / Abrir / Empezar · Cambiar perfil en línea (*Ajustes y Web*) · Marcar tarea hecha/pendiente (*Tareas*) · Cerrar Portal Web (`WEB_CONFIG`) · Confirmar abandono o replante de Bonsái |
| **`2x`** *(doble clic opcional · `370 ms`, solo en listas/menús)* | Atajo rápido para volver atrás — **nunca obligatorio**, porque todos los menús y listas incluyen `← Volver` / `← Inicio` |

> **Arquitectura tolerante a rebotes (`src/core/button_fsm.h`):** FSM unificada en **`esp_timer` de `5 ms`** (compartida 1:1 con el simulador) con *debounce* asimétrico (**`45 ms`** al pulsar / **`70 ms`** al soltar para puentear micro-cortes), enfriamiento de **`250 ms`** tras pulso largo, cualificación de rebotes al despertar y protección de **`10 s`** contra botón atascado.

---

## Simulador nativo en macOS

Requisitos: `clang++` y `SDL2` (`brew install sdl2`).

```bash
make run        # Compila y lanza el simulador 250x122 (escala 3x) + servidor web local
make test       # Ejecuta la suite de tests unitarios
make test-asan  # Ejecuta los tests con AddressSanitizer + UndefinedBehaviorSanitizer
```

| Atajo | Acción |
| :---: | :--- |
| **`Espacio`** / clic en **`PRG`** | Botón físico (`1x`, `2x` opcional en listas, mantener `0.85 s`) + tarjetas clicables |
| **`W`** | Abrir/cerrar Portal Web Local (`http://localhost:8080`) |
| **`N`** | Probar sincronización NTP + Apple Calendar (`.ics`) |
| **`1` / `5` / `D` / `0`** | Adelantar reloj `+1 min` / `+5 min` / `+1 día` / volver a fecha real |
| **`S`** | Guardar captura exacta `250 × 122` en `data/screenshot.bmp` |

---

## Flashear en Heltec Wireless Paper

1. Copia `data/config.example.json` a `data/config.json` (o configúralo después desde el AP protegido `FocusPaper-Setup`).
2. Instala [PlatformIO](https://platformio.org/) (`brew install platformio` o extensión de VS Code).
3. Conecta la placa por USB-C *(si está en deep sleep, mantén pulsado `PRG` al conectar)* y flashea **firmware y sistema de archivos LittleFS**:

```bash
pio run -e heltec_wp_v12 -t upload
pio run -e heltec_wp_v12 -t uploadfs
```

> **Importante:** Al usar **`LittleFS.begin(false)`** (evita formateos silenciosos y muestra `ERROR MEMORIA` si falla el montaje) con escritura atómica (`.tmp` + `flush` + `rename`), ejecutar **`pio run -e heltec_wp_v12 -t uploadfs` es obligatorio en el primer flasheo**. Para placas revisión V1.1, usa `-e heltec_wp_v11`. La librería de pantalla está fijada en `heltec-eink-modules@4.6.0`.

### Pinout de hardware (`src/config_pins.h`)

| Subsistema | Pines | Notas |
| :--- | :--- | :--- |
| **e-Paper 2.13" (SPI)** | `MOSI=2`, `SCK=3`, `CS=4`, `DC=5`, `RST=6`, `BUSY=7` | `Vext=45` (activo en LOW), `gpio_hold` en *deep sleep*, `heltec-eink-modules@4.6.0` |
| **Botón único** | `PRG=0` | Activo en LOW, wakeup `EXT0`, FSM en `esp_timer` de `5 ms` + *debounce* asimétrico `45/70 ms` |
| **Batería** | `ADC_CTRL=19`, `BAT_ADC=20` | `ADC_CTRL` activo en LOW; leído con Wi-Fi apagado + `BatteryFilter` en RTC (umbral USB `4.30 V`; `ARDUINO_USB_CDC_ON_BOOT=0` libera GPIO19/20; logs por UART0 CP2102) |

---

## Estructura del proyecto

```text
├── src/
│   ├── core/        # Máquina de estados, button_fsm.h, battery_filter.h, Pomodoro/Flowtime/Bonsái, LittleFS, JSON y .ics
│   ├── ui/          # Framebuffer 1-bit (3.904 B), fuentes UI_LG / QUOTE_MD, render e-Ink, pixel art 9×8, QR
│   ├── web/         # API HTTP JSON con PIN/CSRF y Portal Web móvil offline embebido
│   └── hal/         # Interfaz de abstracción de plataforma (IPlatformHAL)
├── platform/
│   ├── esp32s3_heltec/  # Driver Heltec Wireless Paper, deep/light sleep, esp_timer 5 ms, AP cautivo y TLS verificado
│   └── native_sim/      # Simulador nativo macOS SDL2 + servidor HTTP local endurecido
├── data/            # Configuración por defecto, tareas, entregas y frases (LittleFS)
├── docs/            # Puente Google Apps Script (doGet/doPost) y capturas de la interfaz e-Paper
└── tests/           # Suite de tests unitarios (make test / make test-asan)
```
