/*
 * MIDI control changes for every control (FR-22). Deck A uses channel 1,
 * Deck B channel 2, and the master section channel 3. The map is listed in
 * mcu/README.md.
 */
#ifndef MIDI_H
#define MIDI_H

#include <stddef.h>
#include <stdint.h>

#include "ctl_ids.h"

typedef struct {
    uint8_t channel; /* 1 to 16 */
    uint8_t cc;
} midi_map_t;

extern const midi_map_t midi_ctl_map[CTL_COUNT];
extern const midi_map_t midi_btn_map[BTN_COUNT];

/* 7-bit value for a position from 0.0 to 1.0. */
uint8_t midi_value(float pos);

/* Encodes a control change. Returns 3. */
size_t midi_cc(uint8_t out[3], uint8_t channel, uint8_t cc, uint8_t value);

#endif /* MIDI_H */
