/**
 * @file oled_display.c
 * @brief Implementación del driver OLED
 */
#include "oled_display.h"
#include "config.h"

#include "esp_log.h"
#include "esp32_hw_i2c.h"

static const char *TAG = "OLED";

static u8g2_t s_u8g2;
static u8g2_esp32_i2c_ctx_t s_i2c_ctx;
static bool s_initialized = false;

bool oled_init(void)
{
    ESP_LOGI(TAG, "Iniciando OLED en SDA: GPIO%d, SCL: GPIO%d...", OLED_PIN_SDA, OLED_PIN_SCL);

    // Configurar contexto I2C nativo
    u8g2_esp32_i2c_config_t cfg = U8G2_ESP32_I2C_CONFIG_DEFAULT();
    cfg.i2c_port        = OLED_I2C_PORT;
    cfg.sda_pin         = OLED_PIN_SDA;
    cfg.scl_pin         = OLED_PIN_SCL;
    cfg.clk_hz          = OLED_I2C_FREQ_HZ;
    cfg.dev_addr_7bit   = OLED_I2C_ADDR;
    s_i2c_ctx.cfg       = cfg;
    u8g2_esp32_i2c_set_default_context(&s_i2c_ctx);

    // Constructor según controlador seleccionado en config.h
#if defined(DISPLAY_SH1106)
    ESP_LOGI(TAG, "Controlador: SH1106");
    u8g2_Setup_sh1106_i2c_128x64_noname_f(
        &s_u8g2,
        U8G2_R0,
        u8x8_byte_esp32_hw_i2c,
        u8x8_gpio_and_delay_esp32_i2c
    );
#else
    ESP_LOGI(TAG, "Controlador: SSD1306 / SSD1315");
    u8g2_Setup_ssd1306_i2c_128x64_noname_f(
        &s_u8g2,
        U8G2_R0,
        u8x8_byte_esp32_hw_i2c,
        u8x8_gpio_and_delay_esp32_i2c
    );
#endif

    // Inicializar display
    u8x8_SetI2CAddress(&s_u8g2.u8x8, OLED_I2C_ADDR << 1);
    u8g2_InitDisplay(&s_u8g2);
    u8g2_SetPowerSave(&s_u8g2, 0); // Encender

    oled_set_contrast(BRIGHTNESS_DAY);
    u8g2_ClearDisplay(&s_u8g2);

    s_initialized = true;
    ESP_LOGI(TAG, "OLED inicializado correctamente (128x64)");
    return true;
}

void oled_clear(void)
{
    if (!s_initialized) return;
    u8g2_ClearBuffer(&s_u8g2);
}

void oled_flush(void)
{
    if (!s_initialized) return;
    u8g2_SendBuffer(&s_u8g2);
}

void oled_set_contrast(uint8_t contrast)
{
    if (!s_initialized) return;
    u8g2_SetContrast(&s_u8g2, contrast);
}

u8g2_t *oled_get_u8g2(void)
{
    return &s_u8g2;
}
