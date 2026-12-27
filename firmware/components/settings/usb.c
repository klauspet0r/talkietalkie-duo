#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/platform_util.h"
#include "usb_commands.h"

#define PREFIX "TTD "

static void (*s_on_change)(bool new_pairing);

static void answer(const char *json)
{
    /* One single write, on a line of its own, so that log output cannot get in between. */
    char *line;
    int len = asprintf(&line, "\n" PREFIX "%s\n", json);
    if (len < 0) return;
    usb_serial_jtag_write_bytes(line, len, pdMS_TO_TICKS(1000));
    usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(1000));
    free(line);
}

static void run(char *line)
{
    if (strncmp(line, PREFIX, strlen(PREFIX)) != 0) return;
    usb_result_t result;
    char *json = usb_command(line + strlen(PREFIX), &result);
    if (json) answer(json);
    free(json);
    if (result != USB_UNCHANGED && s_on_change) s_on_change(result == USB_NEW_PAIRING);
}

static void usb_task(void *arg)
{
    static char line[USB_LINE_MAX + 1];
    size_t len = 0;
    bool too_long = false;
    while (true) {
        char c;
        if (usb_serial_jtag_read_bytes(&c, 1, portMAX_DELAY) != 1) continue;
        if (c == '\n' || c == '\r') {
            line[len] = '\0';
            if (too_long) answer("{\"ok\":false,\"error\":\"bad_request\"}");
            else run(line);
            mbedtls_platform_zeroize(line, sizeof(line));
            len = 0;
            too_long = false;
        } else if (len < USB_LINE_MAX) {
            line[len++] = c;
        } else {
            too_long = true;
        }
    }
}

esp_err_t settings_usb_start(void (*on_change)(bool new_pairing))
{
    s_on_change = on_change;
    usb_serial_jtag_driver_config_t config = {.tx_buffer_size = 2 * USB_LINE_MAX, .rx_buffer_size = USB_LINE_MAX};
    esp_err_t err = usb_serial_jtag_driver_install(&config);
    if (err != ESP_OK) return err;
    usb_serial_jtag_vfs_use_driver(); /* log output goes through the same driver */
    return xTaskCreate(usb_task, "usb", 8192, NULL, 3, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
