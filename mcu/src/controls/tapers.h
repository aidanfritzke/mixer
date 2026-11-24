/*
 * Tapers and curves: control position (0.0 to 1.0) to linear gain or filter
 * setting (architecture: STM32 firmware, Mapping).
 */
#ifndef TAPERS_H
#define TAPERS_H

#include <stdint.h>

typedef enum {
    FADER_SMOOTH = 0, /* slow rise */
    FADER_LINEAR = 1, /* dB-linear */
    FADER_SHARP = 2,  /* fast rise */
} fader_curve_t;

typedef enum {
    XF_BLEND = 0, /* constant power */
    XF_CUT = 1,   /* full level within the cut-in distance of each end */
} xf_curve_t;

typedef enum {
    FILTER_OFF = 0,
    FILTER_LP = 1,
    FILTER_HP = 2,
} filter_mode_t;

typedef struct {
    filter_mode_t mode;
    float fc;    /* cutoff in Hz; unused when off */
    float depth; /* 0.0 at center to 1.0 at the end stop */
} filter_target_t;

float db_to_gain(float db);
float gain_to_db(float gain);

float taper_fader(float pos, fader_curve_t curve);
void taper_xfader(float x, xf_curve_t curve, float cut_in, float *gain_a, float *gain_b);
float taper_trim(float pos);
float taper_trim_db(float pos);
float taper_eq(float pos);
float taper_level(float pos);
void taper_hp_blend(float pos, float *cue, float *master);
float taper_echo_wet(float pos);
filter_target_t taper_filter(float pos);

/* SVF coefficients: g = tan(pi fc / fs), with fc clamped to the sweep range. */
float svf_g(float fc, float fs);
float svf_k(float q);

#endif /* TAPERS_H */
