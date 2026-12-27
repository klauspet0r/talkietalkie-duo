/* Seven WS2812 in a ring. Every pattern also differs in shape or movement, not only in colour. */

#include "board.h"
#include "internal.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"

#define LEDS     7
#define FRAME_MS 30
#define PULSE    100 /* frames for one slow pulse: 3 s */
#define FLASH    6   /* frames for one flash */

typedef struct {
    uint8_t r, g, b;
} colour_t;

/* About a quarter of full brightness, easy on the eyes and on USB power */
static const colour_t RED = {64, 0, 0}, GREEN = {0, 56, 8}, BLUE = {0, 8, 64}, WHITE = {40, 40, 40},
                      AMBER = {64, 30, 0}, TEAL = {0, 48, 40}, VIOLET = {40, 0, 64};

static led_strip_handle_t s_strip;
static volatile board_light_t s_pattern;
static volatile uint32_t s_changes; /* so that a repeated error flashes again */
static volatile uint8_t s_level;

static void set(int led, colour_t c, int percent)
{
    /* This version of led_strip expects green and red swapped on this board. */
    led_strip_set_pixel(s_strip, led, c.g * percent / 100, c.r * percent / 100, c.b * percent / 100);
}

/* `every` 1 is the full ring, 2 every second light, LEDS a single one. */
static void light_up(colour_t c, int every, int percent)
{
    for (int i = 0; i < LEDS; i += every) set(i, c, percent);
}

static void run_around(colour_t c, int count, uint32_t frame)
{
    for (int i = 0; i < count; i++) set((frame / 3 + i) % LEDS, c, 100);
}

static int pulse(uint32_t frame)
{
    int at = frame % PULSE;
    return 5 + 95 * (at < PULSE / 2 ? at : PULSE - at) / (PULSE / 2);
}

static void draw(board_light_t pattern, uint32_t frame)
{
    for (int i = 0; i < LEDS; i++) set(i, (colour_t){0}, 0);
    switch (pattern) {
    case LIGHT_IDLE: break;
    case LIGHT_RECORDING: light_up(RED, 1, 100); break;
    case LIGHT_PLAYING:
        for (int i = 0; i < (s_level * LEDS + 99) / 100; i++) set(i, GREEN, 100);
        break;
    case LIGHT_SENDING_RADIO: run_around(AMBER, 1, frame); break;
    case LIGHT_SENDING_LAN: run_around(TEAL, 2, frame); break;
    case LIGHT_SENDING_BROKER: run_around(VIOLET, 3, frame); break;
    case LIGHT_NEW_MESSAGE: light_up(GREEN, 1, pulse(frame)); break;
    case LIGHT_UNDELIVERED: light_up(WHITE, LEDS, pulse(frame)); break;
    case LIGHT_HOTSPOT: light_up(BLUE, 2, pulse(frame)); break;
    case LIGHT_ERROR:
        if (frame < 4 * FLASH && frame / FLASH % 2 == 0) light_up(RED, 1, 100);
        break;
    }
    led_strip_refresh(s_strip);
}

static void light_task(void *arg)
{
    uint32_t frame = 0, changes = 0;
    while (true) {
        if (changes != s_changes) {
            changes = s_changes;
            frame = 0;
        }
        draw(s_pattern, frame++);
        vTaskDelay(pdMS_TO_TICKS(FRAME_MS));
    }
}

void board_light(board_light_t pattern)
{
    if (pattern == s_pattern && pattern != LIGHT_ERROR) return;
    s_pattern = pattern;
    s_changes++;
}

void board_light_level(uint8_t percent)
{
    s_level = percent > 100 ? 100 : percent;
}

esp_err_t light_init(void)
{
    led_strip_config_t strip = {
        .strip_gpio_num = 38,
        .max_leds = LEDS,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
    };
    led_strip_rmt_config_t rmt = {.resolution_hz = 10 * 1000 * 1000};
    esp_err_t err = led_strip_new_rmt_device(&strip, &rmt, &s_strip);
    if (err != ESP_OK) return err;
    return xTaskCreate(light_task, "light", 3072, NULL, 4, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
