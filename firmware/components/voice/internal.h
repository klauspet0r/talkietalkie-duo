#pragma once

#include <stddef.h>
#include <stdint.h>

/* IMA ADPCM, four bits per sample. */
#define ADPCM_LAST_STEP 88
uint8_t adpcm_encode(int32_t *predictor, int *step_index, int16_t sample);
int16_t adpcm_decode(int32_t *predictor, int *step_index, uint8_t nibble);

/* Sound clean-up. One recording or playback at a time. */
void cleanup_reset(void);
void cleanup_recorded(int16_t *pcm, size_t count);
void cleanup_playback(int16_t *pcm, size_t count);
