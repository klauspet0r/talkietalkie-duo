/* Two boxes find each other like this: a box that is joined to a Wi-Fi is tied to the channel of
 * its router and stays there. A box that is not goes through all channels until the other one
 * answers, stays on that channel, and looks again when it hears nothing any more.
 *
 * Times and sizes are starting values until the spikes #3 and #4 have measured them. */

#include "link_radio.h"

#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_now.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "transfer.h"

#define ANSWER_MS      40    /* for a status after a single packet */
#define STATUS_MS      250   /* for a status after many packets */
#define STATUS_TRIES   10
#define QUIET_MS       60    /* a pause in the middle of a frame: report what is missing */
#define TRANSFER_MS    60000
#define LOST_IN_A_ROW  30    /* packets nobody acknowledged */
#define CHECK_MS       30000 /* look for the other box this often */
#define CONTACT_MS     60000 /* heard from it recently enough */
#define QUEUE_PACKETS  32

typedef struct {
    uint8_t from[ESP_NOW_ETH_ALEN];
    uint16_t len;
    uint8_t data[RADIO_PACKET];
} packet_t;

static const char *TAG = "radio";
static const uint8_t EVERYONE[ESP_NOW_ETH_ALEN] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

static const frame_keys_t *s_keys;
static duo_link_rx_cb s_on_frame;
static void *s_ctx;
static QueueHandle_t s_received;
static SemaphoreHandle_t s_sending;     /* one frame at a time */
static SemaphoreHandle_t s_air;         /* one packet at a time: send, then wait for its result */
static SemaphoreHandle_t s_sent;        /* the result is in s_sent_ok */
static volatile bool s_sent_ok;
static bool s_started;

/* Where the other box is, learned from an authenticated frame */
static portMUX_TYPE s_other_lock = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_other[ESP_NOW_ETH_ALEN];
static bool s_other_known;
static volatile int64_t s_heard_at;
static volatile uint8_t s_channel = 1;

/* The frame being sent */
static portMUX_TYPE s_status_lock = portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t s_status;      /* a status has arrived */
static transfer_t s_current;
static uint8_t s_arrived[RADIO_BITS];

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

/* ---- Packets ---- */

static void on_sent(const esp_now_send_info_t *info, esp_now_send_status_t status)
{
    s_sent_ok = status == ESP_NOW_SEND_SUCCESS;
    xSemaphoreGive(s_sent);
}

static void on_received(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    /* Runs in the Wi-Fi task: sort out strangers and copy, nothing else. */
    if (len <= RADIO_HEADER || len > RADIO_PACKET || memcmp(data, s_keys->radio, sizeof(s_keys->radio)) != 0) return;
    static packet_t packet;
    memcpy(packet.from, info->src_addr, sizeof(packet.from));
    packet.len = len;
    memcpy(packet.data, data, len);
    xQueueSend(s_received, &packet, 0);
}

static bool send_packet(const uint8_t to[ESP_NOW_ETH_ALEN], const uint8_t *data, size_t len)
{
    xSemaphoreTake(s_air, portMAX_DELAY);
    if (!esp_now_is_peer_exist(to)) {
        esp_now_peer_info_t peer = {.ifidx = WIFI_IF_STA};
        memcpy(peer.peer_addr, to, sizeof(peer.peer_addr));
        esp_now_add_peer(&peer);
    }
    xSemaphoreTake(s_sent, 0);
    bool ok = esp_now_send(to, data, len) == ESP_OK && xSemaphoreTake(s_sent, pdMS_TO_TICKS(500)) == pdTRUE && s_sent_ok;
    xSemaphoreGive(s_air);
    return ok;
}

/* ---- Channel ---- */

static bool tied_to_router(void)
{
    wifi_ap_record_t ap;
    return esp_wifi_sta_get_ap_info(&ap) == ESP_OK;
}

static void tune(uint8_t channel)
{
    uint8_t now;
    wifi_second_chan_t second;
    s_channel = channel;
    if (esp_wifi_get_channel(&now, &second) == ESP_OK && now != channel) {
        esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
    }
}

/* ---- The other box ---- */

static bool other_address(uint8_t to[ESP_NOW_ETH_ALEN])
{
    taskENTER_CRITICAL(&s_other_lock);
    bool known = s_other_known;
    memcpy(to, s_other, ESP_NOW_ETH_ALEN);
    taskEXIT_CRITICAL(&s_other_lock);
    return known;
}

static void learn_other(const uint8_t from[ESP_NOW_ETH_ALEN])
{
    uint8_t old[ESP_NOW_ETH_ALEN];
    bool changed = other_address(old) && memcmp(old, from, sizeof(old)) != 0;
    taskENTER_CRITICAL(&s_other_lock);
    memcpy(s_other, from, sizeof(s_other));
    s_other_known = true;
    taskEXIT_CRITICAL(&s_other_lock);
    s_heard_at = now_ms();
    if (changed) esp_now_del_peer(old);
}

/* ---- Receiving ---- */

static bool authentic(const uint8_t *frame, size_t len)
{
    static uint8_t body[RADIO_FRAGMENT]; /* small frames only */
    frame_type_t type;
    uint64_t id;
    size_t body_len;
    return frame_open(s_keys, frame, len, &type, &id, body, sizeof(body), &body_len);
}

static void receive_task(void *arg)
{
    /* Separate buffers, so that a stranger's small frames cannot disturb a voice message. */
    static assembly_t large, small;
    static packet_t in;
    static uint8_t out[RADIO_HEADER + RADIO_BITS];
    uint8_t other[ESP_NOW_ETH_ALEN];
    large.frame = arg;
    small.frame = large.frame + FRAME_MAX_BYTES;
    bool report = false; /* `large` has gaps nobody was told about */

    while (true) {
        if (xQueueReceive(s_received, &in, report ? pdMS_TO_TICKS(QUIET_MS) : portMAX_DELAY) != pdTRUE) {
            report = false;
            if (large.open && other_address(other)) send_packet(other, out, assembly_status(&large, s_keys->radio, out, 0));
            continue;
        }

        taskENTER_CRITICAL(&s_status_lock);
        bool status = transfer_read_status(in.data, in.len, s_keys->radio, s_current, s_arrived);
        taskEXIT_CRITICAL(&s_status_lock);
        if (status) {
            xSemaphoreGive(s_status);
            continue;
        }

        bool from_other = other_address(other) && memcmp(other, in.from, sizeof(other)) == 0;
        assembly_t *a = &small;
        packet_result_t result = assembly_add(a, s_keys->radio, in.data, in.len, true);
        if (result == PACKET_IGNORED && from_other) {
            a = &large;
            result = assembly_add(a, s_keys->radio, in.data, in.len, false);
            report = result == PACKET_STORED;
        }
        if (result == PACKET_COMPLETE && a == &small) {
            if (!authentic(a->frame, a->len)) continue;
            learn_other(in.from);
        }
        if (result == PACKET_COMPLETE || result == PACKET_REPEATED) {
            uint8_t channel = 0;
            wifi_second_chan_t second;
            if (a->t.count == 1 && esp_wifi_get_channel(&channel, &second) != ESP_OK) channel = 0;
            send_packet(in.from, out, assembly_status(a, s_keys->radio, out, channel));
            if (!from_other && !(other_address(other) && memcmp(other, in.from, sizeof(other)) == 0)) {
                esp_now_del_peer(in.from); /* there is only room for a few addresses */
            }
        }
        if (result == PACKET_COMPLETE) {
            if (from_other) s_heard_at = now_ms();
            s_on_frame(DUO_PATH_RADIO, a->frame, a->len, s_ctx);
        }
    }
}

/* ---- Sending ---- */

static void begin_transfer(size_t len)
{
    taskENTER_CRITICAL(&s_status_lock);
    s_current = (transfer_t){esp_random(), transfer_count(len)};
    memset(s_arrived, 0, sizeof(s_arrived));
    taskEXIT_CRITICAL(&s_status_lock);
    xSemaphoreTake(s_status, 0);
}

/* The first fragment from `from` on that the other box does not have, or -1. */
static int missing(int from)
{
    int found = -1;
    taskENTER_CRITICAL(&s_status_lock);
    for (int i = from; i < s_current.count && found < 0; i++) {
        if (!transfer_has(s_arrived, i)) found = i;
    }
    taskEXIT_CRITICAL(&s_status_lock);
    return found;
}

/* Adjacent channels overlap. A reply alone does not tell us we tuned correctly. */
static void follow_channel(void)
{
    taskENTER_CRITICAL(&s_status_lock);
    uint8_t channel = transfer_channel(s_current, s_arrived);
    taskEXIT_CRITICAL(&s_status_lock);
    if (channel && channel != s_channel && !tied_to_router()) tune(channel);
}

static bool transfer_to(const uint8_t to[ESP_NOW_ETH_ALEN], const uint8_t *frame, size_t len)
{
    static uint8_t packet[RADIO_PACKET];
    int64_t end = now_ms() + TRANSFER_MS;
    int silent = 0, lost = 0;
    bool only_one = false; /* no status came: one packet is enough to ask again */

    begin_transfer(len);
    const int wait_ms = s_current.count == 1 ? ANSWER_MS : STATUS_MS;
    while (missing(0) >= 0) {
        for (int i = missing(0); i >= 0; i = only_one ? -1 : missing(i + 1)) {
            size_t size = transfer_data(packet, s_keys->radio, s_current, frame, len, i);
            lost = send_packet(to, packet, size) ? 0 : lost + 1;
            if (lost >= LOST_IN_A_ROW || now_ms() > end) return false;
        }
        only_one = xSemaphoreTake(s_status, pdMS_TO_TICKS(wait_ms)) != pdTRUE;
        silent = only_one ? silent + 1 : 0;
        if (silent >= STATUS_TRIES) return false;
    }
    s_heard_at = now_ms();
    return true;
}

/* Calls on one channel. Anyone with this pair's radio value answers with a status. */
static bool call(const uint8_t *frame, size_t len)
{
    static uint8_t packet[RADIO_PACKET];
    begin_transfer(len);
    size_t size = transfer_data(packet, s_keys->radio, s_current, frame, len, 0);
    for (int i = 0; i < 2; i++) {
        send_packet(EVERYONE, packet, size);
        if (xSemaphoreTake(s_status, pdMS_TO_TICKS(ANSWER_MS)) == pdTRUE) return true;
    }
    return false;
}

static bool search(const uint8_t *frame, size_t len)
{
    if (tied_to_router()) return call(frame, len);
    uint8_t home = s_channel;
    for (int i = 0; i < RADIO_CHANNELS; i++) {
        tune((home - 1 + i) % RADIO_CHANNELS + 1);
        if (call(frame, len)) {
            follow_channel();
            ESP_LOGI(TAG, "Other box found on channel %d", s_channel);
            return true;
        }
    }
    tune(home);
    return false;
}

static bool radio_send(const uint8_t *frame, size_t len)
{
    uint8_t other[ESP_NOW_ETH_ALEN];
    xSemaphoreTake(s_sending, portMAX_DELAY);
    if (!tied_to_router()) tune(s_channel); /* looking for a Wi-Fi may have moved us */
    bool ok = other_address(other) && transfer_to(other, frame, len);
    if (ok && len <= RADIO_FRAGMENT) follow_channel();
    /* Only small frames can be called out: hellos and confirmations. */
    if (!ok && len <= RADIO_FRAGMENT) ok = search(frame, len);
    xSemaphoreGive(s_sending);
    return ok;
}

/* Keeps a box without Wi-Fi on the channel of the other one, so that it can be reached. */
static void check_task(void *arg)
{
    const uint8_t ask = 0;
    uint8_t hello[FRAME_HEADER_BYTES + 1 + FRAME_TAG_BYTES];
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(CHECK_MS + esp_random() % 5000)); /* two boxes must not search in step */
        if (tied_to_router() || now_ms() - s_heard_at < CONTACT_MS) continue;
        size_t len = frame_seal(s_keys, FRAME_HELLO, 0, &ask, 1, hello, sizeof(hello));
        if (len) radio_send(hello, len);
    }
}

/* ---- Link ---- */

static bool radio_ready(void)
{
    return s_started;
}

static bool radio_start(duo_link_rx_cb on_frame, void *ctx)
{
    s_on_frame = on_frame;
    s_ctx = ctx;
    s_received = xQueueCreateWithCaps(QUEUE_PACKETS, sizeof(packet_t), MALLOC_CAP_SPIRAM);
    s_sending = xSemaphoreCreateMutex();
    s_air = xSemaphoreCreateMutex();
    s_sent = xSemaphoreCreateBinary();
    s_status = xSemaphoreCreateBinary();
    uint8_t *buffers = malloc(FRAME_MAX_BYTES + RADIO_FRAGMENT);
    if (!s_received || !s_sending || !s_air || !s_sent || !s_status || !buffers) return false;

    if (esp_now_init() != ESP_OK || esp_now_register_send_cb(on_sent) != ESP_OK
        || esp_now_register_recv_cb(on_received) != ESP_OK
        || xTaskCreate(receive_task, "radio_rx", 6144, buffers, 6, NULL) != pdPASS
        || xTaskCreate(check_task, "radio_check", 6144, NULL, 2, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not start");
        return false;
    }
    s_heard_at = -CONTACT_MS;
    s_started = true;
    return true;
}

static void radio_stop(void)
{
    /* The box restarts to change its mode, so nothing has to be given back. */
    s_started = false;
    esp_now_deinit();
}

const duo_link_t *link_radio(const frame_keys_t *keys)
{
    static const duo_link_t link = {DUO_PATH_RADIO, radio_start, radio_ready, radio_send, radio_stop};
    s_keys = keys;
    return &link;
}
