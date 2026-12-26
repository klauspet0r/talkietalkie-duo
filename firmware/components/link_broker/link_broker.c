#include "link_broker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mqtt_client.h"

#define DEFAULT_URI "mqtts://broker.hivemq.com:8883"
#define SEND_MS     60000 /* until the broker has confirmed a full message */

static const char *TAG = "broker";

static const frame_keys_t *s_keys;
static const char *s_uri, *s_user, *s_password;
static duo_link_rx_cb s_on_frame;
static void *s_ctx;

static esp_mqtt_client_handle_t s_client;
static SemaphoreHandle_t s_changed;     /* given whenever one of the next two changes */
static volatile bool s_subscribed;
static volatile int s_published = -1;   /* the last message the broker confirmed */
static char s_inbox[48], s_outbox[48];

/* A frame arrives in pieces. Only used in the MQTT client's task. */
static uint8_t *s_frame;
static size_t s_frame_len, s_have;

static void drop_frame(void)
{
    free(s_frame);
    s_frame = NULL;
    s_frame_len = s_have = 0;
}

static void on_piece(const esp_mqtt_event_t *event)
{
    if (event->current_data_offset == 0) {
        drop_frame();
        if (event->total_data_len < FRAME_HEADER_BYTES + FRAME_TAG_BYTES
            || event->total_data_len > FRAME_MAX_BYTES) return;
        s_frame = malloc(event->total_data_len);
        s_frame_len = event->total_data_len;
    }
    if (!s_frame) return;
    if (event->data_len < 0 || (size_t)event->current_data_offset != s_have
        || (size_t)event->data_len > s_frame_len - s_have) {
        drop_frame();
        return;
    }
    memcpy(s_frame + s_have, event->data, event->data_len);
    s_have += event->data_len;
    if (s_have == s_frame_len) {
        s_on_frame(DUO_PATH_BROKER, s_frame, s_frame_len, s_ctx);
        drop_frame();
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    const esp_mqtt_event_t *event = data;
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        /* Always, because brokers forget sessions. */
        esp_mqtt_client_subscribe_single(s_client, s_inbox, 1);
        break;
    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "Connected");
        s_subscribed = true;
        break;
    case MQTT_EVENT_DISCONNECTED:
        s_subscribed = false;
        drop_frame();
        xSemaphoreGive(s_changed);
        break;
    case MQTT_EVENT_PUBLISHED:
        s_published = event->msg_id;
        xSemaphoreGive(s_changed);
        break;
    case MQTT_EVENT_DATA:
        on_piece(event);
        break;
    default:
        break;
    }
}

static bool broker_ready(void)
{
    return s_subscribed;
}

static bool broker_send(const uint8_t *frame, size_t len)
{
    s_published = -1;
    int id = esp_mqtt_client_publish(s_client, s_outbox, (const char *)frame, len, 1, 0);
    if (id < 0) return false;
    TickType_t start = xTaskGetTickCount();
    while (s_published != id) {
        TickType_t waited = xTaskGetTickCount() - start;
        if (!s_subscribed || waited >= pdMS_TO_TICKS(SEND_MS)) return false;
        xSemaphoreTake(s_changed, pdMS_TO_TICKS(SEND_MS) - waited);
    }
    return true;
}

static bool broker_start(duo_link_rx_cb on_frame, void *ctx)
{
    s_on_frame = on_frame;
    s_ctx = ctx;
    s_changed = xSemaphoreCreateBinary();
    if (!s_changed) return false;

    char topic[33], client_id[32];
    for (int i = 0; i < 16; i++) sprintf(topic + 2 * i, "%02x", s_keys->topic[i]);
    char me = s_keys->me, other = me == DUO_BOX_A ? DUO_BOX_B : DUO_BOX_A;
    snprintf(s_inbox, sizeof(s_inbox), "ttd1/%s/%c", topic, me);
    snprintf(s_outbox, sizeof(s_outbox), "ttd1/%s/%c", topic, other);
    snprintf(client_id, sizeof(client_id), "ttd-%.16s-%c", topic, me);

    esp_mqtt_client_config_t config = {
        .broker.address.uri = s_uri[0] ? s_uri : DEFAULT_URI,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials = {
            .client_id = client_id,
            .username = s_user[0] ? s_user : NULL,
            .authentication.password = s_password[0] ? s_password : NULL,
        },
        .session = {
            .protocol_ver = MQTT_PROTOCOL_V_3_1_1,
            .disable_clean_session = true,
            .keepalive = 60,
        },
        .network.reconnect_timeout_ms = 5000,
        .buffer.size = 4096,
    };
    s_client = esp_mqtt_client_init(&config);
    return s_client && esp_mqtt_client_register_event(s_client, MQTT_EVENT_ANY, on_event, NULL) == ESP_OK
        && esp_mqtt_client_start(s_client) == ESP_OK;
}

static void broker_stop(void)
{
    esp_mqtt_client_destroy(s_client);
    s_client = NULL;
    s_subscribed = false;
    drop_frame();
}

const duo_link_t *link_broker(const frame_keys_t *keys, const char *uri, const char *user, const char *password)
{
    static const duo_link_t link = {DUO_PATH_BROKER, broker_start, broker_ready, broker_send, broker_stop};
    s_keys = keys;
    s_uri = uri;
    s_user = user;
    s_password = password;
    return &link;
}
