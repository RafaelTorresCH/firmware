/**
 * @file oled_display.h
 * @brief Driver de pantalla OLED para SSD1306 / SH1106 usando U8g2
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "u8g2.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Inicializa el bus I2C y el controlador OLED.
 * @return true si la pantalla se inició con éxito.
 */
bool oled_init(void);

/**
 * Limpia el buffer de dibujo en memoria RAM.
 */
void oled_clear(void);

/**
 * Envía el buffer completo a la pantalla física OLED.
 */
void oled_flush(void);

/**
 * Ajusta el contraste/brillo de la pantalla (0-255).
 */
void oled_set_contrast(uint8_t contrast);

/**
 * Retorna el puntero directo a la estructura u8g2.
 */
u8g2_t *oled_get_u8g2(void);

#ifdef __cplusplus
}
#endif
