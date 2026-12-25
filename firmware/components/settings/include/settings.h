#pragma once
/* What makes this box this box. Written by the wizard over USB (docs/PROTOCOL.md). */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "frame.h"

#define SETTINGS_WIFI_MAX 4

typedef enum { DUO_MODE_EASY, DUO_MODE_WIFI, DUO_MODE_LONG } duo_mode_t;

typedef struct {
    char ssid[33];
    char password[65];
} settings_wifi_t;

typedef struct {
    bool paired; /* false: secret and box are not set yet */
    uint8_t secret[FRAME_SECRET_BYTES];
    duo_box_t box;
    duo_mode_t mode;
    int wifi_count;
    settings_wifi_t wifi[SETTINGS_WIFI_MAX];
    char broker_uri[128]; /* empty: default broker */
    char broker_user[64];
    char broker_password[64];
    uint8_t volume; /* percent */
} settings_t;

esp_err_t settings_init(void);
void settings_get(settings_t *out);
/* All or nothing. */
esp_err_t settings_save(const settings_t *in);
/* Answers USB commands in the background. `on_change` runs after new settings are saved. */
esp_err_t settings_usb_start(void (*on_change)(bool new_pairing));
