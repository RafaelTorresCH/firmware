# NIKO — Firmware Design Document
**ESP32-C6 + GME12864-42 OLED | ESP-IDF v6.0**

> [!IMPORTANT]
> Antes de compilar, edita `main/niko/niko_config.h` con tus credenciales WiFi y el controlador correcto de tu pantalla.

---

## Arquitectura del sistema

```
app_main()
├── display_manager_init()      ← I2C + U8g2 + framebuffer
├── animation_engine_init()     ← Pool de tweens (16 slots)
├── expression_engine_init()    ← 10 expresiones + cara paramétrica
├── face_engine_init()          ← Renderizador geométrico
├── personality_engine_init()   ← Máquina de estados autónoma
├── niko_breath_init()          ← Tween ping-pong de respiración
├── phrase_manager_init()       ← 15 frases con fade
├── night_mode_init()           ← Brillo + comportamiento nocturno
├── clock_manager_init()        ← SNTP no bloqueante (COT-5)
└── wifi_manager_init()         ← Conexión asíncrona por eventos

Tasks FreeRTOS:
├── niko_render_task (Core 0, Pri 5)  ← 30fps, no bloqueante
└── niko_system_task (Core 0, Pri 2)  ← 1Hz, reloj + noche
```

## Módulos

| Módulo | Archivo | Responsabilidad |
|--------|---------|-----------------|
| DisplayManager | `display_manager.c/.h` | U8g2, I2C, framebuffer, brillo |
| AnimationEngine | `animation_engine.c/.h` | Lerp, tweens, easing, números aleatorios |
| ExpressionEngine | `expression_engine.c/.h` | 10 expresiones, transiciones suaves |
| FaceEngine | `face_engine.c/.h` | Geometría paramétrica de ojos |
| PersonalityEngine | `personality_engine.c/.h` | Comportamientos autónomos, parpadeos, miradas |
| ClockManager | `clock_manager.c/.h` | NTP, formato hora/fecha en español |
| WiFiManager | `wifi_manager.c/.h` | Conexión WiFi, reintentos automáticos |
| PhraseManager | `phrase_manager.c/.h` | Frases con fade in/out |
| NightMode | `night_mode.c/.h` | Detección de noche, brillo adaptativo |
| NikoBreath | `niko_breath.c/.h` | Oscilación vertical continua |

## Sistema de animación

```
anim_value_t  →  valor float con lerp exponencial
anim_tween_t  →  transición con duración fija + easing

Tweens disponibles:
  - ONE-SHOT: de A a B en T ms
  - PING-PONG: oscilación continua A↔B (respiración)

Easing disponible:
  EASING_LINEAR | EASING_EASE_OUT | EASING_EASE_IN
  EASING_EASE_IN_OUT | EASING_BOUNCE
```

## Sistema de expresiones

Cada expresión define **10 parámetros por ojo** (20 total):

| Parámetro | Descripción |
|-----------|-------------|
| `offset_x/y` | Desplazamiento del ojo |
| `scale_w/h` | Escala horizontal/vertical |
| `lid_top` | Párpado superior [0=abierto, 1=cerrado] |
| `lid_bottom` | Párpado inferior |
| `tilt` | Inclinación en grados |
| `pupil_visible` | Visibilidad de la pupila |
| `pupil_x/y` | Posición de la pupila [-1..1] |

Formas de ojo: `OVAL | SQUINT | WIDE | ARC | CLOSED | HALF`

## Sistema de personalidad

La personalidad elige comportamientos de forma probabilística con **anti-repetición** (historial de 3):

| Comportamiento | Probabilidad día | Noche |
|---------------|-----------------|-------|
| BLINK | 25% | 60% |
| IDLE | 20% | 25% |
| LOOK_LEFT/RIGHT | 14% total | — |
| EXPRESSION | 13% | 15% |
| DOUBLE_BLINK | 5% | — |
| WINK | 4% | — |
| STRETCH | 4% | — |
| SHOW_PHRASE | 7% | — |

## Pantalla GME12864-42

```
┌────────────────────────────────┐
│  12px │      HH:MM:SS          │  ← Zona de reloj
├───────┤────────────────────────┤
│       │                        │
│  44px │   ◉         ◉         │  ← NIKO (70% de pantalla)
│       │  ojo izq   ojo der     │
├───────┤────────────────────────┤
│   8px │   Lun 17 Nov 2026      │  ← Fecha / Frases
└────────────────────────────────┘
     128px × 64px
```

## Pines de conexión

| ESP32-C6 | GME12864-42 | Descripción |
|----------|-------------|-------------|
| GPIO 4   | SDA         | Datos I2C   |
| GPIO 5   | SCL         | Reloj I2C   |
| 3.3V     | VCC         | Alimentación |
| GND      | GND         | Tierra      |

> [!NOTE]
> Si tu módulo tiene 7 pines (SPI), conecta también: RST→GPIO6 (opcional), DC→NC, CS→GND

## Identificar tu controlador

1. Busca el chip más pequeño en el reverso del módulo OLED.
2. Si dice **SSD1306** o **SSD1315** → usa `#define NIKO_DISPLAY_SSD1306`
3. Si dice **SH1106** → usa `#define NIKO_DISPLAY_SH1106`
4. Si la imagen aparece desplazada 2px a la derecha → cambia a SH1106
5. Si no puedes leer el chip, intenta primero con SSD1306 (es más común)

---

Spec original: [NIKO Project Brief](../README.md)
