#include "tap_tempo.h"

#include <math.h>

static const float k_fractions[BEAT_FRACTIONS] = { 0.25f, 0.5f, 0.75f, 1.0f };

static float clamp_bpm(float bpm)
{
    return bpm < BPM_MIN ? BPM_MIN : (bpm > BPM_MAX ? BPM_MAX : bpm);
}

void tap_init(tap_tempo_t *t, float bpm)
{
    t->bpm = clamp_bpm(bpm);
    t->last_ms = 0u;
    t->have_last = false;
    t->count = 0u;
    t->next = 0u;
}

bool tap_press(tap_tempo_t *t, uint32_t now_ms)
{
    bool changed = false;
    if (t->have_last) {
        uint32_t dt = now_ms - t->last_ms;
        if (dt > TAP_RESET_MS) {
            t->count = 0u;
            t->next = 0u;
        } else if (dt > 0u) {
            t->intervals[t->next] = dt;
            t->next = (uint8_t)((t->next + 1u) % TAP_AVERAGE);
            if (t->count < TAP_AVERAGE) {
                t->count++;
            }
            uint32_t sum = 0u;
            for (unsigned i = 0; i < t->count; i++) {
                sum += t->intervals[i];
            }
            float bpm = clamp_bpm(60000.0f * (float)t->count / (float)sum);
            changed = (bpm != t->bpm);
            t->bpm = bpm;
        }
    }
    t->last_ms = now_ms;
    t->have_last = true;
    return changed;
}

float beat_fraction(unsigned idx)
{
    return k_fractions[idx < BEAT_FRACTIONS ? idx : BEAT_FRACTIONS - 1u];
}

uint32_t echo_delay_samples(float bpm, unsigned frac_idx, float fs, unsigned *effective_idx)
{
    if (frac_idx >= BEAT_FRACTIONS) {
        frac_idx = BEAT_FRACTIONS - 1u;
    }
    bpm = clamp_bpm(bpm);
    for (int i = (int)frac_idx; i >= 0; i--) {
        float samples = floorf(fs * 60.0f / bpm * k_fractions[i] + 0.5f);
        if (samples <= (float)ECHO_MAX_DELAY) {
            if (effective_idx != 0) {
                *effective_idx = (unsigned)i;
            }
            return (uint32_t)samples;
        }
    }
    /* Unreachable for BPM >= 70: a quarter beat is always under 32,767 samples. */
    if (effective_idx != 0) {
        *effective_idx = 0u;
    }
    return ECHO_MAX_DELAY;
}
