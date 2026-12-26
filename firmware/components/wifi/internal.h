#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Whoever steers the connection to a router holds it: joining, testing or the hotspot. */
bool wifi_take(uint32_t wait_ms);
void wifi_give(void);
/* Leaves the current network and joins this one. NULL or an error code from docs/PROTOCOL.md.
 * Takes up to 15 s. Only between wifi_take() and wifi_give(). */
const char *wifi_join(const char *ssid, const char *password);
