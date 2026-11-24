#include "tapers.h"

#include <math.h>

#include "config.h"

static float clamp01(float x)
{
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}

float db_to_gain(float db)
{
    return powf(10.0f, db / 20.0f);
}

float gain_to_db(float gain)
{
    return gain > 0.0f ? 20.0f * log10f(gain) : -INFINITY;
}

/* dB = floor x (1 - pos)^e: e = 1 is dB-linear, e = 2 rises fast (sharp),
 * e = 0.5 rises slowly (smooth). The bottom of travel mutes. */
float taper_fader(float pos, fader_curve_t curve)
{
    pos = clamp01(pos);
    if (pos <= FADER_MUTE_POS) {
        return 0.0f;
    }
    float e = (curve == FADER_SHARP) ? 2.0f : (curve == FADER_SMOOTH ? 0.5f : 1.0f);
    float att = powf(1.0f - pos, e);
    return db_to_gain(FADER_FLOOR_DB * att);
}

void taper_xfader(float x, xf_curve_t curve, float cut_in, float *gain_a, float *gain_b)
{
    x = clamp01(x);
    float a;
    float b;
    if (curve == XF_CUT && cut_in > 0.0f && cut_in < 0.5f) {
        b = (x >= cut_in) ? 1.0f : sinf(0.5f * MIXER_PI * x / cut_in);
        a = (x <= 1.0f - cut_in) ? 1.0f : cosf(0.5f * MIXER_PI * (x - (1.0f - cut_in)) / cut_in);
    } else {
        a = cosf(0.5f * MIXER_PI * x);
        b = sinf(0.5f * MIXER_PI * x);
    }
    /* Exact zeros at the ends; cos(pi/2) is not exactly zero in float. */
    if (x >= 1.0f) {
        a = 0.0f;
    }
    if (x <= 0.0f) {
        b = 0.0f;
    }
    *gain_a = clamp01(a);
    *gain_b = clamp01(b);
}

float taper_trim_db(float pos)
{
    return -TRIM_RANGE_DB + 2.0f * TRIM_RANGE_DB * clamp01(pos);
}

float taper_trim(float pos)
{
    return db_to_gain(taper_trim_db(pos));
}

/* Kill at full left, unity at center, +6 dB at full right. The left half is
 * (2 pos)^2, which falls smoothly to a true kill. */
float taper_eq(float pos)
{
    pos = clamp01(pos);
    if (pos <= 0.0f) {
        return 0.0f;
    }
    if (pos < 0.5f) {
        float t = 2.0f * pos;
        return t * t;
    }
    if (pos == 0.5f) {
        return 1.0f;
    }
    return db_to_gain(EQ_BOOST_DB * (2.0f * pos - 1.0f));
}

/* Master and headphone level: mute, then -60 dB to 0 dB, dB-linear. */
float taper_level(float pos)
{
    pos = clamp01(pos);
    if (pos <= FADER_MUTE_POS) {
        return 0.0f;
    }
    return db_to_gain(FADER_FLOOR_DB * (1.0f - pos));
}

void taper_hp_blend(float pos, float *cue, float *master)
{
    pos = clamp01(pos);
    *cue = (pos >= 1.0f) ? 0.0f : clamp01(cosf(0.5f * MIXER_PI * pos));
    *master = (pos <= 0.0f) ? 0.0f : clamp01(sinf(0.5f * MIXER_PI * pos));
}

float taper_echo_wet(float pos)
{
    pos = clamp01(pos);
    return pos * pos;
}

/* Left of center: low-pass from 20 kHz down to 20 Hz. Right of center:
 * high-pass from 20 Hz up to 20 kHz. Exponential in frequency. */
filter_target_t taper_filter(float pos)
{
    filter_target_t t = { FILTER_OFF, FILTER_FC_MAX, 0.0f };
    pos = clamp01(pos);
    const float ratio = FILTER_FC_MIN / FILTER_FC_MAX;
    if (pos < 0.5f) {
        t.mode = FILTER_LP;
        t.depth = (0.5f - pos) * 2.0f;
        t.fc = FILTER_FC_MAX * powf(ratio, t.depth);
    } else if (pos > 0.5f) {
        t.mode = FILTER_HP;
        t.depth = (pos - 0.5f) * 2.0f;
        t.fc = FILTER_FC_MIN * powf(1.0f / ratio, t.depth);
    }
    return t;
}

float svf_g(float fc, float fs)
{
    if (fc < FILTER_FC_MIN) {
        fc = FILTER_FC_MIN;
    }
    if (fc > FILTER_FC_MAX) {
        fc = FILTER_FC_MAX;
    }
    return tanf(MIXER_PI * fc / fs);
}

float svf_k(float q)
{
    return 1.0f / q;
}
