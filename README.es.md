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

**FocusPaper** convierte una placa **Heltec Wireless Paper (ESP32-S3FN8)** en un compañero de escritorio dedicado al estudio sin distracciones ni móvil. Diseñado para controlarse con **un solo botón físico `PRG`**, pantalla e-Paper de `250 × 122` en 1-bit *paper-first* y batería de **1500 mAh** con *deep sleep* de **~20 µA** (meses de autonomía), incluye además un **simulador nativo en C++/SDL2 para macOS**.

## Capturas de pantalla

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/home.png" alt="Pantalla de Inicio" width="100%" /><br />
      <sub><b>Inicio sin reloj</b> — Próximo examen, frase inteligente y tarea activa</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/menu.png" alt="Menú de 2 niveles" width="100%" /><br />
      <sub><b>Menú de 2 niveles</b> — 5 acciones frecuentes + <i>Más opciones</i></sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/focus.png" alt="Enfoque Pomodoro" width="100%" /><br />
      <sub><b>Enfoque Pomodoro</b> — Dígitos geométricos, progreso y tarea <code>[SUBJ]</code></sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/posture.png" alt="Aviso de postura y mandíbula" width="100%" /><br />
      <sub><b>Aviso de postura y mandíbula</b> — Tarjeta <i>paper-first</i> cada 5/10/15 min</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/bonsai.png" alt="Bonsái pasivo por temporadas" width="100%" /><br />
      <sub><b>Bonsái pasivo por temporadas</b> — 5 fases, vitalidad y Pino/Cerezo/Arce</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/stats.png" alt="Estadísticas de estudio" width="100%" /><br />
      <sub><b>Estadísticas</b> — Gráfica de 7 días, meta diaria y estado del Bonsái</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/hibernate.png" alt="Fin de jornada" width="100%" /><br />
      <sub><b>Fin de jornada</b> — Resumen congelado, <i>Mañana:</i> y deep sleep (~20 µA)</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/web_qr.png" alt="Portal Web Local doble QR" width="100%" /><br />
      <sub><b>Portal Web Local</b> — Doble QR (Wi-Fi / Portal) para ajustes, CSV y backup</sub>
    </td>
  </tr>
</table>

## Características principales

### Enfoque y anti-procrastinación
- **Inicio minimalista sin reloj:** 3 zonas limpias centradas en tu próximo examen/entrega, tu **tarea activa** (con prefijo `[SUBJ]` opcional y progreso `2/4p`) y **frases inteligentes aleatorias** (frases de *presión* cuando llevas `0` sesiones hoy; frases de *motivación* en cuanto arrancas, sin repetir dos veces seguidas).
- **Menú de 2 niveles:**
  - *Principal:* **Pomodoro**, **Warmup 5m**, **Flowtime**, **Tareas**, **Fin de jornada** y **Más opciones**.
  - *Más opciones:* **Entregas**, **Bonsái**, **Estadísticas**, **Ajustar Pomodoro** y **Portal Web**.
- **Tres modos de enfoque:**
  - **Pomodoro configurable en el propio dispositivo** (*Enfoque, Descanso corto, Descanso largo, Ciclos y Perfil*).
  - **Arranque rápido 5 min** — rompe la pereza con un micro-bloque de 5 min y se extiende al resto del Pomodoro o a Flowtime sin duplicar sesiones.
  - **Modo Flowtime** — cronómetro libre hacia arriba con cálculo automático de descanso proporcional `1/5`.
- **Tareas con asignatura y toggle en placa:** etiqueta cada tarea con su asignatura (`[SUBJ]`, hasta 8 caracteres UTF-8) y meta de pomodoros (`0..20`), y márcala hecha/pendiente directamente con **`L`** en *Tareas*.
- **Avisos de postura y alerta visual de fin de bloque:** tarjeta silenciosa de postura/mandíbula cada `5 / 10 / 15` min, más un **doble flash invertido breve** al completar foco o descanso.
- **Pantalla anti-abandono (`¿TE RINDES YA?`):** protege tus bloques Pomodoro (y Flowtime ≥ 5 min); `1x` o `2x` vuelven de forma segura a estudiar, y solo **`L`** confirma abandonar (resta vitalidad al Bonsái).

### Descansos tranquilos y Bonsái pasivo
- **Bonsái 100% pasivo por temporadas:** crece en silencio con tus sesiones y racha, **sin minijuegos ni distracciones**. Recorre 5 fases (*Semilla → Brote → Bonsái → Floración → Jardín Zen*) con corazones de vitalidad (`0..3`). Al alcanzar **`700 XP`**, pulsa **`L`** en la vista del Bonsái para replantar un nuevo árbol en tu invernadero y rotar especie (**Pino → Cerezo → Arce**).
- **Descansos con *Pausa Zen*:** cada descanso muestra el temporizador junto a una frase tranquila. Pulsa **`1x`** para abrir la **Pausa Zen** guiada en 3 pasos (**Respiración 4-4-4 → Vista 20-20-20 → Cuello y mandíbula**), o **`L`** para saltar el descanso.

### Interfaz *paper-first* para e-Ink y ultrabajo consumo
- **Diseño nativo 1-bit *paper-first*:** selección con **fondo blanco, doble borde y barra lateral negra de 4 px** más texto `UI_BOLD` negro (mínimo *ghosting* y cero *ink bleed*). Todo texto blanco sobre negro usa `UI_BOLD` en un framebuffer de **3.904 bytes** con fuentes proporcionales UTF-8 para español.
- **Modo *Fin de jornada* (hibernación real) y racha flexible:** manual o automático tras el tiempo de inactividad (persistido en RTC durante *deep sleep*); muestra un resumen congelado con tu Bonsái, próxima entrega y la línea **`Mañana: ...`** (primera tarea pendiente) antes de entrar en ***deep sleep* indefinido (~20 µA)**. Incluye margen de días libres (`0 / 1 / 2`).
- **Sincronización con Apple Calendar (`.ics` / `webcal://`) y Google Tasks bidireccional:** descarga eventos y tareas en streaming sobre **TLS verificado (`esp_crt_bundle_attach`)** con **filtro por palabras clave** (`ical_filter_keywords`), expansión **`RRULE:FREQ=WEEKLY`** (`INTERVAL`, `BYDAY`, `UNTIL`, `COUNT`), conversión UTC → CET/CEST, **auto-sync diurno** configurable (`08:00–22:59`) y Google Tasks mediante un puente gratuito en Google Apps Script (`docs/google_tasks_apps_script.js`) que mapea listas/prefijos `[SUBJ]` y marca como completadas en Google las tareas que tachas en la placa.
- **Light Sleep instantáneo y OTA desde el navegador:** las sesiones activas y menús usan **Light Sleep (~1 mA)** para respuesta instantánea del botón `PRG` (con caída a deep sleep tras 5 min en pausa), mientras `IDLE`/`HIBERNATE` siguen en ***deep sleep* (~20 µA)**. Además puedes actualizar el firmware por Wi-Fi desde el Portal Web (`POST /api/ota`, conservando LittleFS).

### Portal Web Local y seguridad
- **AP `FocusPaper-Setup` protegido:** genera una **clave WPA2 aleatoria** visible en pantalla, **portal cautivo DNS** y **doble QR** (pulsa **`1x`** para alternar entre **QR Wi-Fi** y **QR Portal**).
- **API HTTP offline endurecida:** secretos redactados en `GET /api/state` (`wifi_password_set`, `ical_url` enmascarada), protección CSRF (`X-FocusPaper: 1` o verificación JSON mismo origen), cabeceras de seguridad (`CSP`, `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, `Cache-Control: no-store`), validación estricta de longitudes/rangos/JSON y límite de tamaño (`413`).
- **Resumen por asignatura, CSV y backup JSON:** gestiona perfiles, tareas (`[SUBJ]` y meta), entregas, frases y filtro `.ics`; consulta la **tabla resumen por asignatura**; exporta **CSV con BOM UTF-8** (con neutralización de fórmulas CWE-1236) y exporta/restaura **backups JSON validados** (`POST /api/backup` sin sobrescribir claves si se omiten).

---

## Controles de 1 solo botón (`PRG` · GPIO 0)

| Gesto | Acción |
| :---: | :--- |
| **`1x`** *(un pulso)* | Navegar / cambiar valor · Pausar / Reanudar (*Foco/Flowtime*) · Abrir **Pausa Zen** (*Descanso*) · Alternar **QR Wi-Fi ↔ Portal** (*Portal Web AP*) · Volver seguro (*Anti-abandono*) |
| **`L`** *(pulso largo · 0.75 s)* | Entrar / confirmar / empezar · **Marcar tarea hecha** (*Tareas*) · Saltar descanso (*Descanso*) · Confirmar abandono (*Anti-abandono*) · Replantar Bonsái con `700 XP` (*Bonsái*) |
| **`2x`** *(doble clic)* | **Volver / salir** (*Más opciones → Principal → Inicio*) · Anti-abandono (*Foco / Flowtime ≥ 5 m*) · Volver seguro (*Anti-abandono*) |
| **`3x`** *(triple clic)* | Sincronizar **Apple Calendar (`.ics`) y Google Tasks** con animación de progreso desde *Inicio*, *Tareas*, *Entregas* o *Fin de jornada* |
| **`4x`** *(cuádruple clic)* | Abrir **Portal Web Local (Wi-Fi)** directamente desde *Menú* |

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
| **`Espacio`** / clic en **`PRG`** | Botón físico (`1x`, `2x`, `3x`, mantener `0.75 s`) + tarjetas clicables |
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

> **Importante:** Al usar **`LittleFS.begin(false)`** (evita formateos silenciosos ante fallos transitorios) y escritura atómica (`.tmp` + `flush` + `rename`), ejecutar **`pio run -e heltec_wp_v12 -t uploadfs` es obligatorio en el primer flasheo**. Para placas revisión V1.1, usa `-e heltec_wp_v11`.

### Pinout de hardware (`src/config_pins.h`)

| Subsistema | Pines | Notas |
| :--- | :--- | :--- |
| **e-Paper 2.13" (SPI)** | `MOSI=2`, `SCK=3`, `CS=4`, `DC=5`, `RST=6`, `BUSY=7` | `Vext=45` (activo en LOW), `gpio_hold` en *deep sleep* |
| **Botón único** | `PRG=0` | Activo en LOW, wakeup `EXT0`, debounce de 25 ms + buffer ISR |
| **Batería** | `ADC_CTRL=19`, `BAT_ADC=20` | `ADC_CTRL` activo en LOW; leído con Wi-Fi apagado + filtro monótono en RTC (`ARDUINO_USB_CDC_ON_BOOT=0` libera GPIO19/20; logs por UART0 CP2102) |

---

## Estructura del proyecto

```text
├── src/
│   ├── core/        # Máquina de estados, Pomodoro/Flowtime/Bonsái, LittleFS, JSON y parser .ics
│   ├── ui/          # Framebuffer 1-bit (3.904 B), render paper-first, fuentes e-Ink, pixel art, QR
│   ├── web/         # API HTTP JSON endurecida y Portal Web offline embebido
│   └── hal/         # Interfaz de abstracción de plataforma (IPlatformHAL)
├── platform/
│   ├── esp32s3_heltec/  # Driver Heltec Wireless Paper, deep sleep, AP cautivo y TLS verificado
│   └── native_sim/      # Simulador nativo macOS SDL2 + servidor HTTP local endurecido
├── data/            # Configuración por defecto, tareas, entregas y frases (LittleFS)
├── docs/            # Puente Google Apps Script y capturas de la interfaz e-Paper
└── tests/           # Suite de tests unitarios (make test / make test-asan)
```
