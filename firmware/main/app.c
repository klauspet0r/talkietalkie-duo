#include "app.h"

#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mailbox.h"
#include "router.h"
#include "settings.h"
#include "voice.h"
#include "wifi.h"

#define TAP_MS         300
#define POLL_MS        10
#define BLOCK          320  /* 10 ms of sound */
#define ERROR_MS       900  /* long enough for two flashes */
#define HOTSPOT_MS     5000
#define VOLUME_STEP    10
#define VOLUME_SAVE_MS 2000 /* writing flash can disturb the sound, so wait until it is quiet */
#define FRAME_CAP      (VOICE_MAX_BYTES + FRAME_HEADER_BYTES + FRAME_TAG_BYTES)

static const char *TAG = "app";

static const frame_keys_t *s_keys;
static uint8_t *s_body, *s_frame;
static int s_volume;
static int64_t s_volume_changed; /* 0: saved */

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void show_error(void)
{
    board_light(LIGHT_ERROR);
    vTaskDelay(pdMS_TO_TICKS(ERROR_MS));
}

static void wait_for_release(void)
{
    while (board_key_down(BOARD_K2)) vTaskDelay(pdMS_TO_TICKS(POLL_MS));
}

/* ---- Volume ---- */

static void check_volume_keys(void)
{
    static bool louder_before, quieter_before;
    bool louder = board_key_down(BOARD_K1), quieter = board_key_down(BOARD_K3);
    int volume = s_volume;
    if (louder && !louder_before) volume += VOLUME_STEP;
    if (quieter && !quieter_before) volume -= VOLUME_STEP;
    louder_before = louder;
    quieter_before = quieter;
    if (volume < VOLUME_STEP || volume > 100 || volume == s_volume) return;
    s_volume = volume;
    s_volume_changed = now_ms();
    board_volume(volume);
}

static void save_volume(void)
{
    if (!s_volume_changed || now_ms() - s_volume_changed < VOLUME_SAVE_MS) return;
    settings_t settings;
    settings_get(&settings);
    settings.volume = s_volume;
    settings_save(&settings);
    s_volume_changed = 0;
}

/* ---- Hotspot ---- */

static void check_hotspot_keys(void)
{
    static int64_t since; /* 0: not both pressed, -1: done until they are released */
    if (!board_key_down(BOARD_K1) || !board_key_down(BOARD_K3)) {
        since = 0;
    } else if (since == 0) {
        since = now_ms();
    } else if (since > 0 && now_ms() - since >= HOTSPOT_MS) {
        settings_t settings;
        settings_get(&settings);
        since = -1;
        if (s_keys && settings.mode != DUO_MODE_EASY) wifi_hotspot_open();
        else show_error(); /* there is no Wi-Fi to set up */
    }
}

/* ---- Talking and listening ---- */

static bool send_message(size_t body_len)
{
    uint64_t id;
    if (!mailbox_next_id(&id)) return false;
    size_t len = frame_seal(s_keys, FRAME_VOICE, id, s_body, body_len, s_frame, FRAME_CAP);
    return len > 0 && mailbox_out_add(id, s_frame, len);
}

/* Records from the first moment, so that no word is lost, and forgets it if it was only a tap.
 * Returns true for a tap. */
static bool record_while_held(void)
{
    static int16_t pcm[BLOCK];
    voice_encoder_t encoder;
    int64_t start = now_ms();
    bool possible = s_keys && mailbox_out_count() < MAILBOX_OUT_MAX;
    bool recording = possible && board_record_start() == ESP_OK;
    bool more = recording && voice_encode_begin(&encoder, s_body, VOICE_MAX_BYTES);
    bool ok = more;

    if (recording) board_light(LIGHT_RECORDING);
    while (board_key_down(BOARD_K2) && more) {
        ok = board_record_read(pcm, BLOCK) == ESP_OK;
        more = ok && voice_encode_add(&encoder, pcm, BLOCK);
    }
    if (recording) board_record_stop();
    while (!recording && board_key_down(BOARD_K2) && now_ms() - start < TAP_MS) vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    if (now_ms() - start < TAP_MS) return true;

    /* After 30 s the red light goes out although the key is still held. */
    board_light(LIGHT_IDLE);
    if (!ok || !send_message(voice_encode_end(&encoder))) show_error();
    wait_for_release();
    return false;
}

static int loudness(const int16_t *pcm, size_t count)
{
    int peak = 0;
    for (size_t i = 0; i < count; i++) {
        if (abs(pcm[i]) > peak) peak = abs(pcm[i]);
    }
    return peak * 100 / 32768;
}

static void play(void)
{
    static int16_t pcm[BLOCK];
    voice_decoder_t decoder;
    uint64_t id;
    size_t len, count;
    if (!mailbox_in_next(&id, s_body, VOICE_MAX_BYTES, &len)) return; /* nothing there yet */
    if (!voice_decode_begin(&decoder, s_body, len)) {
        ESP_LOGW(TAG, "Damaged message skipped");
        mailbox_in_heard(id);
        show_error();
        return;
    }
    if (board_play_start() != ESP_OK) {
        show_error();
        return;
    }
    board_light(LIGHT_PLAYING);
    bool stopped = false;
    while (!(stopped = board_key_down(BOARD_K2)) && (count = voice_decode_next(&decoder, pcm, BLOCK)) > 0) {
        check_volume_keys();
        board_light_level(loudness(pcm, count));
        if (board_play_write(pcm, count) != ESP_OK) break;
    }
    board_play_stop();
    mailbox_in_heard(id);
    if (stopped) wait_for_release(); /* this press only stopped it */
}

static board_light_t resting_light(void)
{
    if (wifi_hotspot_is_open()) return LIGHT_HOTSPOT;
    router_state_t router = router_state();
    if (router.activity == ROUTER_SENDING) {
        return router.path == DUO_PATH_LAN ? LIGHT_SENDING_LAN
             : router.path == DUO_PATH_RADIO ? LIGHT_SENDING_RADIO : LIGHT_SENDING_BROKER;
    }
    if (mailbox_in_unheard() > 0) return LIGHT_NEW_MESSAGE;
    return router.activity == ROUTER_WAITING ? LIGHT_UNDELIVERED : LIGHT_IDLE;
}

void app_run(const frame_keys_t *keys)
{
    s_keys = keys;
    s_body = malloc(VOICE_MAX_BYTES);
    s_frame = malloc(FRAME_CAP);
    if (!s_body || !s_frame) {
        ESP_LOGE(TAG, "Not enough memory");
        return;
    }
    settings_t settings;
    settings_get(&settings);
    s_volume = settings.volume;
    board_volume(s_volume);

    while (true) {
        if (board_key_down(BOARD_K2) && record_while_held()) play();
        check_volume_keys();
        check_hotspot_keys();
        save_volume();
        board_light(resting_light());
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}
