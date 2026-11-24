/*
 * Control conditioning: hysteresis, end-stop calibration, end and center
 * dead zones. Readings are 16-bit sums of 16 conversions (0 to 65520).
 */
#ifndef CONDITIONING_H
#define CONDITIONING_H

#include <stdbool.h>
#include <stdint.h>

#include "ctl_ids.h"

#define ADC_FULL_SCALE 65520u

typedef struct {
    uint16_t lo;     /* reading at the low end stop */
    uint16_t hi;     /* reading at the high end stop */
    uint16_t center; /* reading at the center detent */
} calib_t;

typedef struct {
    uint16_t out;
    bool init;
} hyst_t;

/* Output follows the input only once it moves more than band away. */
uint16_t hyst_update(hyst_t *h, uint16_t raw, uint16_t band);

/* Maps a conditioned reading to a position from 0.0 to 1.0. Detented
 * controls return exactly 0.5 inside the center dead zone. */
float ctl_normalize(uint16_t v, const calib_t *c, bool detent);

void calib_default(calib_t *c);
bool calib_is_sane(const calib_t *c, bool detent);

/* Calibration session: records each control's range while the user sweeps
 * every control end to end. */
typedef struct {
    bool active;
    uint16_t min[CTL_COUNT];
    uint16_t max[CTL_COUNT];
} cal_session_t;

void cal_begin(cal_session_t *s);
void cal_observe(cal_session_t *s, const uint16_t raw[CTL_COUNT]);

/* Updates cal[] for every control swept across at least half its travel,
 * taking detent centers from raw_now (knobs left at their detents).
 * Returns the number of controls updated. */
unsigned cal_finish(cal_session_t *s, const uint16_t raw_now[CTL_COUNT], calib_t cal[CTL_COUNT]);

#endif /* CONDITIONING_H */
