/**
 * @file config.h
 * @brief Configuración general del Reloj Minimalista ESP32-C6
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// RED WIFI (¡Modifica con tus credenciales!)
// =============================================================================
#define WIFI_SSID           "MOVISTAR_2157"
#define WIFI_PASSWORD       "Ui242tcBrvdUkchsxfrH"

// =============================================================================
// PANTALLA OLED GME12864-42 (128x64)
// =============================================================================
// Conexión física verificada:
#define OLED_PIN_SDA        6       // GPIO 6 -> SDA del display
#define OLED_PIN_SCL        0       // GPIO 0 -> SCL del display
#define OLED_I2C_PORT       0       // Puerto I2C nativo 0
#define OLED_I2C_FREQ_HZ    800000  // 800 kHz (ultra fluido y de alta respuesta)
#define OLED_I2C_ADDR       0x3C    // Dirección I2C típica (0x3C o 0x3D)

// Controlador del display (descomenta el que corresponda a tu pantalla):
#define DISPLAY_SSD1306     // Por defecto (la gran mayoría de 0.96")
// #define DISPLAY_SH1106   // Descomenta si la imagen aparece corrida 2 píxeles

// =============================================================================
// HORA Y ZONA HORARIA (COLOMBIA: UTC-5)
// =============================================================================
// En formato POSIX, el desfase al oeste de Greenwich se indica en positivo:
// UTC-5 (Colombia, Peru, Ecuador) -> "COT5"
#define TIMEZONE_POSIX      "COT5"

// Servidores NTP para sincronización de reloj
#define NTP_SERVER_PRIMARY  "pool.ntp.org"
#define NTP_SERVER_BACKUP   "time.google.com"

// =============================================================================
// MODO NOCTURNO (Horario de sueño de NIKO y brillo atenuado)
// =============================================================================
#define NIGHT_START_HOUR    1       // Se duerme a la 1:00 AM (¡despierto ahora!)
#define NIGHT_END_HOUR      7       // Se despierta a las 7:00 AM

#define BRIGHTNESS_DAY      220     // Brillo nítido y claro durante el día
#define BRIGHTNESS_NIGHT    40      // Brillo suave y cálido de noche

#ifdef __cplusplus
}
#endif
