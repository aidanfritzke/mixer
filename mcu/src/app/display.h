/*
 * 7-segment display content (FR-18): the BPM, or for 2 s the value of the
 * last control moved. The FPGA owns the decimal points.
 */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "ctl_ids.h"

#define DISPLAY_CHARS 4u

typedef struct {
    char text[DISPLAY_CHARS + 1u];
    uint32_t until_ms;
    bool holding;
    bool pinned; /* shown until cleared (calibration mode) */
} display_t;

uint8_t seg7_glyph(char c);

/* Packs four characters (text[0] leftmost) into the DISPLAY register format. */
uint32_t display_pack(const char *text);

/* Right-aligned integer in four characters; clamps to -999..9999. */
void display_format_int(char out[DISPLAY_CHARS + 1u], int value);

void display_init(display_t *d);
void display_show(display_t *d, const char *text, uint32_t now_ms);
void display_pin(display_t *d, const char *text);
void display_unpin(display_t *d);

/* Register value for this tick. */
uint32_t display_value(display_t *d, float bpm, uint32_t now_ms);

/* Text for an analog control at a position from 0.0 to 1.0. */
void display_text_control(char out[DISPLAY_CHARS + 1u], ctl_id_t id, float pos);
void display_text_onoff(char out[DISPLAY_CHARS + 1u], bool on);
void display_text_fraction(char out[DISPLAY_CHARS + 1u], unsigned frac_idx);

#endif /* DISPLAY_H */
