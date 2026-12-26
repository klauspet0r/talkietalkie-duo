#include "board.h"

#include "internal.h"

esp_err_t board_init(void)
{
    i2c_master_bus_config_t config = {
        .i2c_port = BOARD_I2C_PORT,
        .sda_io_num = 11,
        .scl_io_num = 10,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    esp_err_t err = i2c_new_master_bus(&config, &bus);
    if (err == ESP_OK) err = light_init();
    if (err == ESP_OK) err = expander_init(bus);
    if (err == ESP_OK) err = audio_init(bus);
    return err;
}
