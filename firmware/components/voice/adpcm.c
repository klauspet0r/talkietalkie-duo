#include "internal.h"

static const int16_t STEPS[ADPCM_LAST_STEP + 1] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};
static const int8_t INDEX_CHANGE[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

int16_t adpcm_decode(int32_t *predictor, int *step_index, uint8_t nibble)
{
    int step = STEPS[*step_index];
    int32_t diff = step >> 3;
    if (nibble & 4) diff += step;
    if (nibble & 2) diff += step >> 1;
    if (nibble & 1) diff += step >> 2;

    int32_t value = *predictor + (nibble & 8 ? -diff : diff);
    if (value > INT16_MAX) value = INT16_MAX;
    if (value < INT16_MIN) value = INT16_MIN;
    *predictor = value;

    int index = *step_index + INDEX_CHANGE[nibble & 7];
    *step_index = index < 0 ? 0 : index > ADPCM_LAST_STEP ? ADPCM_LAST_STEP : index;
    return (int16_t)value;
}

uint8_t adpcm_encode(int32_t *predictor, int *step_index, int16_t sample)
{
    int step = STEPS[*step_index];
    int32_t diff = sample - *predictor;
    uint8_t nibble = 0;

    if (diff < 0) { nibble = 8; diff = -diff; }
    if (diff >= step) { nibble |= 4; diff -= step; }
    if (diff >= step / 2) { nibble |= 2; diff -= step / 2; }
    if (diff >= step / 4) nibble |= 1;

    adpcm_decode(predictor, step_index, nibble); /* follow what the other side will hear */
    return nibble;
}
