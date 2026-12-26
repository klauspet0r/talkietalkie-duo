#pragma once
/* The chip's Wi-Fi: saved networks, and a phone hotspot for adding one. */

#include <stdbool.h>

#include "esp_err.h"

/* Switches the radio on, which ESP-NOW needs too. With `join` it also keeps joining whichever saved
 * network is around. Needs settings_init() first. */
esp_err_t wifi_start(bool join);
/* Joined, with an address. */
bool wifi_connected(void);
/* For settings_usb_wifi_test(). Blocks for up to 25 s. */
const char *wifi_test(const char *ssid);

/* Hotspot `Talkie-XXXX` with a setup page. Closes after 5 minutes or once a network was added.
 * Only for boxes that use Wi-Fi: call it after wifi_start(true). */
void wifi_hotspot_open(void);
bool wifi_hotspot_is_open(void);
