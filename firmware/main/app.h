#pragma once
/* What people see and hear: keys, light and sound. */

#include "frame.h"

/* Runs forever. `keys` is NULL while the box is not set up. */
void app_run(const frame_keys_t *keys);
