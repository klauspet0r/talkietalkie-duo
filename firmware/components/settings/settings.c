#include "settings.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"

/* One single value: NVS replaces it completely or not at all, also if the power fails.
 * Use a new name whenever settings_t changes. */
#define NAMESPACE "settings"
#define KEY       "v1"

static SemaphoreHandle_t s_lock;
static settings_t s_settings;

esp_err_t settings_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) return ESP_ERR_NO_MEM;

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        err = nvs_flash_erase();
        if (err == ESP_OK) err = nvs_flash_init();
    }
    if (err != ESP_OK) return err;

    nvs_handle_t nvs;
    size_t size = sizeof(s_settings);
    err = nvs_open(NAMESPACE, NVS_READONLY, &nvs);
    if (err == ESP_OK) {
        err = nvs_get_blob(nvs, KEY, &s_settings, &size);
        nvs_close(nvs);
    }
    if (err != ESP_OK || size != sizeof(s_settings)) {
        s_settings = (settings_t){.box = DUO_BOX_A, .mode = DUO_MODE_EASY, .volume = 70};
    }
    return ESP_OK;
}

void settings_get(settings_t *out)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *out = s_settings;
    xSemaphoreGive(s_lock);
}

esp_err_t settings_save(const settings_t *in)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(NAMESPACE, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_blob(nvs, KEY, in, sizeof(*in));
        if (err == ESP_OK) err = nvs_commit(nvs);
        nvs_close(nvs);
    }
    if (err == ESP_OK) s_settings = *in;
    xSemaphoreGive(s_lock);
    return err;
}
