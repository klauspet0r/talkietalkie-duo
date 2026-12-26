/* Sound clean-up for speech at 32 kHz, tuned by ear on the original TalkieTalkie. */

#include "internal.h"

#include <math.h>
#include <string.h>

static struct {
    float highpass_in, highpass_out, lowpass, tone, sibilance;
    float gain;
} s;

void cleanup_reset(void)
{
    memset(&s, 0, sizeof(s));
    s.gain = 1.0f;
}

static float limit(float value, float most)
{
    return value > most ? most : value < -most ? -most : value;
}

static int16_t to_sample(float value)
{
    return (int16_t)(limit(value, 0.98f) * 32768.0f);
}

/* Turns down sharp S sounds, which ADPCM makes worse. */
static float soften(float high, float threshold, float ratio, float least, float attack, float release)
{
    float level = fabsf(high);
    s.sibilance += (level > s.sibilance ? attack : release) * (level - s.sibilance);
    if (s.sibilance <= threshold) return high;
    float gain = (threshold + (s.sibilance - threshold) / ratio) / s.sibilance;
    return high * (gain < least ? least : gain);
}

void cleanup_recorded(int16_t *pcm, size_t count)
{
    float peak = 0.0f;

    for (size_t i = 0; i < count; i++) {
        float in = pcm[i] / 32768.0f;

        /* Remove rumble, then the hiss above speech */
        s.highpass_out = 0.992f * (s.highpass_out + in - s.highpass_in);
        s.highpass_in = in;
        s.lowpass += 0.820f * (s.highpass_out - s.lowpass);

        /* A little more body, less sharpness */
        s.tone += 0.320f * (s.lowpass - s.tone);
        float high = soften(s.lowpass - s.tone, 0.100f, 4.2f, 0.62f, 0.28f, 0.018f);
        float out = s.tone * 1.03f + high * 0.90f;

        /* Bring quiet voices up: fast down, slowly up */
        s.gain += fabsf(out * s.gain) > 0.82f ? -0.012f : 0.0010f;
        if (s.gain < 1.0f) s.gain = 1.0f;
        if (s.gain > 8.0f) s.gain = 8.0f;
        out *= s.gain;

        /* Round off what is still too loud, at most 0.99 */
        float level = fabsf(out);
        if (level > 0.96f) {
            float over = level - 0.96f;
            level = 0.96f + 0.03f * over / (over + 0.03f);
            out = out > 0 ? level : -level;
        }
        out = limit(out, 0.98f);
        if (fabsf(out) > peak) peak = fabsf(out);
        pcm[i] = to_sample(out);
    }

    /* Someone far away from the microphone */
    if (peak > 0.01f && peak < 0.24f) {
        float gain = 0.24f / peak;
        if (gain > 1.8f) gain = 1.8f;
        for (size_t i = 0; i < count; i++) pcm[i] = to_sample(pcm[i] / 32768.0f * gain);
    }
}

void cleanup_playback(int16_t *pcm, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        float in = pcm[i] / 32768.0f;
        s.tone += 0.320f * (in - s.tone);
        float high = soften(in - s.tone, 0.090f, 4.8f, 0.55f, 0.32f, 0.022f);
        s.lowpass += 0.840f * (s.tone * 1.02f + high * 0.90f - s.lowpass);
        s.lowpass = limit(s.lowpass, 0.98f);
        pcm[i] = to_sample(s.lowpass);
    }
}
