/**
 * @file wifi_sntp.h
 * @brief Conexión WiFi asíncrona y sincronización horaria SNTP
 */
#pragma once

#include <stdbool.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Inicializa la conexión WiFi y el servicio SNTP en segundo plano.
 * No bloquea la ejecución.
 */
void wifi_sntp_init(void);

/**
 * Retorna true si el ESP32 está conectado a la red WiFi.
 */
bool wifi_is_connected(void);

/**
 * Retorna true si la hora ya fue sincronizada vía NTP al menos una vez.
 */
bool sntp_is_synced(void);

/**
 * Obtiene la hora local del sistema.
 * @param out Puntero a struct tm donde se almacena la hora.
 * @return true si la hora es válida (año >= 2024).
 */
bool get_local_time(struct tm *out);

#ifdef __cplusplus
}
#endif
