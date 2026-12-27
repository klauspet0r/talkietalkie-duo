#include "../adpcm.c"
#include "../cleanup.c"
#include "../voice.c"

#include <assert.h>
#include <stdlib.h>

#define BLOCK 512

/* A triangle needs no maths library. 32 samples are 1 kHz, a peak of 16000 is loud speech. */
static int16_t tone(uint32_t at, int peak)
{
    int phase = at % 32;
    return (int16_t)((phase < 16 ? phase - 8 : 24 - phase) * peak / 8);
}

static double energy(const int16_t *pcm, size_t count)
{
    double sum = 0;
    for (size_t i = 0; i < count; i++) sum += (double)pcm[i] * pcm[i];
    return sum / count;
}

static uint8_t *copy(const uint8_t *data, size_t len)
{
    uint8_t *exact = malloc(len ? len : 1); /* the address sanitizer sees any read past the end */
    memcpy(exact, data, len);
    return exact;
}

static void codec_follows_the_signal(void)
{
    int32_t in_predictor = 0, out_predictor = 0;
    int in_step = 0, out_step = 0;
    double error = 0, signal = 0;
    for (uint32_t i = 0; i < 32000; i++) {
        int16_t want = tone(i, 16000);
        int16_t got = adpcm_decode(&out_predictor, &out_step, adpcm_encode(&in_predictor, &in_step, want));
        if (i > 1000) {
            error += (double)(got - want) * (got - want);
            signal += (double)want * want;
        }
    }
    assert(signal / error > 300); /* about 25 dB */
}

static void codec_survives_extremes(void)
{
    int32_t predictor = 0;
    int step = 0;
    for (int i = 0; i < 10000; i++) {
        adpcm_encode(&predictor, &step, i / 3 % 2 ? INT16_MAX : INT16_MIN);
        assert(predictor >= INT16_MIN && predictor <= INT16_MAX && step >= 0 && step <= ADPCM_LAST_STEP);
    }
}

static void thirty_seconds_and_back(void)
{
    uint8_t *body = malloc(VOICE_MAX_BYTES);
    int16_t pcm[BLOCK];
    voice_encoder_t enc;
    assert(voice_encode_begin(&enc, body, VOICE_MAX_BYTES));

    uint32_t fed = 0;
    bool more = true;
    while (more) {
        for (int i = 0; i < BLOCK; i++) pcm[i] = tone(fed + i, 8000);
        fed += BLOCK;
        more = voice_encode_add(&enc, pcm, BLOCK);
    }
    assert(fed == VOICE_MAX_SAMPLES && enc.samples == VOICE_MAX_SAMPLES);
    assert(!voice_encode_add(&enc, pcm, BLOCK) && enc.samples == VOICE_MAX_SAMPLES);
    size_t len = voice_encode_end(&enc);
    assert(len == VOICE_HEADER_BYTES + 480000 && len == VOICE_MAX_BYTES);

    voice_decoder_t dec;
    assert(voice_decode_begin(&dec, body, len));
    size_t total = 0, count;
    while ((count = voice_decode_next(&dec, pcm, BLOCK)) > 0) {
        total += count;
        /* The voice is there and was brought up, not distorted into noise */
        if (total > 32000) assert(energy(pcm, count) > energy((int16_t[]){4000}, 1));
    }
    assert(total == VOICE_MAX_SAMPLES);
    free(body);
}

static void small_buffer_stops_early(void)
{
    uint8_t body[VOICE_HEADER_BYTES + 10];
    int16_t pcm[BLOCK] = {0};
    voice_encoder_t enc;
    assert(!voice_encode_begin(&enc, body, VOICE_HEADER_BYTES - 1));
    assert(voice_encode_begin(&enc, body, sizeof(body)));
    assert(!voice_encode_add(&enc, pcm, BLOCK));
    assert(voice_encode_end(&enc) == sizeof(body));
}

static void damaged_bodies_are_refused(void)
{
    uint8_t good[VOICE_HEADER_BYTES + 2] = {1, 0, 0, 0, 4, 0, 0, 0, 0x77, 0x88};
    voice_decoder_t dec;
    int16_t pcm[8];
    assert(voice_decode_begin(&dec, good, sizeof(good)) && voice_decode_next(&dec, pcm, 8) == 4);

    for (size_t len = 0; len < sizeof(good); len++) {
        uint8_t *cut = copy(good, len);
        assert(!voice_decode_begin(&dec, cut, len));
        free(cut);
    }
    const struct { int at; uint8_t value; } wrong[] = {
        {0, 0}, {0, 2}, {1, 89}, {1, 255}, {4, 0}, {4, 2}, {4, 5}, {5, 1}, {6, 1}, {7, 0x80}, {7, 0xFF},
    };
    for (size_t i = 0; i < sizeof(wrong) / sizeof(*wrong); i++) {
        uint8_t bad[sizeof(good)];
        memcpy(bad, good, sizeof(good));
        bad[wrong[i].at] = wrong[i].value;
        assert(!voice_decode_begin(&dec, bad, sizeof(bad)));
    }

    /* Odd number of samples, worst start values */
    uint8_t odd[VOICE_HEADER_BYTES + 2] = {1, 88, 0xFF, 0x7F, 3, 0, 0, 0, 0x77, 0xFF};
    assert(voice_decode_begin(&dec, odd, sizeof(odd)));
    assert(voice_decode_next(&dec, pcm, 2) == 2 && voice_decode_next(&dec, pcm, 2) == 1);
    assert(voice_decode_next(&dec, pcm, 2) == 0);

    /* More than 30 seconds, although the length fits */
    size_t len = VOICE_MAX_BYTES + 1;
    uint8_t *large = calloc(1, len);
    uint32_t samples = VOICE_MAX_SAMPLES + 2;
    large[0] = 1;
    for (int i = 0; i < 4; i++) large[4 + i] = (uint8_t)(samples >> (8 * i));
    assert(!voice_decode_begin(&dec, large, len));
    free(large);
}

int main(void)
{
    codec_follows_the_signal();
    codec_survives_extremes();
    thirty_seconds_and_back();
    small_buffer_stops_early();
    damaged_bodies_are_refused();
    return 0;
}
