#pragma once
/* Turns microphone samples into a voice body (docs/PROTOCOL.md) and back. Plain C, testable on a PC. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VOICE_SAMPLE_RATE  32000
#define VOICE_MAX_SAMPLES  (30 * VOICE_SAMPLE_RATE)
#define VOICE_HEADER_BYTES 8
#define VOICE_MAX_BYTES    (VOICE_HEADER_BYTES + VOICE_MAX_SAMPLES / 2)

typedef struct {
    uint8_t *body;
    size_t cap;
    uint32_t samples;
    int32_t predictor;
    int step_index;
} voice_encoder_t;

bool voice_encode_begin(voice_encoder_t *enc, uint8_t *body, size_t cap);
/* `count` is even. False when 30 seconds or the buffer are full. Changes `pcm` (sound clean-up). */
bool voice_encode_add(voice_encoder_t *enc, int16_t *pcm, size_t count);
/* Completes the header and returns the body length. */
size_t voice_encode_end(voice_encoder_t *enc);

typedef struct {
    const uint8_t *body;
    uint32_t samples;
    uint32_t position;
    int32_t predictor;
    int step_index;
} voice_decoder_t;

/* False if the body is damaged. */
bool voice_decode_begin(voice_decoder_t *dec, const uint8_t *body, size_t len);
/* `max` is even. Returns the number of samples written, 0 at the end. */
size_t voice_decode_next(voice_decoder_t *dec, int16_t *pcm, size_t max);
