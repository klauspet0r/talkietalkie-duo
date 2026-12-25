#pragma once
/* Everything soldered to the Waveshare ESP32-S3-AUDIO-Board. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t board_init(void);

/* 32 kHz, mono, 16 bit. Recording and playing never overlap. */
esp_err_t board_record_start(void);
esp_err_t board_record_read(int16_t *pcm, size_t samples); /* blocks */
esp_err_t board_record_stop(void);
esp_err_t board_play_start(void);
esp_err_t board_play_write(const int16_t *pcm, size_t samples); /* blocks */
esp_err_t board_play_stop(void);
esp_err_t board_volume(uint8_t percent);

typedef enum { BOARD_K1, BOARD_K2, BOARD_K3 } board_key_t;
bool board_key_down(board_key_t key); /* debounced */

/* Patterns are listed in docs/ARCHITECTURE.md. They run by themselves until changed. */
typedef enum {
    LIGHT_IDLE,
    LIGHT_RECORDING,
    LIGHT_PLAYING, /* follows board_light_level() */
    LIGHT_SENDING_RADIO,
    LIGHT_SENDING_LAN,
    LIGHT_SENDING_BROKER,
    LIGHT_NEW_MESSAGE,
    LIGHT_UNDELIVERED,
    LIGHT_HOTSPOT,
    LIGHT_ERROR,
} board_light_t;

void board_light(board_light_t pattern);
void board_light_level(uint8_t percent);
