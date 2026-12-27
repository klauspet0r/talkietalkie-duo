#include "voice.h"

#include "internal.h"

#define CODEC_IMA_ADPCM 1

bool voice_encode_begin(voice_encoder_t *enc, uint8_t *body, size_t cap)
{
    if (cap < VOICE_HEADER_BYTES) return false;
    *enc = (voice_encoder_t){.body = body, .cap = cap};
    cleanup_reset();
    return true;
}

bool voice_encode_add(voice_encoder_t *enc, int16_t *pcm, size_t count)
{
    size_t room = (enc->cap - VOICE_HEADER_BYTES) * 2;
    if (room > VOICE_MAX_SAMPLES) room = VOICE_MAX_SAMPLES;
    room -= enc->samples;

    size_t take = (count < room ? count : room) & ~(size_t)1;
    cleanup_recorded(pcm, take);
    uint8_t *out = enc->body + VOICE_HEADER_BYTES + enc->samples / 2;
    for (size_t i = 0; i < take; i += 2) {
        uint8_t low = adpcm_encode(&enc->predictor, &enc->step_index, pcm[i]);
        uint8_t high = adpcm_encode(&enc->predictor, &enc->step_index, pcm[i + 1]);
        *out++ = low | high << 4;
    }
    enc->samples += take;
    return take < room;
}

size_t voice_encode_end(voice_encoder_t *enc)
{
    /* Encoding starts at step index 0 and predictor 0. */
    uint8_t *header = enc->body;
    header[0] = CODEC_IMA_ADPCM;
    header[1] = header[2] = header[3] = 0;
    for (int i = 0; i < 4; i++) header[4 + i] = (uint8_t)(enc->samples >> (8 * i));
    return VOICE_HEADER_BYTES + enc->samples / 2;
}

bool voice_decode_begin(voice_decoder_t *dec, const uint8_t *body, size_t len)
{
    if (len < VOICE_HEADER_BYTES || body[0] != CODEC_IMA_ADPCM || body[1] > ADPCM_LAST_STEP) return false;
    uint32_t samples = 0;
    for (int i = 0; i < 4; i++) samples |= (uint32_t)body[4 + i] << (8 * i);
    if (samples > VOICE_MAX_SAMPLES || len != VOICE_HEADER_BYTES + (samples + 1) / 2) return false;

    *dec = (voice_decoder_t){
        .body = body,
        .samples = samples,
        .predictor = (int16_t)(body[2] | body[3] << 8),
        .step_index = body[1],
    };
    cleanup_reset();
    return true;
}

size_t voice_decode_next(voice_decoder_t *dec, int16_t *pcm, size_t max)
{
    size_t left = dec->samples - dec->position;
    size_t count = left < max ? left : max;
    for (size_t i = 0; i < count; i++) {
        uint32_t at = dec->position + i;
        uint8_t both = dec->body[VOICE_HEADER_BYTES + at / 2];
        pcm[i] = adpcm_decode(&dec->predictor, &dec->step_index, at % 2 ? both >> 4 : both & 0x0F);
    }
    dec->position += count;
    cleanup_playback(pcm, count);
    return count;
}
