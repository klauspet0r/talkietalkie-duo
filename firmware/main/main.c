/* TalkieTalkie Duo: starts everything the chosen mode needs. */

#include <string.h>

#include "app.h"
#include "board.h"
#include "esp_app_desc.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "link_broker.h"
#include "link_lan.h"
#include "link_radio.h"
#include "mailbox.h"
#include "nvs.h"
#include "router.h"
#include "settings.h"
#include "voice.h"
#include "wifi.h"

_Static_assert(VOICE_MAX_BYTES + FRAME_HEADER_BYTES + FRAME_TAG_BYTES <= FRAME_MAX_BYTES,
               "a full message must fit into one frame");

static uint64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static bool open_mailbox(void)
{
    const esp_vfs_littlefs_conf_t config = {
        .base_path = "/mailbox",
        .partition_label = "mailbox",
        .format_if_mount_failed = true, /* the first start */
    };
    return esp_vfs_littlefs_register(&config) == ESP_OK && mailbox_init("/mailbox");
}

/* The mailbox belongs to one pairing. The mark is written after clearing it, so if the power fails in
 * between, the next start clears it again. Old message numbers would make this box confirm and drop
 * the first messages of the new pair. */
static esp_err_t clear_mailbox_after_new_pairing(const frame_keys_t *keys)
{
    nvs_handle_t nvs;
    esp_err_t err = nvs_open("app", NVS_READWRITE, &nvs);
    if (err != ESP_OK) return err;
    uint8_t mark[sizeof(keys->lan) + 1], stored[sizeof(mark)];
    memcpy(mark, keys->lan, sizeof(keys->lan));
    mark[sizeof(keys->lan)] = keys->me;
    size_t len = sizeof(stored);
    if (nvs_get_blob(nvs, "mailbox", stored, &len) != ESP_OK || len != sizeof(mark) || memcmp(stored, mark, len) != 0) {
        err = mailbox_reset() ? nvs_set_blob(nvs, "mailbox", mark, sizeof(mark)) : ESP_FAIL;
        if (err == ESP_OK) err = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return err;
}

static void on_new_settings(bool new_pairing)
{
    (void)new_pairing; /* noticed at the next start */
    esp_restart();
}

static void router_task(void *arg)
{
    while (true) {
        router_step();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

static void app_task(void *arg)
{
    app_run(arg);
    vTaskDelete(NULL);
}

static void start_app(const frame_keys_t *keys)
{
    xTaskCreate(app_task, "app", 8192, (void *)keys, 5, NULL);
}

void app_main(void)
{
    ESP_LOGI("duo", "TalkieTalkie Duo %s", esp_app_get_description()->version);
    ESP_ERROR_CHECK(settings_init());
    settings_usb_wifi_test(wifi_test);
    ESP_ERROR_CHECK(settings_usb_start(on_new_settings));
    ESP_ERROR_CHECK(board_init());
    ESP_ERROR_CHECK(open_mailbox() ? ESP_OK : ESP_FAIL);

    static settings_t settings; /* the links keep using it */
    settings_get(&settings);
    if (!settings.paired) {
        start_app(NULL);
        return;
    }

    static frame_keys_t keys;
    static const duo_link_t *links[3];
    static const unsigned ALLOWED[] = {
        [DUO_MODE_EASY] = ROUTER_EASY, [DUO_MODE_WIFI] = ROUTER_WIFI, [DUO_MODE_LONG] = ROUTER_LONG,
    };
    static router_config_t router = {.keys = &keys, .links = links, .link_count = 3, .now_ms = now_ms};
    ESP_ERROR_CHECK(frame_derive_keys(settings.secret, settings.box, &keys) ? ESP_OK : ESP_FAIL);
    ESP_ERROR_CHECK(clear_mailbox_after_new_pairing(&keys));
    ESP_ERROR_CHECK(wifi_start(settings.mode != DUO_MODE_EASY));

    links[0] = link_lan(&keys, wifi_connected);
    links[1] = link_radio(&keys);
    links[2] = link_broker(&keys, settings.broker_uri, settings.broker_user, settings.broker_password);
    router.allowed = ALLOWED[settings.mode];
    ESP_ERROR_CHECK(router_start(&router) ? ESP_OK : ESP_ERR_NO_MEM);
    xTaskCreate(router_task, "router", 8192, NULL, 4, NULL);
    start_app(&keys);
}
