#include "conditioning.h"

#include "config.h"

#define CAL_MIN_SPAN (ADC_FULL_SCALE / 2u)

static float clamp01(float x)
{
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}

uint16_t hyst_update(hyst_t *h, uint16_t raw, uint16_t band)
{
    if (!h->init) {
        h->out = raw;
        h->init = true;
    } else if (raw > h->out + band) {
        h->out = (uint16_t)(raw - band);
    } else if ((uint32_t)raw + band < h->out) {
        h->out = (uint16_t)(raw + band);
    }
    return h->out;
}

void calib_default(calib_t *c)
{
    c->lo = (uint16_t)(ADC_FULL_SCALE / 50u);                    /* 2% */
    c->hi = (uint16_t)(ADC_FULL_SCALE - ADC_FULL_SCALE / 50u);   /* 98% */
    c->center = (uint16_t)(ADC_FULL_SCALE / 2u);
}

bool calib_is_sane(const calib_t *c, bool detent)
{
    if (c->hi <= c->lo || (uint32_t)(c->hi - c->lo) < CAL_MIN_SPAN) {
        return false;
    }
    if (detent) {
        uint32_t span = (uint32_t)(c->hi - c->lo);
        uint32_t margin = span / 5u; /* center within the middle 60% */
        if (c->center < c->lo + margin || c->center > c->hi - margin) {
            return false;
        }
    }
    return true;
}

float ctl_normalize(uint16_t v, const calib_t *c, bool detent)
{
    const float lo = (float)c->lo;
    const float hi = (float)c->hi;
    const float x = (float)v;

    if (!detent) {
        float p = (x - lo) / (hi - lo);
        return clamp01((p - END_ZONE) / (1.0f - 2.0f * END_ZONE));
    }

    const float zone = DETENT_ZONE * (hi - lo);
    const float center = (float)c->center;
    const float left_edge = center - zone;
    const float right_edge = center + zone;

    if (x >= left_edge && x <= right_edge) {
        return 0.5f;
    }
    if (x < left_edge) {
        float p = (x - lo) / (left_edge - lo);
        return 0.5f * clamp01((p - END_ZONE) / (1.0f - END_ZONE));
    }
    float p = (x - right_edge) / (hi - right_edge);
    return 0.5f + 0.5f * clamp01(p / (1.0f - END_ZONE));
}

void cal_begin(cal_session_t *s)
{
    s->active = true;
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        s->min[i] = UINT16_MAX;
        s->max[i] = 0u;
    }
}

void cal_observe(cal_session_t *s, const uint16_t raw[CTL_COUNT])
{
    if (!s->active) {
        return;
    }
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        if (raw[i] < s->min[i]) {
            s->min[i] = raw[i];
        }
        if (raw[i] > s->max[i]) {
            s->max[i] = raw[i];
        }
    }
}

unsigned cal_finish(cal_session_t *s, const uint16_t raw_now[CTL_COUNT], calib_t cal[CTL_COUNT])
{
    unsigned updated = 0;
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        if (s->max[i] <= s->min[i] || (uint32_t)(s->max[i] - s->min[i]) < CAL_MIN_SPAN) {
            continue;
        }
        calib_t c;
        c.lo = s->min[i];
        c.hi = s->max[i];
        bool detent = ctl_is_detent((ctl_id_t)i);
        c.center = detent ? raw_now[i] : (uint16_t)(((uint32_t)c.lo + c.hi) / 2u);
        if (!calib_is_sane(&c, detent)) {
            continue;
        }
        cal[i] = c;
        updated++;
    }
    s->active = false;
    return updated;
}
