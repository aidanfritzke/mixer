/*
 * Persistent settings: control calibration and the crossfader cut-in point.
 * Stored in flash sector 7, validated by magic, version, size and CRC-32.
 */
#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#include "conditioning.h"
#include "ctl_ids.h"

#define SETTINGS_MAGIC   0x53455431u /* "SET1" */
#define SETTINGS_VERSION 1u

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    calib_t cal[CTL_COUNT];
    uint16_t xf_cut_in_permille;
    uint16_t reserved0;
    uint16_t reserved1;
    uint32_t crc;
} settings_t;

_Static_assert(sizeof(settings_t) % 4u == 0u, "settings_t must be a whole number of flash words");

void settings_defaults(settings_t *s);
void settings_seal(settings_t *s);
bool settings_valid(const settings_t *s);

/* Clamps out-of-range fields and replaces implausible calibrations with
 * defaults. Returns the number of fields repaired. */
unsigned settings_sanitize(settings_t *s);

#endif /* SETTINGS_H */
