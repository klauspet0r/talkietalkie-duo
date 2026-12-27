#pragma once

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#define BOARD_I2C_PORT I2C_NUM_0

esp_err_t audio_init(i2c_master_bus_handle_t bus);
esp_err_t light_init(void);

/* The TCA9555 port expander: three keys and the switch of the loudspeaker amplifier. */
esp_err_t expander_init(i2c_master_bus_handle_t bus);
esp_err_t expander_amplifier(bool on);
