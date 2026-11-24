/*
 * Tap tempo and echo timing (architecture: Control loop, step 4).
 */
#ifndef TAP_TEMPO_H
#define TAP_TEMPO_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

typedef struct {
    float bpm;
    uint32_t last_ms;
    bool have_last;
    uint32_t intervals[TAP_AVERAGE];
    uint8_t count; /* valid intervals */
    uint8_t next;  /* ring index */
} tap_tempo_t;

void tap_init(tap_tempo_t *t, float bpm);

/* Records a tap. Returns true when the BPM changed. Averages the last 4
 * intervals and starts over after 2 s without a tap. */
bool tap_press(tap_tempo_t *t, uint32_t now_ms);

#define BEAT_FRACTIONS 4u /* 1/4, 1/2, 3/4, 1 beat */

float beat_fraction(unsigned idx);

/* Delay in samples for the selected fraction. When it exceeds the buffer,
 * the largest fraction that fits is used and reported in *effective_idx. */
uint32_t echo_delay_samples(float bpm, unsigned frac_idx, float fs, unsigned *effective_idx);

#endif /* TAP_TEMPO_H */
