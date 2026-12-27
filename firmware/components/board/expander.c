#include "board.h"
#include "internal.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define ADDRESS       0x20
#define REG_INPUT_1   0x01
#define REG_OUTPUT_0  0x02
#define REG_OUTPUT_1  0x03
#define REG_CONFIG_0  0x06
#define REG_CONFIG_1  0x07
#define TIMEOUT_MS    100
#define POLL_MS       10

/* Port 1: bit 0 amplifier, bits 1 to 3 keys K1 to K3 (0 = pressed) */
#define AMPLIFIER     0x01
#define KEYS          0x0E

static i2c_master_dev_handle_t s_device;
static volatile uint8_t s_down; /* bit 0 to 2: K1 to K3 */

static esp_err_t write_register(uint8_t reg, uint8_t value)
{
    uint8_t data[] = {reg, value};
    return i2c_master_transmit(s_device, data, sizeof(data), TIMEOUT_MS);
}

esp_err_t expander_amplifier(bool on)
{
    return write_register(REG_OUTPUT_1, on ? 0xFF : 0xFF & ~AMPLIFIER);
}

/* A key counts once two readings, 10 ms apart, agree. */
static void keys_task(void *arg)
{
    uint8_t last = 0;
    while (true) {
        uint8_t reg = REG_INPUT_1, value;
        if (i2c_master_transmit_receive(s_device, &reg, 1, &value, 1, TIMEOUT_MS) == ESP_OK) {
            uint8_t down = (~value & KEYS) >> 1;
            s_down = (s_down & (down ^ last)) | (down & ~(down ^ last));
            last = down;
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

bool board_key_down(board_key_t key)
{
    return s_down >> key & 1;
}

esp_err_t expander_init(i2c_master_bus_handle_t bus)
{
    i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = ADDRESS,
        .scl_speed_hz = 400000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &config, &s_device);
    /* Levels first, then directions: the amplifier must not switch on for a moment. */
    if (err == ESP_OK) err = write_register(REG_OUTPUT_0, 0xFF);
    if (err == ESP_OK) err = expander_amplifier(false);
    if (err == ESP_OK) err = write_register(REG_CONFIG_0, 0x00);
    if (err == ESP_OK) err = write_register(REG_CONFIG_1, KEYS);
    if (err != ESP_OK) return err;
    return xTaskCreate(keys_task, "keys", 3072, NULL, 6, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
