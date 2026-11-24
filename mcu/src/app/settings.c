#include "settings.h"

#include <stddef.h>
#include <string.h>

#include "config.h"
#include "crc.h"

void settings_defaults(settings_t *s)
{
    memset(s, 0, sizeof(*s));
    s->magic = SETTINGS_MAGIC;
    s->version = SETTINGS_VERSION;
    s->size = (uint16_t)sizeof(*s);
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        calib_default(&s->cal[i]);
    }
    s->xf_cut_in_permille = XF_CUT_IN_DEFAULT_PERMILLE;
    settings_seal(s);
}

void settings_seal(settings_t *s)
{
    s->crc = crc32(s, offsetof(settings_t, crc));
}

bool settings_valid(const settings_t *s)
{
    return s->magic == SETTINGS_MAGIC && s->version == SETTINGS_VERSION &&
           s->size == sizeof(*s) && s->crc == crc32(s, offsetof(settings_t, crc));
}

unsigned settings_sanitize(settings_t *s)
{
    unsigned repaired = 0;
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        if (!calib_is_sane(&s->cal[i], ctl_is_detent((ctl_id_t)i))) {
            calib_default(&s->cal[i]);
            repaired++;
        }
    }
    if (s->xf_cut_in_permille < XF_CUT_IN_MIN_PERMILLE || s->xf_cut_in_permille > XF_CUT_IN_MAX_PERMILLE) {
        s->xf_cut_in_permille = XF_CUT_IN_DEFAULT_PERMILLE;
        repaired++;
    }
    if (repaired != 0u) {
        settings_seal(s);
    }
    return repaired;
}
