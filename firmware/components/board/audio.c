/* ES8311 loudspeaker and ES7210 microphones on one I2S port. */

#include "board.h"
#include "internal.h"

#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SAMPLE_RATE  32000
#define MIC_GAIN_DB  24.0
#define SETTLE_MS    60 /* the microphone starts with a loud click that fades out */
#define DMA_BLOCKS   6
#define DMA_FRAMES   160
#define PLAY_OUT_MS  (DMA_BLOCKS * DMA_FRAMES * 1000 / SAMPLE_RATE + 10)

static esp_codec_dev_handle_t s_speaker, s_microphone;
static int s_volume = 70;

/* The codecs run in stereo. Recording and playing never overlap, so they share the buffer. */
#define BLOCK 512
static int16_t s_stereo[BLOCK][2];

static const esp_codec_dev_sample_info_t FORMAT = {
    .sample_rate = SAMPLE_RATE,
    .channel = 1,
    .bits_per_sample = 16,
};

static esp_err_t i2s_init(i2s_chan_handle_t *tx, i2s_chan_handle_t *rx)
{
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = DMA_BLOCKS;
    channel.dma_frame_num = DMA_FRAMES;
    i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {.mclk = 12, .bclk = 13, .ws = 14, .dout = 16, .din = 15},
    };
    esp_err_t err = i2s_new_channel(&channel, tx, rx);
    if (err == ESP_OK) err = i2s_channel_init_std_mode(*tx, &config);
    if (err == ESP_OK) err = i2s_channel_init_std_mode(*rx, &config);
    return err;
}

static const audio_codec_ctrl_if_t *control(i2c_master_bus_handle_t bus, uint8_t address)
{
    audio_codec_i2c_cfg_t config = {.port = BOARD_I2C_PORT, .addr = address, .bus_handle = bus};
    return audio_codec_new_i2c_ctrl(&config);
}

esp_err_t audio_init(i2c_master_bus_handle_t bus)
{
    i2s_chan_handle_t tx, rx;
    esp_err_t err = i2s_init(&tx, &rx);
    if (err != ESP_OK) return err;

    audio_codec_i2s_cfg_t out = {.port = I2S_NUM_0, .tx_handle = tx};
    audio_codec_i2s_cfg_t in = {.port = I2S_NUM_0, .rx_handle = rx, .tx_handle = tx}; /* tx makes the clock */
    es8311_codec_cfg_t es8311 = {
        .ctrl_if = control(bus, ES8311_CODEC_DEFAULT_ADDR),
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = -1, /* the amplifier is on the port expander */
        .use_mclk = true,
    };
    es7210_codec_cfg_t es7210 = {
        .ctrl_if = control(bus, ES7210_CODEC_DEFAULT_ADDR),
        .mic_selected = ES7120_SEL_MIC1,
    };
    esp_codec_dev_cfg_t speaker = {
        .dev_type = ESP_CODEC_DEV_TYPE_OUT,
        .codec_if = es8311_codec_new(&es8311),
        .data_if = audio_codec_new_i2s_data(&out),
    };
    esp_codec_dev_cfg_t microphone = {
        .dev_type = ESP_CODEC_DEV_TYPE_IN,
        .codec_if = es7210_codec_new(&es7210),
        .data_if = audio_codec_new_i2s_data(&in),
    };
    s_speaker = esp_codec_dev_new(&speaker);
    s_microphone = esp_codec_dev_new(&microphone);
    return s_speaker && s_microphone ? ESP_OK : ESP_FAIL;
}

static esp_err_t result(int codec_error)
{
    return codec_error == ESP_CODEC_DEV_OK ? ESP_OK : ESP_FAIL;
}

esp_err_t board_record_start(void)
{
    esp_codec_dev_sample_info_t format = FORMAT;
    int err = esp_codec_dev_open(s_microphone, &format);
    if (err == ESP_CODEC_DEV_OK) err = esp_codec_dev_set_in_gain(s_microphone, MIC_GAIN_DB);
    for (int left = SETTLE_MS * SAMPLE_RATE / 1000; left > 0 && err == ESP_CODEC_DEV_OK; left -= BLOCK) {
        err = esp_codec_dev_read(s_microphone, s_stereo, sizeof(s_stereo));
    }
    return result(err);
}

esp_err_t board_record_read(int16_t *pcm, size_t samples)
{
    while (samples > 0) {
        size_t count = samples < BLOCK ? samples : BLOCK;
        if (esp_codec_dev_read(s_microphone, s_stereo, count * sizeof(s_stereo[0])) != ESP_CODEC_DEV_OK) return ESP_FAIL;
        for (size_t i = 0; i < count; i++) *pcm++ = s_stereo[i][0];
        samples -= count;
    }
    return ESP_OK;
}

esp_err_t board_record_stop(void)
{
    return result(esp_codec_dev_close(s_microphone));
}

esp_err_t board_volume(uint8_t percent)
{
    s_volume = percent > 100 ? 100 : percent;
    return result(esp_codec_dev_set_out_vol(s_speaker, s_volume));
}

esp_err_t board_play_start(void)
{
    esp_codec_dev_sample_info_t format = FORMAT;
    if (esp_codec_dev_open(s_speaker, &format) != ESP_CODEC_DEV_OK) return ESP_FAIL;
    esp_codec_dev_set_out_vol(s_speaker, s_volume);
    return expander_amplifier(true);
}

esp_err_t board_play_write(const int16_t *pcm, size_t samples)
{
    while (samples > 0) {
        size_t count = samples < BLOCK ? samples : BLOCK;
        for (size_t i = 0; i < count; i++) s_stereo[i][0] = s_stereo[i][1] = *pcm++;
        if (esp_codec_dev_write(s_speaker, s_stereo, count * sizeof(s_stereo[0])) != ESP_CODEC_DEV_OK) return ESP_FAIL;
        samples -= count;
    }
    return ESP_OK;
}

esp_err_t board_play_stop(void)
{
    vTaskDelay(pdMS_TO_TICKS(PLAY_OUT_MS)); /* let the last word finish */
    expander_amplifier(false);
    return result(esp_codec_dev_close(s_speaker));
}
