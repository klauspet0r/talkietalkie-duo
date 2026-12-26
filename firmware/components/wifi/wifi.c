#include "wifi.h"

#include <string.h>

#include "esp_event.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "internal.h"
#include "settings.h"

#define JOIN_MS      15000
#define PAUSE_MS     5000 /* no saved network around: 5 s, doubling up to 1 min */
#define PAUSE_MAX_MS 60000

#define ONLINE BIT0 /* has an address */
#define DOWN   BIT1 /* not joined, or lost */

static EventGroupHandle_t s_events;
static SemaphoreHandle_t s_steering;
static volatile bool s_joined; /* maybe still without an address */
static volatile uint8_t s_reason;

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupClearBits(s_events, DOWN);
        xEventGroupSetBits(s_events, ONLINE);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        s_joined = true;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_reason = ((wifi_event_sta_disconnected_t *)data)->reason;
        s_joined = false;
        xEventGroupClearBits(s_events, ONLINE);
        xEventGroupSetBits(s_events, DOWN);
    }
}

bool wifi_take(uint32_t wait_ms)
{
    return xSemaphoreTake(s_steering, pdMS_TO_TICKS(wait_ms)) == pdTRUE;
}

void wifi_give(void)
{
    xSemaphoreGive(s_steering);
}

bool wifi_connected(void)
{
    return s_events && (xEventGroupGetBits(s_events) & ONLINE);
}

static const char *why(uint8_t reason)
{
    switch (reason) {
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY: /* a password, but the network is open, or the reverse */
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        return "wrong_password";
    default:
        return "not_found";
    }
}

const char *wifi_join(const char *ssid, const char *password)
{
    if (s_joined) {
        xEventGroupClearBits(s_events, DOWN);
        esp_wifi_disconnect();
        xEventGroupWaitBits(s_events, DOWN, pdFALSE, pdFALSE, pdMS_TO_TICKS(1000));
    }

    wifi_config_t config = {
        .sta = {
            .threshold.authmode = password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN,
            .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
            .pmf_cfg.capable = true,
            .scan_method = WIFI_ALL_CHANNEL_SCAN, /* the strongest of several access points */
        },
    };
    memcpy(config.sta.ssid, ssid, strnlen(ssid, sizeof(config.sta.ssid)));
    memcpy(config.sta.password, password, strnlen(password, sizeof(config.sta.password)));
    if (esp_wifi_set_config(WIFI_IF_STA, &config) != ESP_OK) return "not_found";

    int64_t end = esp_timer_get_time() + JOIN_MS * 1000LL;
    const char *error = "not_found";
    for (int attempt = 0; attempt < 2; attempt++) { /* a single refusal can be bad reception */
        int64_t left_ms = (end - esp_timer_get_time()) / 1000;
        if (left_ms <= 0) break;
        xEventGroupClearBits(s_events, DOWN | ONLINE);
        if (esp_wifi_connect() != ESP_OK) break;
        EventBits_t bits = xEventGroupWaitBits(s_events, DOWN | ONLINE, pdFALSE, pdFALSE, pdMS_TO_TICKS(left_ms));
        if (bits & ONLINE) return NULL;
        if (!(bits & DOWN)) {
            if (s_joined) error = "no_address";
            esp_wifi_disconnect();
            break;
        }
        if (s_reason == WIFI_REASON_NO_AP_FOUND) break;
        /* The second refusal often only says that it failed, so it does not replace a better reason. */
        const char *reason = why(s_reason);
        if (strcmp(reason, "not_found") != 0) error = reason;
    }
    return error;
}

const char *wifi_test(const char *ssid)
{
    settings_t settings;
    settings_get(&settings);
    if (!s_events || settings.mode == DUO_MODE_EASY || !wifi_take(10000)) return "not_ready";

    wifi_ap_record_t now;
    const char *error = "unknown_wifi";
    if (wifi_connected() && esp_wifi_sta_get_ap_info(&now) == ESP_OK && strcmp((char *)now.ssid, ssid) == 0) {
        error = NULL;
    } else {
        for (int i = 0; i < settings.wifi_count; i++) {
            if (strcmp(settings.wifi[i].ssid, ssid) == 0) error = wifi_join(ssid, settings.wifi[i].password);
        }
    }
    wifi_give();
    return error;
}

static void join_any(void)
{
    settings_t settings;
    settings_get(&settings);
    for (int i = 0; i < settings.wifi_count; i++) {
        wifi_take(portMAX_DELAY);
        if (!wifi_connected()) wifi_join(settings.wifi[i].ssid, settings.wifi[i].password);
        wifi_give();
        if (wifi_connected()) return;
        vTaskDelay(pdMS_TO_TICKS(100)); /* let a test or the hotspot go first */
    }
}

static void join_task(void *arg)
{
    uint32_t pause = PAUSE_MS;
    while (true) {
        if (!wifi_connected()) join_any();
        if (wifi_connected()) {
            pause = PAUSE_MS;
            xEventGroupWaitBits(s_events, DOWN, pdFALSE, pdFALSE, portMAX_DELAY);
        } else {
            vTaskDelay(pdMS_TO_TICKS(pause));
            pause = pause * 2 > PAUSE_MAX_MS ? PAUSE_MAX_MS : pause * 2;
        }
    }
}

esp_err_t wifi_start(bool join)
{
    s_steering = xSemaphoreCreateMutex();
    s_events = xEventGroupCreate();
    if (!s_steering || !s_events) return ESP_ERR_NO_MEM;

    esp_err_t err = esp_netif_init();
    if (err == ESP_OK) err = esp_event_loop_create_default();
    if (err != ESP_OK) return err;
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&config);
    if (err == ESP_OK) err = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL);
    if (err == ESP_OK) err = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL);
    if (err == ESP_OK) err = esp_wifi_set_storage(WIFI_STORAGE_RAM); /* settings are the only copy */
    if (err == ESP_OK) err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err == ESP_OK) err = esp_wifi_start();
    if (err == ESP_OK) err = esp_wifi_set_ps(WIFI_PS_NONE); /* a sleeping radio misses ESP-NOW */
    if (err != ESP_OK || !join) return err;
    return xTaskCreate(join_task, "wifi_join", 6144, NULL, 4, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
