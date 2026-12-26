/* TalkieTalkie Duo. For now with a loopback instead of a second box (#17 connects the real paths). */

#include "app.h"
#include "board.h"
#include "esp_app_desc.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "loopback.h"
#include "mailbox.h"
#include "router.h"
#include "settings.h"
#include "voice.h"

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

void app_main(void)
{
    ESP_LOGI("duo", "TalkieTalkie Duo %s", esp_app_get_description()->version);
    ESP_ERROR_CHECK(settings_init());
    ESP_ERROR_CHECK(board_init());
    ESP_ERROR_CHECK(open_mailbox() ? ESP_OK : ESP_FAIL);

    static const uint8_t NO_SECRET[FRAME_SECRET_BYTES];
    static frame_keys_t keys;
    static const duo_link_t *links[1];
    static router_config_t router = {
        .keys = &keys, .allowed = ROUTER_EASY, .links = links, .link_count = 1, .now_ms = now_ms,
    };
    frame_derive_keys(NO_SECRET, DUO_BOX_A, &keys);
    links[0] = loopback_link(NO_SECRET);
    ESP_ERROR_CHECK(router_start(&router) ? ESP_OK : ESP_ERR_NO_MEM);

    xTaskCreate(router_task, "router", 8192, NULL, 4, NULL);
    xTaskCreate(app_task, "app", 8192, &keys, 5, NULL);
}
