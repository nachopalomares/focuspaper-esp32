<div align="center">

# FocusPaper

**Compañero minimalista de estudio y concentración en e-Paper para Heltec Wireless Paper / Pala Reader**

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

**FocusPaper** convierte una placa **Heltec Wireless Paper (ESP32-S3FN8)** / **Pala Reader** en un compañero de escritorio dedicado al estudio sin distracciones ni móvil. Diseñado para controlarse con **un solo botón físico `PRG`**, pantalla e-Paper de `250 × 122` en 1-bit y batería de **1500 mAh** con *deep sleep* de **~20 µA** (meses de autonomía), incluye además un **simulador nativo en C++/SDL2 para macOS**.

## Capturas de pantalla

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/home.png" alt="Pantalla de Inicio" width="100%" /><br />
      <sub><b>Inicio sin reloj</b> — Próximo examen, frase inteligente y tarea activa</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/menu.png" alt="Menú principal" width="100%" /><br />
      <sub><b>Menú principal</b> — Ordenado por frecuencia de uso y accesos rápidos</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/focus.png" alt="Enfoque Pomodoro" width="100%" /><br />
      <sub><b>Enfoque Pomodoro</b> — Dígitos geométricos, progreso y tarea activa</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/posture.png" alt="Aviso de postura y mandíbula" width="100%" /><br />
      <sub><b>Aviso de postura y mandíbula</b> — Tarjeta invertida cada 5/10/15 min</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/bonsai.png" alt="Bonsái evolutivo" width="100%" /><br />
      <sub><b>Bonsái pixel-art evolutivo</b> — 5 fases, barra de XP y vitalidad</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/challenge.png" alt="Reto Mental Express" width="100%" /><br />
      <sub><b>Reto Mental Express (solo en descansos)</b> — 3 rondas de cálculo y lógica</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/crate.png" alt="Caja Sorpresa" width="100%" /><br />
      <sub><b>Caja Sorpresa</b> — 12 medallas pixel-art coleccionables (Común / Raro / Épico)</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/stats.png" alt="Estadísticas de estudio" width="100%" /><br />
      <sub><b>Estadísticas</b> — Gráfica de 7 días, meta diaria y racha flexible</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/hibernate.png" alt="Fin de jornada" width="100%" /><br />
      <sub><b>Fin de jornada</b> — Resumen congelado con Bonsái y deep sleep (~20 µA)</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/web_qr.png" alt="Portal Web Local con QR" width="100%" /><br />
      <sub><b>Portal Web Local</b> — QR escaneable para tareas, frases, CSV y backup</sub>
    </td>
  </tr>
</table>

## Características principales

### Enfoque y anti-procrastinación
- **Inicio minimalista sin reloj:** 3 zonas limpias centradas en tu próximo examen/entrega, tu **tarea activa** y **frases inteligentes** (frases de *presión* cuando llevas `0` sesiones hoy o rompiste tu racha; frases de *disciplina* en cuanto arrancas).
- **Tres modos de enfoque:**
  - **Pomodoro configurable en el propio dispositivo** (*Enfoque, Descanso corto, Descanso largo, Ciclos y Perfil*).
  - **Arranque rápido 5 min** — regla de los 5 minutos para romper la pereza, con extensión directa a bloque completo o Flowtime.
  - **Modo Flowtime** — cronómetro libre hacia arriba con cálculo automático de descanso proporcional `1/5`.
- **Avisos periódicos de postura y mandíbula:** tarjeta negra de alto contraste + parpadeo silencioso de refresco completo cada `5 / 10 / 15` min (configurable desde el Portal Web).
- **Pantalla anti-abandono (`¿TE RINDES YA?`):** pide confirmación antes de abandonar un bloque y registra los abandonos en estadísticas (rendirse resta vitalidad al Bonsái).

### Recompensa de descanso sin móvil
- **Bonsái pixel-art evolutivo:** gana XP a través de 5 fases (*Semilla → Brote → Bonsái → Floración → Jardín Zen*).
- **Reto Mental Express + Caja Sorpresa:** al completar un bloque se desbloquea durante el descanso un reto de 3 rondas (*Cálculo, Secuencia lógica, Reto final*) y una Caja Sorpresa con **12 medallas coleccionables pixel-art** (*Común, Raro, Épico*). Solo jugable durante los descansos para no distraerte nunca.

### Ultrabajo consumo, calendario y portal offline
- **Modo *Fin de jornada* (hibernación real) y racha flexible:** manual o automático tras 2 horas sin uso; congela un resumen limpio con tu Bonsái y entra en ***deep sleep* indefinido (~20 µA)** hasta volver a pulsar `PRG`. Incluye margen de días libres (`0 / 1 / 2` días) para no perder la racha por descansar.
- **Tipografía 1-bit optimizada para e-Ink:** fuentes bitmap proporcionales **Verdana 10 pt y 12 pt** con *hinting* monocromo nativo y UTF-8 español completo en un framebuffer exacto de **3.904 bytes**.
- **Sincronización con Apple Calendar (`.ics` / `webcal://`):** descarga tus exámenes y entregas desde iCloud en ~4 s de Wi-Fi (cada madrugada a las 04:00 AM o manualmente con **`3x`**).
- **Portal Web Local con QR escaneable:** servidor HTTP embebido sin nube ni dependencias externas para gestionar perfiles, tareas, entregas, frases, exportación CSV y backup JSON.

---

## Controles de 1 solo botón (`PRG` · GPIO 0)

Regla universal en todas las pantallas:

| Gesto | Acción |
| :---: | :--- |
| **`1x`** *(un pulso)* | Navegar / bajar / cambiar valor / pausar |
| **`L`** *(pulso alargado · 0.75 s)* | Entrar / confirmar / empezar / completar tarea |
| **`2x`** *(doble clic)* | **Siempre salir / volver atrás** (activa anti-abandono en enfoque) |
| **`3x`** *(triple clic)* | Sincronizar **Apple Calendar (`.ics`)** desde *Inicio* o *Exámenes* |

---

## Simulador nativo en macOS

Requisitos: `clang++` y `SDL2` (`brew install sdl2`).

```bash
make run     # Compila y lanza el simulador 250x122 (escala 3x) + servidor web local
make test    # Ejecuta la suite de tests unitarios
```

| Atajo | Acción |
| :---: | :--- |
| **`Espacio`** / clic en **`PRG`** | Botón físico (`1x`, `2x`, `3x`, mantener `0.75 s`) + tarjetas clicables |
| **`W`** | Abrir/cerrar Portal Web Local (`http://localhost:8080`) |
| **`N`** | Probar sincronización NTP + Apple Calendar (`.ics`) |
| **`1` / `5` / `D` / `0`** | Adelantar reloj `+1 min` / `+5 min` / `+1 día` / volver a fecha real |
| **`S`** | Guardar captura exacta `250 × 122` en `data/screenshot.bmp` |

---

## Flashear en Heltec Wireless Paper / Pala Reader

1. Copia `data/config.example.json` a `data/config.json` (o configúralo después desde el Portal Web en modo AP `FocusPaper-Setup`).
2. Instala [PlatformIO](https://platformio.org/) (`brew install platformio` o extensión de VS Code).
3. Conecta la placa por USB-C *(si está en deep sleep, mantén pulsado `PRG` al conectar)* y flashea el firmware y el sistema de archivos:

```bash
pio run -e heltec_wp_v12 -t upload
pio run -e heltec_wp_v12 -t uploadfs
```

> **Nota:** Si tu placa es revisión de hardware V1.1, usa `-e heltec_wp_v11`.

### Pinout de hardware (`src/config_pins.h`)

| Subsistema | Pines | Notas |
| :--- | :--- | :--- |
| **e-Paper 2.13" (SPI)** | `MOSI=2`, `SCK=3`, `CS=4`, `DC=5`, `RST=6`, `BUSY=7` | `Vext=45` (activo en LOW) |
| **Botón único** | `PRG=0` | Activo en LOW, wakeup `EXT0` |
| **Batería** | `ADC_CTRL=19`, `BAT_ADC=20` | `ADC_CTRL` activo en LOW; leído solo con Wi-Fi apagado |

---

## Estructura del proyecto

```text
├── src/
│   ├── core/        # Máquina de estados, Pomodoro/Flowtime/Bonsái, storage, parser .ics
│   ├── ui/          # Framebuffer 1-bit (3.904 B), fuentes e-Ink, pixel art, generador QR
│   ├── web/         # API HTTP JSON offline y Portal Web embebido
│   └── hal/         # Interfaz de abstracción de plataforma (IPlatformHAL)
├── platform/
│   ├── esp32s3_heltec/  # Driver Heltec Wireless Paper / Pala Reader y deep sleep
│   └── native_sim/      # Simulador nativo macOS SDL2 + servidor HTTP local
├── data/            # Configuración por defecto, tareas, entregas y frases (LittleFS)
└── tests/           # Suite de tests unitarios (make test)
```
