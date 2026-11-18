# NIKO — Guía de compilación y carga

## Requisitos previos

- **ESP-IDF v6.0** instalado en `C:\esp\v6.0\esp-idf`
- **Python 3.8+** en el PATH
- **USB-UART** o programador compatible con ESP32-C6
- **VS Code** con extensión ESP-IDF (ya configurada en el workspace)

---

## 1. Configurar credenciales WiFi

Edita `main/niko/niko_config.h`:

```c
#define NIKO_WIFI_SSID      "TuRedWiFi"      // ← Cambia esto
#define NIKO_WIFI_PASSWORD  "TuContraseña"   // ← Cambia esto
```

## 2. Seleccionar controlador de pantalla

En el mismo archivo `niko_config.h`:

```c
// Si tu pantalla funciona correctamente:
#define NIKO_DISPLAY_SSD1306

// Si la imagen aparece desplazada o si el chip dice SH1106:
// #define NIKO_DISPLAY_SH1106
```

## 3. Verificar pines I2C

```c
#define NIKO_PIN_SDA  6   // GPIO6 → SDA del OLED GME12864-42
#define NIKO_PIN_SCL  0   // GPIO0 → SCL del OLED GME12864-42
```

---

## 4. Compilar

### Desde VS Code (recomendado)
1. Abre el proyecto en VS Code
2. Presiona `Ctrl+Shift+P` → `ESP-IDF: Build your project`
3. O usa el botón 🔨 en la barra inferior

### Desde terminal
```powershell
# Configurar entorno ESP-IDF
C:\esp\v6.0\esp-idf\export.ps1

# Configurar target (ya hecho en settings.json)
idf.py set-target esp32c6

# Descargar dependencias (U8g2 HAL)
idf.py update-dependencies

# Compilar
idf.py build
```

## 5. Cargar al ESP32-C6

```powershell
# Reemplaza COMx con el puerto de tu ESP32-C6
idf.py -p COMx flash

# Flash + monitor serie
idf.py -p COMx flash monitor
```

### Desde VS Code
1. Presiona `Ctrl+Shift+P` → `ESP-IDF: Flash your project`
2. Para monitor serie: `ESP-IDF: Monitor your device`

---

## 6. Logs esperados al arrancar

```
I (XXX) NIKO: ╔══════════════════════════════╗
I (XXX) NIKO: ║   NIKO — Compañero Digital   ║
I (XXX) NIKO: ║   ESP32-C6 + GME12864-42     ║
I (XXX) NIKO: ╚══════════════════════════════╝
I (XXX) NIKO: Controlador: SSD1306
I (XXX) NIKO: Display inicializado: 128x64 px
I (XXX) ANIM: AnimationEngine iniciado (16 slots de tween)
I (XXX) EXPR: ExpressionEngine iniciado con 10 expresiones
I (XXX) PERS: PersonalityEngine iniciado
I (XXX) BREATH: Respiración iniciada (período: 3200ms, amplitud: 1.0 px)
I (XXX) PHRASE: PhraseManager iniciado (15 frases)
I (XXX) CLOCK: Iniciando ClockManager (zona: COT UTC-5)
I (XXX) WIFI: Iniciando WiFiManager...
I (XXX) WIFI: WiFi iniciado — conectando a 'TuRedWiFi'...
I (XXX) NIKO: Sistema inicializado — NIKO está vivo.
I (XXX) WIFI: IP obtenida: 192.168.1.xxx
I (XXX) CLOCK: NTP sincronizado: 01:43:53 17/11/2026
```

---

## 7. Solución de problemas

### Pantalla en blanco
1. Verificar conexiones SDA/SCL
2. Verificar que VCC es 3.3V (no 5V)
3. Comprobar dirección I2C: cambiar `NIKO_I2C_ADDRESS` de `0x3C` a `0x3D`
4. Reducir velocidad I2C: cambiar `NIKO_I2C_FREQ_HZ` a `100000`

### Imagen desplazada 2px
- Cambiar de `NIKO_DISPLAY_SSD1306` a `NIKO_DISPLAY_SH1106`

### WiFi no conecta
- Verificar credenciales en `niko_config.h`
- El reloj mostrará `--:--:--` hasta sincronización

### Error de compilación "u8g2 not found"
```powershell
idf.py update-dependencies
```

### ESP32-C6 no detectado
- Instalar driver CH340/CP2102 según el chip USB-UART de tu placa
- Verificar que el puerto COM está disponible (Administrador de dispositivos)

---

## 8. Personalización

### Cambiar frases
Edita el array `PHRASES[]` en `main/niko/phrase_manager.c`

### Ajustar velocidad de animaciones
En `niko_config.h`:
```c
#define NIKO_BLINK_INTERVAL_MIN_MS  2000  // Parpadeo más frecuente: bajar
#define NIKO_BREATH_PERIOD_MS       3200  // Respiración más rápida: bajar
```

### Ajustar zona horaria
```c
#define NIKO_TIMEZONE_STR  "COT-5"  // Colombia
// Otros ejemplos:
// "EST5EDT"    → Nueva York
// "CET-1CEST"  → Madrid
// "UTC0"       → UTC
```

### Añadir nuevas expresiones
1. Añadir entrada a `expression_id_t` en `expression_engine.h`
2. Añadir parámetros a `EXPR_TABLE[]` en `expression_engine.c`
3. Añadir nombre a `expression_name()` en `expression_engine.c`
4. Ajustar pesos en `EXPR_WEIGHTS[]` en `personality_engine.c`
