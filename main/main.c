/**
 * @file main.c
 * @brief NIKO: Mascota Digital Interactiva y Reloj Minimalista Apple (33 Animaciones Cansonas)
 *
 * Características:
 * - 33 animaciones y gestos hiperactivos, humanos y "cansones" que se ejecutan sin parar de forma impredecible.
 * - NIKO interactúa físicamente con el reloj:
 *   * Empuja la hora, la jala de un lado a otro.
 *   * Salta encima de los números como en un trampolín.
 *   * Se mete en medio como los dos puntos ":".
 *   * Gatea por debajo de los dígitos.
 *   * Le da toquesitos cansones a los números.
 *   * Estornudos explosivos (ACHOO!), hipo repentino (HIC!), guiños, miradas sospechosas meme de La Roca,
 *     ataques de zoomies (hiperactividad en zigzag), cabeceadas de sueño con susto, malabares con los segundos...
 * - Motor aleatorio no repetitivo (historial de memoria para nunca repetir las últimas 6 animaciones).
 * - Refresco ultra fluido a 45+ FPS (I2C a 800 kHz).
 * - Cero solapamiento de los segundos con la hora.
 * - Tipografía Apple Minimalista (Free Universal Bold / Helvetica).
 * - Cero tildes y zona horaria de Colombia (UTC-5 / COT5).
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_random.h"

#include "config.h"
#include "oled_display.h"
#include "wifi_sntp.h"
#include "u8g2.h"

static const char *TAG = "NIKO_CANSON";

// Nombres estrictamente ASCII 7-bit (cero tildes ni caracteres especiales)
static const char *const D_NAMES[] = {
    "DOM", "LUN", "MAR", "MIE", "JUE", "VIE", "SAB"
};

static const char *const M_NAMES[] = {
    "ENE", "FEB", "MAR", "ABR", "MAY", "JUN",
    "JUL", "AGO", "SEP", "OCT", "NOV", "DIC"
};

// Comprobación robusta de horario nocturno
static inline bool is_night_time(int hour, int start, int end)
{
    if (start > end) {
        return (hour >= start || hour < end);
    } else {
        return (hour >= start && hour < end);
    }
}

// =============================================================================
// REPERTORIO DE 33 ANIMACIONES Y COMPORTAMIENTOS CANSONES
// =============================================================================
typedef enum {
    ANIM_IDLE_BREATHE = 0,     // 0: Respiración suave y mirada atenta
    ANIM_DRAG_TIME_LEFT,       // 1: Agarra la hora y la arrastra hacia la izquierda
    ANIM_SHOVE_TIME_RIGHT,     // 2: Cabezazo fuerte que empuja la hora a la derecha
    ANIM_PERCH_BOUNCE,         // 3: Salta encima de los números y rebota como trampolín
    ANIM_BECOME_COLON,         // 4: Se mete de metido en medio como los dos puntos ":"
    ANIM_CRAWL_UNDER,          // 5: Pasa gateando por debajo de los dígitos
    ANIM_POKE_TIME,            // 6: Toquecitos cansones a los números (poke, poke, poke!)
    ANIM_ROLL_EYES,            // 7: Ojos en blanco sarcásticos ("ay ya cállate")
    ANIM_STARE_INTENSE,        // 8: Mirada fija penetrante sin parpadear ("te estoy viendo")
    ANIM_HEAD_SHAKE_NO,        // 9: Negación terca con la cabeza ("NO NO NO")
    ANIM_HEAD_NOD_YES,         // 10: Asentimiento entusiasta ("SIP SIP SIP")
    ANIM_HEART_EYES,           // 11: Ojos de corazón palpitantes cariñosos
    ANIM_WINK_RIGHT,           // 12: Guiño pícaro derecho
    ANIM_WINK_LEFT,            // 13: Guiño pícaro izquierdo
    ANIM_DIZZY_SPIN,           // 14: Ojos locos mareados en direcciones opuestas
    ANIM_SNEAKY_PEEK_CORNER,   // 15: Asomarse desde la esquina izquierda como espía
    ANIM_PEEK_BOTTOM_UP,       // 16: Ocultarse abajo y asomar solo los ojitos
    ANIM_SQUASH_STRETCH_YAWN,  // 17: Bostezo elástico y estiramiento exagerado
    ANIM_CURIOUS_TILT,         // 18: Ladear la cabeza como perro confundido
    ANIM_HICCUP,               // 19: Ataque de hipo repentino (saltos con susto)
    ANIM_SNEEZE,               // 20: Estornudo explosivo (ACHOO!)
    ANIM_LAUGH_GIGGLE,         // 21: Risitas burlonas en arcos ^ ^
    ANIM_BORED_DRUMMING,       // 22: Mirar al techo suspirando de aburrimiento
    ANIM_HYPER_ZOOMIES,        // 23: Los zoomies: ataque de hiperactividad por las 4 esquinas
    ANIM_DODGE_TIME,           // 24: Esquivar la hora en cámara lenta estilo Matrix
    ANIM_SHIVER_COLD,          // 25: Temblor cómico de frío o miedo (BRRR)
    ANIM_SUSPICIOUS_GLARE,     // 26: Ceja levantada meme de La Roca sospechando
    ANIM_JUGGLE_SECONDS,       // 27: Cabecear los segundos haciéndoles malabares
    ANIM_DISAPPEAR_BLINK,      // 28: Desaparecer y reaparecer al otro lado
    ANIM_SLEEPY_NOD,           // 29: Cabecear de sueño y despertar de golpe asustado
    ANIM_TWERK_BOUNCE,         // 30: Bailecito rítmico acelerado
    ANIM_CLOCK_TICK_SYNC,      // 31: Metrónomo humano al compás de los segundos
    ANIM_MINUTE_PARTY,         // 32: Fiesta especial en el minuto :00
    ANIM_SLEEP,                // 33: Sueño nocturno sereno
    ANIM_TOTAL_COUNT
} niko_anim_t;

#define HISTORY_SIZE 6

typedef struct {
    niko_anim_t current_anim;
    int64_t anim_start_ms;
    int64_t anim_duration_ms;

    // Memoria para evitar repetir las últimas animaciones
    niko_anim_t history[HISTORY_SIZE];
    int hist_idx;

    // Posición dinámica y dimensiones de NIKO
    float niko_x;
    float niko_y;
    int eye_w;
    int eye_h;
    int eye_r;

    // Desfases individuales por ojo (cejas meme, guiños, baile)
    int left_eye_off_y;
    int right_eye_off_y;
    int left_eye_h;
    int right_eye_h;
    int left_eye_w;
    int right_eye_w;

    // Mirada suave
    float gaze_x;
    float gaze_y;

    // Modos de renderizado especial
    // 0 = Cajas redondeadas normales
    // 1 = Corazones
    // 2 = Arcos felices ^ ^
    // 3 = Dos puntos verticales ":"
    // 4 = Invisible (desaparición mágica)
    uint8_t render_mode;

    // Posición dinámica de la hora (afectada físicamente por NIKO)
    float time_offset_x;
    float time_offset_y;
    float sec_offset_y;
    bool split_colon;

    // Mensaje de estado canson temporal (ej. "ACHOO!", "HIC!", "TE VEO")
    char custom_status[16];

    bool is_sleeping;
    int last_celebrated_min;
} niko_world_t;

// =============================================================================
// INICIALIZACIÓN DEL MUNDO
// =============================================================================
static void world_init(niko_world_t *w)
{
    memset(w, 0, sizeof(*w));
    w->current_anim = ANIM_IDLE_BREATHE;
    w->anim_start_ms = 0;
    w->anim_duration_ms = 1500;
    w->niko_x = 22.0f;
    w->niko_y = 33.0f;
    w->eye_w = 11;
    w->eye_h = 17;
    w->eye_r = 4;
    w->left_eye_h = 17;
    w->right_eye_h = 17;
    w->left_eye_w = 11;
    w->right_eye_w = 11;
    w->last_celebrated_min = -1;

    for (int i = 0; i < HISTORY_SIZE; i++) {
        w->history[i] = ANIM_IDLE_BREATHE;
    }
}

// Comprueba si una animación ya está en el historial reciente
static bool was_in_history(const niko_world_t *w, niko_anim_t anim)
{
    for (int i = 0; i < HISTORY_SIZE; i++) {
        if (w->history[i] == anim) return true;
    }
    return false;
}

// Inicia una animación registrándola en la memoria
static void world_start_anim(niko_world_t *w, niko_anim_t anim, int64_t now_ms, int duration_ms)
{
    w->current_anim = anim;
    w->anim_start_ms = now_ms;
    w->anim_duration_ms = duration_ms;

    w->history[w->hist_idx] = anim;
    w->hist_idx = (w->hist_idx + 1) % HISTORY_SIZE;
    w->custom_status[0] = '\0';
}

// =============================================================================
// MOTOR DE ANIMACIONES CANSONAS (45+ FPS)
// =============================================================================
static void world_update(niko_world_t *w, int64_t now_ms, int hour, int minute, int second, bool is_night)
{
    w->is_sleeping = is_night;

    // 1. Si es hora de dormir (después de la 1 AM), NIKO se calma y duerme
    if (w->is_sleeping) {
        w->current_anim = ANIM_SLEEP;
        w->niko_x = 20.0f;
        w->niko_y = 35.0f;
        w->time_offset_x = 0.0f;
        w->time_offset_y = 0.0f;
        w->sec_offset_y = 0.0f;
        w->split_colon = false;
        w->render_mode = 0;
        w->eye_h = 4;
        w->eye_w = 11;
        w->left_eye_h = 4;
        w->right_eye_h = 4;
        w->left_eye_w = 11;
        w->right_eye_w = 11;
        w->left_eye_off_y = 0;
        w->right_eye_off_y = 0;
        w->gaze_x = 0.0f;
        w->gaze_y = 0.0f;
        w->custom_status[0] = '\0';
        return;
    }

    // 2. Fiesta obligatoria cada minuto exacto (:00)
    if (second == 0 && minute != w->last_celebrated_min && w->current_anim != ANIM_MINUTE_PARTY) {
        world_start_anim(w, ANIM_MINUTE_PARTY, now_ms, 2200);
        w->last_celebrated_min = minute;
    }

    // 3. Control de ritmo orgánico: alterna entre MODO RELAX y ANIMACIONES CANSONAS
    int64_t elapsed = now_ms - w->anim_start_ms;
    if (elapsed >= w->anim_duration_ms && w->current_anim != ANIM_SLEEP) {
        if (w->current_anim != ANIM_IDLE_BREATHE) {
            // Una animación cansona acaba de terminar -> Volver al MODO RELAX
            // Intervalo aleatorio e impredecible en modo relax: entre 5 y 16 segundos
            int relax_dur = 5000 + (esp_random() % 11000);
            world_start_anim(w, ANIM_IDLE_BREATHE, now_ms, relax_dur);
        } else {
            // El modo relax terminó -> ¡Toca hacer una travesura / animación cansona!
            niko_anim_t next;
            int attempts = 0;
            do {
                // Elige aleatoriamente entre 1 y 31 (excluyendo ANIM_IDLE_BREATHE que es 0)
                next = (niko_anim_t)(1 + (esp_random() % (ANIM_MINUTE_PARTY - 1)));
                attempts++;
            } while (was_in_history(w, next) && attempts < 25);

            int dur = 1800;
            switch (next) {
                case ANIM_DRAG_TIME_LEFT:      dur = 2400; break;
                case ANIM_SHOVE_TIME_RIGHT:    dur = 2000; break;
                case ANIM_PERCH_BOUNCE:        dur = 2500; break;
                case ANIM_BECOME_COLON:        dur = 2500; break;
                case ANIM_CRAWL_UNDER:         dur = 2400; break;
                case ANIM_POKE_TIME:           dur = 1900; break;
                case ANIM_ROLL_EYES:           dur = 1600; break;
                case ANIM_STARE_INTENSE:       dur = 2200; break;
                case ANIM_HEAD_SHAKE_NO:       dur = 1400; break;
                case ANIM_HEAD_NOD_YES:        dur = 1400; break;
                case ANIM_HEART_EYES:          dur = 2200; break;
                case ANIM_WINK_RIGHT:
                case ANIM_WINK_LEFT:           dur = 1000; break;
                case ANIM_DIZZY_SPIN:          dur = 1800; break;
                case ANIM_SNEAKY_PEEK_CORNER:  dur = 2200; break;
                case ANIM_PEEK_BOTTOM_UP:      dur = 2000; break;
                case ANIM_SQUASH_STRETCH_YAWN: dur = 1800; break;
                case ANIM_CURIOUS_TILT:        dur = 1700; break;
                case ANIM_HICCUP:              dur = 1600; break;
                case ANIM_SNEEZE:              dur = 1800; break;
                case ANIM_LAUGH_GIGGLE:        dur = 1600; break;
                case ANIM_BORED_DRUMMING:      dur = 2200; break;
                case ANIM_HYPER_ZOOMIES:       dur = 2200; break;
                case ANIM_DODGE_TIME:          dur = 2000; break;
                case ANIM_SHIVER_COLD:         dur = 1600; break;
                case ANIM_SUSPICIOUS_GLARE:    dur = 2000; break;
                case ANIM_JUGGLE_SECONDS:      dur = 2400; break;
                case ANIM_DISAPPEAR_BLINK:     dur = 1400; break;
                case ANIM_SLEEPY_NOD:          dur = 2200; break;
                case ANIM_TWERK_BOUNCE:        dur = 1800; break;
                case ANIM_CLOCK_TICK_SYNC:     dur = 2400; break;
                default:                       dur = 1600; break;
            }

            world_start_anim(w, next, now_ms, dur);
        }
        elapsed = 0;
    }

    // Progreso normalizado (0.0 -> 1.0)
    float p = 0.0f;
    if (w->anim_duration_ms > 0) {
        p = (float)elapsed / (float)w->anim_duration_ms;
        if (p > 1.0f) p = 1.0f;
    }

    // Configuración base
    w->eye_w = 11;
    w->eye_h = 17;
    w->eye_r = 4;
    w->left_eye_w = 11;
    w->right_eye_w = 11;
    w->left_eye_h = 17;
    w->right_eye_h = 17;
    w->left_eye_off_y = 0;
    w->right_eye_off_y = 0;
    w->render_mode = 0;
    w->split_colon = false;
    w->sec_offset_y = 0.0f;
    w->time_offset_y = 0.0f;

    float breathe = sinf((float)now_ms * 0.0035f) * 1.5f;

    // =========================================================================
    // FÍSICA Y DETALLES DE CADA UNA DE LAS 33 ANIMACIONES
    // =========================================================================
    switch (w->current_anim) {

        // 0: MODO RELAX (Expresiones normales, parpadeos, picar el ojo, somnoliento)
        case ANIM_IDLE_BREATHE: {
            w->niko_x = 20.0f;
            w->niko_y = 33.0f + breathe;
            w->gaze_x = 2.5f;
            w->gaze_y = 0.0f;
            w->time_offset_x = 0.0f;
            w->custom_status[0] = '\0';

            // Micro-eventos en relajación (cada ~3 segundos hace una micro-expresión humana)
            int64_t rel_t = now_ms - w->anim_start_ms;
            int micro_cycle = (int)((rel_t / 3000) % 5);
            int phase_ms = (int)(rel_t % 3000);

            switch (micro_cycle) {
                // Micro 0: Parpadeo natural suave (ambos ojos bajan y suben en 220ms)
                case 0:
                    if (phase_ms < 220) {
                        float bp = (float)phase_ms / 220.0f;
                        float bf = (bp < 0.5f) ? (bp * 2.0f) : (2.0f - bp * 2.0f);
                        w->left_eye_h = 17 - (int)(bf * 15.0f);
                        w->right_eye_h = w->left_eye_h;
                    }
                    break;

                // Micro 1: Pica el ojo casualmente (guiño relajado)
                case 1:
                    if (phase_ms < 280) {
                        w->right_eye_h = 2; // Ojo derecho guiña
                        w->right_eye_off_y = 2;
                        w->gaze_x = 1.0f;
                    }
                    break;

                // Micro 2: Se pone somnoliento (ojos a media asta, respiración lenta)
                case 2:
                    w->left_eye_h = 9;
                    w->right_eye_h = 9;
                    w->gaze_y = 1.0f;
                    w->gaze_x = 1.0f;
                    w->niko_y = 33.0f + sinf((float)now_ms * 0.002f) * 1.0f;
                    break;

                // Micro 3: Abre los ojos desperezándose y mira a la hora
                case 3:
                    if (phase_ms < 250) {
                        float bp = (float)phase_ms / 250.0f;
                        float bf = (bp < 0.5f) ? (bp * 2.0f) : (2.0f - bp * 2.0f);
                        w->left_eye_h = 17 - (int)(bf * 15.0f);
                        w->right_eye_h = w->left_eye_h;
                    } else {
                        w->left_eye_h = 17;
                        w->right_eye_h = 17;
                        w->gaze_x = 3.0f;
                    }
                    break;

                // Micro 4: Mirar distraído hacia arriba/esquina y volver a la hora
                case 4:
                    if (phase_ms < 1800) {
                        w->gaze_x = -2.0f;
                        w->gaze_y = -2.0f;
                    } else {
                        w->gaze_x = 2.5f;
                        w->gaze_y = 0.0f;
                    }
                    break;

                default:
                    break;
            }
            break;
        }

        // 1: Arrastra la hora hacia la izquierda
        case ANIM_DRAG_TIME_LEFT:
            if (p < 0.25f) {
                float t = p / 0.25f;
                w->niko_x = 20.0f + t * 20.0f; // Avanza a x = 40
                w->niko_y = 33.0f;
                w->time_offset_x = 0.0f;
                w->gaze_x = 4.0f;
            } else if (p < 0.65f) {
                float t = (p - 0.25f) / 0.40f;
                w->niko_x = 40.0f - t * 25.0f;  // Retrocede jalando
                w->time_offset_x = -t * 24.0f;   // ¡La hora se corre -24 px!
                w->niko_y = 34.0f + sinf(t * 16.0f) * 1.5f;
                w->left_eye_h = 12;
                w->right_eye_h = 12;
                w->gaze_x = 5.0f;
            } else if (p < 0.80f) {
                float t = (p - 0.65f) / 0.15f;
                w->time_offset_x = -24.0f * (1.0f - t) + sinf(t * 14.0f) * 4.0f; // Rebote elástico
                w->niko_x = 15.0f;
                w->niko_y = 33.0f;
                w->left_eye_h = 19;
                w->right_eye_h = 19;
            } else {
                w->time_offset_x = 0.0f;
                w->niko_x = 20.0f;
                w->niko_y = 33.0f;
            }
            break;

        // 2: Empuja la hora con fuerza
        case ANIM_SHOVE_TIME_RIGHT:
            if (p < 0.30f) {
                float t = p / 0.30f;
                w->niko_x = 20.0f - t * 10.0f; // Retrocede a x = 10
                w->niko_y = 36.0f;
                w->left_eye_h = 11;
                w->right_eye_h = 11;
                w->left_eye_w = 13;
                w->right_eye_w = 13;
                w->time_offset_x = 0.0f;
                w->gaze_x = 4.0f;
            } else if (p < 0.50f) {
                float t = (p - 0.30f) / 0.20f;
                w->niko_x = 10.0f + t * 34.0f; // Salto a x = 44
                w->niko_y = 32.0f;
                w->time_offset_x = t * 22.0f;   // ¡Golpea la hora y la manda a +22 px!
            } else if (p < 0.80f) {
                float t = (p - 0.50f) / 0.30f;
                w->time_offset_x = 22.0f * (1.0f - t) + sinf(t * 10.0f) * 3.0f;
                w->niko_x = 44.0f - t * 24.0f;
                w->niko_y = 33.0f;
            } else {
                w->time_offset_x = 0.0f;
                w->niko_x = 20.0f;
                w->niko_y = 33.0f;
            }
            break;

        // 3: Salta encima de los números y rebota como trampolín
        case ANIM_PERCH_BOUNCE:
            if (p < 0.25f) {
                float t = p / 0.25f;
                w->niko_x = 20.0f + t * 44.0f; // Sube a x = 64
                w->niko_y = 33.0f - sinf(t * 3.14159f) * 23.0f;
                w->time_offset_x = 0.0f;
            } else if (p < 0.75f) {
                w->niko_x = 64.0f;
                float tramp = sinf((float)now_ms * 0.016f) * 4.0f;
                w->niko_y = 12.0f + tramp;
                w->gaze_x = 0.0f;
                w->gaze_y = 3.0f;
                w->time_offset_y = (tramp > 0.0f) ? (tramp * 0.6f) : 0.0f; // La hora se hunde bajo su peso
            } else {
                float t = (p - 0.75f) / 0.25f;
                w->niko_x = 64.0f - t * 44.0f;
                w->niko_y = 12.0f + t * 21.0f - sinf(t * 3.14159f) * 8.0f;
                w->time_offset_x = 0.0f;
                w->time_offset_y = 0.0f;
            }
            break;

        // 4: Se mete de metido en medio como ":"
        case ANIM_BECOME_COLON:
            if (p < 0.25f) {
                float t = p / 0.25f;
                w->niko_x = 20.0f + t * 36.0f;
                w->niko_y = 33.0f - sinf(t * 3.14159f) * 10.0f;
                w->split_colon = true;
            } else if (p < 0.80f) {
                w->split_colon = true;
                w->render_mode = 3; // Modo ":" vertical
                w->niko_x = 56.0f;
                w->niko_y = 30.0f;
            } else {
                float t = (p - 0.80f) / 0.20f;
                w->niko_x = 56.0f - t * 36.0f;
                w->niko_y = 30.0f + t * 3.0f;
                w->split_colon = false;
            }
            break;

        // 5: Pasa gateando por debajo de los dígitos
        case ANIM_CRAWL_UNDER:
            if (p < 0.20f) {
                float t = p / 0.20f;
                w->niko_x = 20.0f + t * 10.0f;
                w->niko_y = 33.0f + t * 18.0f; // Se aplasta a y = 51
                w->left_eye_h = 7;
                w->right_eye_h = 7;
                w->left_eye_w = 13;
                w->right_eye_w = 13;
            } else if (p < 0.75f) {
                float t = (p - 0.20f) / 0.55f;
                w->niko_x = 30.0f + t * 65.0f; // Recorre hasta x = 95
                w->niko_y = 51.0f + sinf(t * 22.0f) * 1.5f;
                w->left_eye_h = 7;
                w->right_eye_h = 7;
                w->left_eye_w = 13;
                w->right_eye_w = 13;
                w->gaze_x = 2.0f;
                w->gaze_y = -3.0f; // Mira hacia arriba
            } else {
                float t = (p - 0.75f) / 0.25f;
                w->niko_x = 95.0f - t * 75.0f;
                w->niko_y = 51.0f - t * 18.0f;
            }
            break;

        // 6: Toquecitos cansones a la hora (poke, poke, poke!)
        case ANIM_POKE_TIME: {
            w->niko_x = 36.0f;
            w->niko_y = 33.0f;
            float poke_cycle = sinf(p * 24.0f);
            if (poke_cycle > 0.3f) {
                w->right_eye_w = 14; // Ojo derecho se estira como un dedo
                w->gaze_x = 5.0f;
                w->time_offset_x = 2.0f; // La hora tiembla con cada toque
            } else {
                w->right_eye_w = 11;
                w->gaze_x = 2.0f;
                w->time_offset_x = 0.0f;
            }
            snprintf(w->custom_status, sizeof(w->custom_status), "TOQUE!");
            break;
        }

        // 7: Ojos en blanco sarcásticos (360 grados)
        case ANIM_ROLL_EYES: {
            w->niko_x = 22.0f;
            w->niko_y = 33.0f;
            float angle = p * 6.28318f;
            w->gaze_x = cosf(angle) * 3.5f;
            w->gaze_y = sinf(angle) * 3.5f;
            w->left_eye_h = 13;
            w->right_eye_h = 13;
            snprintf(w->custom_status, sizeof(w->custom_status), "AY YA...");
            break;
        }

        // 8: Mirada fija penetrante ("TE VEO")
        case ANIM_STARE_INTENSE:
            w->niko_x = 24.0f;
            w->niko_y = 33.0f;
            w->left_eye_w = 13;
            w->right_eye_w = 13;
            w->left_eye_h = 21;
            w->right_eye_h = 21;
            w->gaze_x = 0.0f;
            w->gaze_y = 0.0f;
            snprintf(w->custom_status, sizeof(w->custom_status), "TE VEO...");
            break;

        // 9: Negación terca ("NO NO NO")
        case ANIM_HEAD_SHAKE_NO:
            w->niko_x = 22.0f + sinf(p * 26.0f) * 5.0f;
            w->niko_y = 33.0f;
            w->gaze_x = -1.0f;
            w->left_eye_h = 14;
            w->right_eye_h = 14;
            snprintf(w->custom_status, sizeof(w->custom_status), "NOPE!");
            break;

        // 10: Asentimiento entusiasta ("SIP SIP SIP")
        case ANIM_HEAD_NOD_YES:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f + sinf(p * 24.0f) * 4.5f;
            w->gaze_x = 2.0f;
            snprintf(w->custom_status, sizeof(w->custom_status), "SIP!");
            break;

        // 11: Ojos de corazón palpitantes
        case ANIM_HEART_EYES:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f + sinf((float)now_ms * 0.007f) * 1.5f;
            w->render_mode = 1;
            w->gaze_x = 0.0f;
            w->gaze_y = 0.0f;
            snprintf(w->custom_status, sizeof(w->custom_status), "LOVE <3");
            break;

        // 12: Guiño pícaro derecho
        case ANIM_WINK_RIGHT:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f;
            w->gaze_x = 2.0f;
            if (p > 0.25f && p < 0.75f) {
                w->right_eye_h = 2; // Ojo derecho cerrado
                w->right_eye_off_y = 2;
            }
            break;

        // 13: Guiño pícaro izquierdo
        case ANIM_WINK_LEFT:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f;
            w->gaze_x = 2.0f;
            if (p > 0.25f && p < 0.75f) {
                w->left_eye_h = 2; // Ojo izquierdo cerrado
                w->left_eye_off_y = 2;
            }
            break;

        // 14: Ojos locos mareados en direcciones opuestas
        case ANIM_DIZZY_SPIN: {
            w->niko_x = 22.0f;
            w->niko_y = 33.0f;
            float wave = sinf(p * 20.0f) * 4.0f;
            w->left_eye_off_y = (int)wave;
            w->right_eye_off_y = -(int)wave;
            snprintf(w->custom_status, sizeof(w->custom_status), "@_@");
            break;
        }

        // 15: Asomarse desde la esquina izquierda
        case ANIM_SNEAKY_PEEK_CORNER:
            if (p < 0.35f) {
                float t = p / 0.35f;
                w->niko_x = -10.0f + t * 24.0f; // Asoma desde afuera
                w->gaze_x = 3.0f;
            } else if (p < 0.75f) {
                w->niko_x = 14.0f;
                w->gaze_x = sinf(p * 14.0f) * 3.0f;
            } else {
                float t = (p - 0.75f) / 0.25f;
                w->niko_x = 14.0f + t * 8.0f;
            }
            w->niko_y = 33.0f;
            break;

        // 16: Ocultarse abajo y asomar solo los ojitos
        case ANIM_PEEK_BOTTOM_UP:
            if (p < 0.30f) {
                w->niko_y = 33.0f + (p / 0.30f) * 22.0f; // Se agacha
            } else if (p < 0.75f) {
                w->niko_y = 53.0f; // Solo asoma los ojitos
                w->gaze_y = -3.0f;
            } else {
                w->niko_y = 53.0f - ((p - 0.75f) / 0.25f) * 20.0f;
            }
            w->niko_x = 22.0f;
            break;

        // 17: Bostezo elástico y estiramiento exagerado
        case ANIM_SQUASH_STRETCH_YAWN:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f;
            if (p < 0.40f) {
                w->eye_h = 17 + (int)((p / 0.40f) * 6.0f); // Se estira alto (23 px)
                w->eye_w = 9;
                w->left_eye_h = w->eye_h;
                w->right_eye_h = w->eye_h;
            } else if (p < 0.70f) {
                w->eye_h = 23 - (int)(((p - 0.40f) / 0.30f) * 15.0f); // Se aplasta a 8 px
                w->eye_w = 14;
                w->left_eye_h = w->eye_h;
                w->right_eye_h = w->eye_h;
            } else {
                w->eye_h = 17;
                w->eye_w = 11;
            }
            break;

        // 18: Ladear la cabeza como perro confundido
        case ANIM_CURIOUS_TILT:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f;
            w->left_eye_off_y = -4; // Ojo izquierdo sube
            w->right_eye_off_y = 4; // Ojo derecho baja
            w->gaze_x = 3.0f;
            w->gaze_y = -1.0f;
            snprintf(w->custom_status, sizeof(w->custom_status), "?_?");
            break;

        // 19: Ataque de hipo repentino (HIC!)
        case ANIM_HICCUP: {
            w->niko_x = 22.0f;
            float hic = sinf(p * 22.0f);
            if (hic > 0.65f) {
                w->niko_y = 26.0f; // Salto con sobresalto
                w->left_eye_h = 20;
                w->right_eye_h = 20;
                snprintf(w->custom_status, sizeof(w->custom_status), "HIC!");
            } else {
                w->niko_y = 33.0f;
            }
            break;
        }

        // 20: Estornudo explosivo (ACHOO!)
        case ANIM_SNEEZE:
            w->niko_x = 22.0f;
            if (p < 0.60f) {
                // Aguanta el estornudo cerrando los ojos con tembladera
                float t = p / 0.60f;
                w->left_eye_h = 17 - (int)(t * 14.0f); // Se cierran
                w->right_eye_h = w->left_eye_h;
                w->niko_x = 22.0f + sinf(t * 30.0f) * 1.5f; // Tiembla
                w->niko_y = 34.0f;
            } else if (p < 0.75f) {
                // ¡ACHOO! Disparo hacia adelante
                w->niko_x = 36.0f;
                w->niko_y = 36.0f;
                w->left_eye_h = 21;
                w->right_eye_h = 21;
                w->time_offset_x = 4.0f; // El estornudo mueve la hora
                snprintf(w->custom_status, sizeof(w->custom_status), "ACHOO!");
            } else {
                w->niko_x = 22.0f;
                w->niko_y = 33.0f;
                w->time_offset_x = 0.0f;
            }
            break;

        // 21: Risitas burlonas ^ ^
        case ANIM_LAUGH_GIGGLE:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f + sinf(p * 28.0f) * 2.0f; // Vibración de risa
            w->render_mode = 2; // Arcos felices
            snprintf(w->custom_status, sizeof(w->custom_status), "JEJE!");
            break;

        // 22: Mirar al techo suspirando de aburrimiento
        case ANIM_BORED_DRUMMING:
            w->niko_x = 22.0f;
            w->niko_y = 35.0f;
            w->gaze_x = 0.0f;
            w->gaze_y = -3.5f; // Mira hacia arriba al infinito
            w->left_eye_h = 11;
            w->right_eye_h = 11;
            snprintf(w->custom_status, sizeof(w->custom_status), "UFF...");
            break;

        // 23: Los zoomies: hiperactividad en zigzag por la pantalla
        case ANIM_HYPER_ZOOMIES:
            if (p < 0.25f) {
                w->niko_x = 10.0f + (p / 0.25f) * 80.0f;
                w->niko_y = 18.0f;
            } else if (p < 0.50f) {
                w->niko_x = 90.0f - ((p - 0.25f) / 0.25f) * 80.0f;
                w->niko_y = 52.0f;
            } else if (p < 0.75f) {
                w->niko_x = 10.0f + ((p - 0.50f) / 0.25f) * 50.0f;
                w->niko_y = 20.0f;
            } else {
                w->niko_x = 22.0f;
                w->niko_y = 33.0f;
            }
            snprintf(w->custom_status, sizeof(w->custom_status), "ZOOM!");
            break;

        // 24: Esquivar la hora estilo Matrix
        case ANIM_DODGE_TIME:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f + sinf(p * 3.14159f) * 12.0f; // Se esquiva abajo
            w->left_eye_h = 8;
            w->right_eye_h = 8;
            w->time_offset_x = -sinf(p * 3.14159f) * 15.0f; // La hora pasa cerca
            break;

        // 25: Temblor cómico de frío o miedo
        case ANIM_SHIVER_COLD:
            w->niko_x = 22.0f + ((int)(now_ms / 30) % 2 == 0 ? 1.5f : -1.5f);
            w->niko_y = 33.0f;
            w->left_eye_h = 14;
            w->right_eye_h = 14;
            snprintf(w->custom_status, sizeof(w->custom_status), "BRRR!");
            break;

        // 26: Ceja levantada meme de La Roca sospechando
        case ANIM_SUSPICIOUS_GLARE:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f;
            w->left_eye_off_y = -5; // Ceja izquierda muy arriba
            w->left_eye_h = 19;     // Ojo izquierdo abierto
            w->right_eye_h = 8;      // Ojo derecho entrecerrado
            w->right_eye_off_y = 2;
            w->gaze_x = -2.0f;
            snprintf(w->custom_status, sizeof(w->custom_status), "HUMM?");
            break;

        // 27: Cabecear los segundos haciéndoles malabares
        case ANIM_JUGGLE_SECONDS: {
            w->niko_x = 88.0f; // Se posiciona debajo de los segundos
            w->niko_y = 36.0f;
            float bounce = fabsf(sinf(p * 20.0f)) * 8.0f;
            w->sec_offset_y = -bounce; // Los segundos rebotan en el aire
            w->gaze_y = -3.0f;
            break;
        }

        // 28: Desaparecer y reaparecer al otro lado
        case ANIM_DISAPPEAR_BLINK:
            if (p > 0.30f && p < 0.70f) {
                w->render_mode = 4; // ¡Invisible!
            } else if (p >= 0.70f) {
                w->niko_x = 35.0f; // Reaparece más adelante
                w->niko_y = 33.0f;
                w->render_mode = 0;
            } else {
                w->niko_x = 18.0f;
                w->niko_y = 33.0f;
            }
            break;

        // 29: Cabecear de sueño y despertar de golpe asustado
        case ANIM_SLEEPY_NOD:
            w->niko_x = 22.0f;
            if (p < 0.65f) {
                // Va cayendo dormido
                float t = p / 0.65f;
                w->niko_y = 33.0f + t * 8.0f;
                w->left_eye_h = 17 - (int)(t * 13.0f);
                w->right_eye_h = w->left_eye_h;
            } else if (p < 0.85f) {
                // ¡GASP! Se despierta asustado con ojos enormes
                w->niko_y = 30.0f;
                w->left_eye_h = 21;
                w->right_eye_h = 21;
                w->left_eye_w = 13;
                w->right_eye_w = 13;
                w->gaze_x = 0.0f;
                w->gaze_y = 0.0f;
                snprintf(w->custom_status, sizeof(w->custom_status), "O_O !");
            } else {
                w->niko_y = 33.0f;
            }
            break;

        // 30: Bailecito rítmico acelerado
        case ANIM_TWERK_BOUNCE:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f + sinf(p * 28.0f) * 3.5f;
            w->time_offset_x = sinf(p * 20.0f) * 2.0f; // La hora baila con él
            break;

        // 31: Metrónomo humano al compás de los segundos
        case ANIM_CLOCK_TICK_SYNC:
            w->niko_x = 22.0f;
            w->niko_y = 33.0f;
            if (second % 2 == 0) {
                w->left_eye_off_y = -3;
                w->right_eye_off_y = 3;
            } else {
                w->left_eye_off_y = 3;
                w->right_eye_off_y = -3;
            }
            break;

        // 32: Fiesta del minuto exacto (:00)
        case ANIM_MINUTE_PARTY:
            w->niko_x = 22.0f;
            w->niko_y = 30.0f + sinf((float)now_ms * 0.015f) * 3.5f;
            w->render_mode = 2; // Arcos sonrientes
            w->time_offset_x = sinf((float)now_ms * 0.012f) * 2.0f;
            snprintf(w->custom_status, sizeof(w->custom_status), "MINUTO!!");
            break;

        default:
            w->niko_x = 20.0f;
            w->niko_y = 33.0f;
            break;
    }
}

// =============================================================================
// DIBUJO DE FORMAS AUXILIARES (CORAZON, ARCO SONRIENTE)
// =============================================================================
static void draw_heart(u8g2_t *u8, int cx, int cy)
{
    u8g2_DrawDisc(u8, cx - 2, cy - 2, 2, U8G2_DRAW_ALL);
    u8g2_DrawDisc(u8, cx + 2, cy - 2, 2, U8G2_DRAW_ALL);
    u8g2_DrawBox(u8, cx - 4, cy - 1, 9, 3);
    u8g2_DrawBox(u8, cx - 3, cy + 2, 7, 2);
    u8g2_DrawBox(u8, cx - 2, cy + 4, 5, 1);
    u8g2_DrawBox(u8, cx - 1, cy + 5, 3, 1);
    u8g2_DrawPixel(u8, cx, cy + 6);
}

static void draw_happy_arc(u8g2_t *u8, int cx, int cy)
{
    u8g2_DrawCircle(u8, cx, cy, 5, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT);
    u8g2_DrawCircle(u8, cx, cy + 1, 5, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT);
}

// =============================================================================
// RENDERIZADO VISUAL DE NIKO (CON FORMAS Y EXPRESIONES)
// =============================================================================
static void niko_render(u8g2_t *u8, const niko_world_t *w, int64_t now_ms)
{
    // Si está en modo invisible (desaparición mágica)
    if (w->render_mode == 4) return;

    int nx = (int)roundf(w->niko_x);
    int ny = (int)roundf(w->niko_y);
    int gx = (int)roundf(w->gaze_x);
    int gy = (int)roundf(w->gaze_y);

    int sep = 15;
    int left_cx = nx - (sep / 2);
    int right_cx = nx + (sep / 2);

    // 1. MODO NOCHE (Ojos serenos dormidos)
    if (w->is_sleeping) {
        u8g2_DrawRBox(u8, left_cx - 5, ny + 1, 11, 4, 2);
        u8g2_DrawRBox(u8, right_cx - 5, ny + 1, 11, 4, 2);
        return;
    }

    // 2. MODO ARCOS SONRIENTES ^ ^
    if (w->render_mode == 2) {
        draw_happy_arc(u8, left_cx, ny - 1);
        draw_happy_arc(u8, right_cx, ny - 1);
        u8g2_DrawBox(u8, left_cx - 4, ny + 5, 2, 1);
        u8g2_DrawBox(u8, right_cx + 3, ny + 5, 2, 1);
        return;
    }

    // 3. MODO CORAZONES PALPITANTES
    if (w->render_mode == 1) {
        int pulse = (sinf((float)now_ms * 0.010f) > 0.3f) ? -1 : 0;
        draw_heart(u8, left_cx, ny + pulse);
        draw_heart(u8, right_cx, ny + pulse);
        int float_y = 14 - (int)(((now_ms / 30) % 12));
        u8g2_DrawPixel(u8, nx, float_y);
        u8g2_DrawBox(u8, nx - 1, float_y - 1, 3, 1);
        return;
    }

    // 4. MODO DOS PUNTOS VERTICALES ":"
    if (w->render_mode == 3) {
        int dot_size = 5;
        u8g2_DrawRBox(u8, nx - 2, ny - 7, dot_size, dot_size, 2);
        u8g2_DrawRBox(u8, nx - 2, ny + 2, dot_size, dot_size, 2);
        return;
    }

    // 5. MODO NORMAL (Cápsulas geométricas con alturas/anchos individuales)
    int hl = w->left_eye_h;
    int hr = w->right_eye_h;
    int wl = w->left_eye_w;
    int wr = w->right_eye_w;

    int rl = (hl < 8) ? (hl / 2) : w->eye_r;
    int rr = (hr < 8) ? (hr / 2) : w->eye_r;
    if (rl < 1) rl = 1;
    if (rr < 1) rr = 1;

    int ly = ny + w->left_eye_off_y;
    int ry = ny + w->right_eye_off_y;

    u8g2_DrawRBox(u8, left_cx - (wl / 2) + gx, ly - (hl / 2) + gy, wl, hl, rl);
    u8g2_DrawRBox(u8, right_cx - (wr / 2) + gx, ry - (hr / 2) + gy, wr, hr, rr);
}

// =============================================================================
// RENDERIZADO DEL RELOJ MINIMALISTA APPLE
// =============================================================================
static void clock_render(u8g2_t *u8, const struct tm *t, const niko_world_t *w,
                         bool synced, bool wifi_ok, int64_t now_ms)
{
    // 1. FECHA SUPERIOR (ASCII puro, fuente limpia)
    char date_buf[24];
    snprintf(date_buf, sizeof(date_buf), "%s  %02d %s",
             D_NAMES[t->tm_wday % 7],
             t->tm_mday,
             M_NAMES[t->tm_mon % 12]);

    u8g2_SetFont(u8, u8g2_font_helvR08_tr);
    u8g2_DrawStr(u8, 8, 10, date_buf);

    // Indicador WiFi minimalista en la esquina superior derecha
    if (synced) {
        u8g2_DrawBox(u8, 122, 3, 2, 2);
    } else if (wifi_ok) {
        if ((now_ms / 300) % 2 == 0) u8g2_DrawBox(u8, 122, 3, 2, 2);
    } else {
        if ((now_ms / 500) % 2 == 0) u8g2_DrawFrame(u8, 121, 2, 4, 4);
    }

    // 2. HORA PRINCIPAL (Free Universal Bold 17 - Estilo Apple)
    u8g2_SetFont(u8, u8g2_font_fub17_tr);

    int base_time_x = 48 + (int)roundf(w->time_offset_x);
    int base_time_y = 38 + (int)roundf(w->time_offset_y);

    if (w->split_colon) {
        // Horas y minutos separados para que NIKO actúe como ":"
        char h_str[4];
        char m_str[4];
        snprintf(h_str, sizeof(h_str), "%02d", t->tm_hour);
        snprintf(m_str, sizeof(m_str), "%02d", t->tm_min);

        u8g2_DrawStr(u8, base_time_x - 18, base_time_y, h_str);
        u8g2_DrawStr(u8, base_time_x + 20, base_time_y, m_str);

        // Segundos garantizados a la derecha sin solapamiento
        char sec_buf[4];
        snprintf(sec_buf, sizeof(sec_buf), "%02d", t->tm_sec);
        u8g2_SetFont(u8, u8g2_font_helvR08_tr);
        u8g2_DrawStr(u8, base_time_x + 46, base_time_y - 8 + (int)w->sec_offset_y, sec_buf);

    } else {
        // Bloque de hora normal
        char time_str[8];
        snprintf(time_str, sizeof(time_str), "%02d:%02d", t->tm_hour, t->tm_min);
        u8g2_DrawStr(u8, base_time_x, base_time_y, time_str);

        // Ancho exacto calculado matemáticamente (CERO SOLAPAMIENTO)
        uint16_t time_w = u8g2_GetStrWidth(u8, time_str);

        int sec_x = base_time_x + time_w + 5;
        int sec_y = base_time_y - 10 + (int)w->sec_offset_y;

        char sec_buf[4];
        snprintf(sec_buf, sizeof(sec_buf), "%02d", t->tm_sec);

        // Cápsula minimalista alrededor de los segundos
        u8g2_DrawRFrame(u8, sec_x, sec_y, 16, 11, 2);
        u8g2_SetFont(u8, u8g2_font_helvR08_tr);
        u8g2_DrawStr(u8, sec_x + 2, sec_y + 9, sec_buf);
    }

    // 3. BARRA HORIZONTAL INFERIOR SUTIL (Ritmo continuo de 60 segundos)
    u8g2_DrawHLine(u8, 8, 48, 112);
    int bead_x = 8 + (t->tm_sec * 109) / 59;
    if (bead_x > 117) bead_x = 117;
    u8g2_DrawBox(u8, bead_x, 47, 4, 3);

    // 4. PIE DE PANTALLA: MENSAJE CÁLIDO O ESTADO DE LA ANIMACIÓN
    const char *status_str = "HOLA";
    if (w->custom_status[0] != '\0') {
        // Si hay una exclamación cansona activa (ACHOO!, NOPE, TOQUE!, etc.)
        status_str = w->custom_status;
    } else if (is_night_time(t->tm_hour, NIGHT_START_HOUR, NIGHT_END_HOUR)) {
        status_str = "Z z z   NOCHE";
    } else if (t->tm_hour < 12) {
        status_str = "BUEN DIA";
    } else if (t->tm_hour < 19) {
        status_str = "BUENA TARDE";
    } else {
        status_str = "BUENA NOCHE";
    }

    u8g2_SetFont(u8, u8g2_font_helvR08_tr);
    uint16_t sw = u8g2_GetStrWidth(u8, status_str);
    int sx = (128 - sw) / 2;
    u8g2_DrawStr(u8, sx, 60, status_str);
}

// =============================================================================
// PROGRAMA PRINCIPAL (ESP32-C6)
// =============================================================================
void app_main(void)
{
    ESP_LOGI(TAG, "Iniciando NIKO con 33 animaciones cansonas...");

    // 1. Configurar zona horaria de Colombia (UTC-5) de inmediato
    setenv("TZ", TIMEZONE_POSIX, 1);
    tzset();

    // 2. Iniciar pantalla OLED
    if (!oled_init()) {
        ESP_LOGE(TAG, "Fallo al inicializar pantalla OLED en SDA=%d, SCL=%d",
                 OLED_PIN_SDA, OLED_PIN_SCL);
    }

    u8g2_t *u8 = oled_get_u8g2();

    // 3. Animación de arranque
    for (int h = 2; h <= 18; h += 2) {
        oled_clear();
        u8g2_SetDrawColor(u8, 1);
        int r = (h < 8) ? (h / 2) : 4;
        u8g2_DrawRBox(u8, 15, 32 - (h / 2), 11, h, r);
        u8g2_DrawRBox(u8, 31, 32 - (h / 2), 11, h, r);

        u8g2_SetFont(u8, u8g2_font_fub17_tr);
        u8g2_DrawStr(u8, 54, 34, "NIKO");
        u8g2_SetFont(u8, u8g2_font_helvR08_tr);
        u8g2_DrawStr(u8, 56, 47, "COLOMBIA");

        oled_flush();
        vTaskDelay(pdMS_TO_TICKS(25));
    }

    vTaskDelay(pdMS_TO_TICKS(300));

    // 4. Iniciar WiFi y sincronización SNTP
    wifi_sntp_init();

    // 5. Inicializar mundo interactivo de NIKO
    niko_world_t world;
    world_init(&world);

    bool is_night = false;

    // 6. BUCLE ULTRA RÁPIDO (~45 FPS, retardo de 12 ms)
    while (1) {
        int64_t now_ms = esp_timer_get_time() / 1000;

        struct tm timeinfo;
        bool valid = get_local_time(&timeinfo);

        if (!valid) {
            // Valores por defecto de Colombia mientras conecta con el servidor NTP
            timeinfo.tm_hour = 22;
            timeinfo.tm_min  = 6;
            timeinfo.tm_sec  = (int)((now_ms / 1000) % 60);
            timeinfo.tm_mday = 17;
            timeinfo.tm_mon  = 10;
            timeinfo.tm_year = 126;
            timeinfo.tm_wday = 2;
        }

        // Control de brillo nocturno automático según configuración en config.h
        bool should_night = is_night_time(timeinfo.tm_hour, NIGHT_START_HOUR, NIGHT_END_HOUR);
        if (should_night != is_night) {
            is_night = should_night;
            oled_set_contrast(is_night ? BRIGHTNESS_NIGHT : BRIGHTNESS_DAY);
            ESP_LOGI(TAG, "Brillo: %s (%d)", is_night ? "NOCTURNO" : "DIURNO",
                     is_night ? BRIGHTNESS_NIGHT : BRIGHTNESS_DAY);
        }

        // Actualizar el motor de vida y las 33 animaciones cansonas
        world_update(&world, now_ms, timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec, is_night);

        // Renderizar escena unificada
        oled_clear();
        u8g2_SetDrawColor(u8, 1);

        niko_render(u8, &world, now_ms);
        clock_render(u8, &timeinfo, &world, sntp_is_synced(), wifi_is_connected(), now_ms);

        // Volcar búfer al display OLED
        oled_flush();

        // 12 ms = ~45 FPS reales (suavidad líquida sin saltos)
        vTaskDelay(pdMS_TO_TICKS(12));
    }
}
