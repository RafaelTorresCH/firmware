/**
 * @file wifi_sntp.c
 * @brief Implementación de WiFi no bloqueante y SNTP para ESP32-C6
 */
#include "wifi_sntp.h"
#include "config.h"

#include <string.h>
#include <sys/time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"

static const char *TAG = "WIFI_SNTP";

static bool s_wifi_connected = false;
static bool s_sntp_synced = false;

static void sntp_sync_notification_cb(struct timeval *tv)
{
    setenv("TZ", TIMEZONE_POSIX, 1);
    tzset();
    s_sntp_synced = true;
    struct tm t;
    localtime_r(&tv->tv_sec, &t);
    ESP_LOGI(TAG, "Hora NTP sincronizada para Colombia (UTC-5): %02d:%02d:%02d (%02d/%02d/%04d)",
             t.tm_hour, t.tm_min, t.tm_sec,
             t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) {
            ESP_LOGI(TAG, "Conectando al WiFi '%s'...", WIFI_SSID);
            esp_wifi_connect();
        } else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            s_wifi_connected = false;
            ESP_LOGW(TAG, "Desconectado. Reintentando...");
            vTaskDelay(pdMS_TO_TICKS(3000));
            esp_wifi_connect();
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Conectado. IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_wifi_connected = true;

        // Reiniciar SNTP para forzar sincronización inmediata
        esp_netif_sntp_start();
    }
}

void wifi_sntp_init(void)
{
    ESP_LOGI(TAG, "Iniciando subsistema de red y reloj...");

    // 1. Configurar zona horaria (UTC-5 Colombia)
    setenv("TZ", TIMEZONE_POSIX, 1);
    tzset();

    // 2. Inicializar almacenamiento NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 3. Inicializar pila TCP/IP y bucle de eventos
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    // 4. Configurar SNTP moderno (servidor primario compatible con CONFIG_LWIP_SNTP_MAX_SERVERS=1)
    esp_sntp_config_t sntp_cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG(NTP_SERVER_PRIMARY);
    sntp_cfg.sync_cb       = sntp_sync_notification_cb;
    sntp_cfg.smooth_sync   = false;
    sntp_cfg.wait_for_sync = false;
    sntp_cfg.start         = true;
    esp_netif_sntp_init(&sntp_cfg);

    // 5. Configurar driver WiFi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    strncpy((char *)wifi_config.sta.ssid, WIFI_SSID, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, WIFI_PASSWORD, sizeof(wifi_config.sta.password) - 1);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

bool wifi_is_connected(void)
{
    return s_wifi_connected;
}

bool sntp_is_synced(void)
{
    return s_sntp_synced;
}

bool get_local_time(struct tm *out)
{
    time_t now;
    time(&now);
    localtime_r(&now, out);
    return (out->tm_year + 1900) >= 2024;
}
