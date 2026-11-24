#include "mixer.h"

#include "config.h"
#include "fixed.h"
#include "mixer_regs.h"
#include "tap_tempo.h"

typedef struct {
    ctl_id_t trim, eq_low, eq_mid, eq_high, filter, fader;
} deck_ctls_t;

static const deck_ctls_t k_deck[2] = {
    { CTL_TRIM_A, CTL_EQ_LOW_A, CTL_EQ_MID_A, CTL_EQ_HIGH_A, CTL_FILTER_A, CTL_FADER_A },
    { CTL_TRIM_B, CTL_EQ_LOW_B, CTL_EQ_MID_B, CTL_EQ_HIGH_B, CTL_FILTER_B, CTL_FADER_B },
};

void ui_state_default(ui_state_t *ui)
{
    ui->cue_a = false;
    ui->cue_b = false;
    ui->echo_on = false;
    ui->split_cue = false;
    ui->frac_idx = BEAT_FRACTIONS - 1u; /* 1 beat */
    ui->bpm = BPM_DEFAULT;
}

void filter_ctl_init(filter_ctl_t *f)
{
    f->mode = FILTER_OFF;
    f->arm_mode = FILTER_OFF;
    f->arming = false;
    f->arm_until_ms = 0u;
    f->g = svf_g(FILTER_FC_MAX, FPGA_FS_HZ);
}

void mixer_init(mixer_t *m, float xf_cut_in)
{
    filter_ctl_init(&m->filter[0]);
    filter_ctl_init(&m->filter[1]);
    m->xf_cut_in = xf_cut_in;
    m->echo_frac_effective = BEAT_FRACTIONS - 1u;
}

void filter_ctl_update(filter_ctl_t *f, float pos, float fs, uint32_t now_ms,
                       filter_mode_t *mode, float *g)
{
    filter_target_t t = taper_filter(pos);

    if (t.mode == FILTER_OFF) {
        /* Center: the FPGA plays the dry signal, so g can stay where it is. */
        f->mode = FILTER_OFF;
        f->arming = false;
    } else {
        f->g = svf_g(t.fc, fs);
        if (f->mode != t.mode) {
            if (!f->arming || f->arm_mode != t.mode) {
                /* Fade out any other mode, send the new g, and wait for it to settle. */
                f->mode = FILTER_OFF;
                f->arming = true;
                f->arm_mode = t.mode;
                f->arm_until_ms = now_ms + FILTER_ARM_MS;
            } else if ((int32_t)(now_ms - f->arm_until_ms) >= 0) {
                f->mode = t.mode;
                f->arming = false;
            }
        }
    }
    *mode = f->mode;
    *g = f->g;
}

fader_curve_t fader_curve_from_switches(uint32_t sw)
{
    switch (SW_FADER_CURVE(sw)) {
    case 0u:
        return FADER_SMOOTH;
    case 1u:
        return FADER_LINEAR;
    default:
        return FADER_SHARP;
    }
}

xf_curve_t xf_curve_from_switches(uint32_t sw)
{
    return SW_XF_CUT(sw) ? XF_CUT : XF_BLEND;
}

static uint32_t svf_mode_reg(filter_mode_t m)
{
    return m == FILTER_LP ? SVF_MODE_LP : (m == FILTER_HP ? SVF_MODE_HP : SVF_MODE_OFF);
}

void mixer_update(mixer_t *m, const float pos[CTL_COUNT], const ui_state_t *ui,
                  uint32_t sw, uint32_t now_ms, regimage_t *img)
{
    const fader_curve_t fcurve = fader_curve_from_switches(sw);
    const xf_curve_t xcurve = xf_curve_from_switches(sw);

    float xf_gain[2];
    taper_xfader(pos[CTL_XFADER], xcurve, m->xf_cut_in, &xf_gain[0], &xf_gain[1]);

    const float k = svf_k(FILTER_Q);
    const bool cue[2] = { ui->cue_a, ui->cue_b };

    for (unsigned d = 0; d < 2u; d++) {
        const deck_ctls_t *c = &k_deck[d];
        const uint8_t base = d == 0u ? REG_DECK_A : REG_DECK_B;
        filter_mode_t mode;
        float g;
        filter_ctl_update(&m->filter[d], pos[c->filter], FPGA_FS_HZ, now_ms, &mode, &g);

        regimage_set(img, base + DECK_TRIM, Q4_20(taper_trim(pos[c->trim])));
        regimage_set(img, base + DECK_EQ_LOW, Q4_20(taper_eq(pos[c->eq_low])));
        regimage_set(img, base + DECK_EQ_MID, Q4_20(taper_eq(pos[c->eq_mid])));
        regimage_set(img, base + DECK_EQ_HIGH, Q4_20(taper_eq(pos[c->eq_high])));
        regimage_set(img, base + DECK_SVF_G, Q2_22(g));
        regimage_set(img, base + DECK_SVF_K, Q2_22(k));
        regimage_set(img, base + DECK_SVF_MODE, svf_mode_reg(mode));
        regimage_set(img, base + DECK_GAIN, Q4_20(taper_fader(pos[c->fader], fcurve) * xf_gain[d]));
        regimage_set(img, base + DECK_CUE, cue[d] ? 1u : 0u);
    }

    regimage_set(img, REG_MASTER_GAIN, Q4_20(taper_level(pos[CTL_MASTER])));
    regimage_set(img, REG_LIMIT_THRESH, Q5_26(LIMIT_THRESH_LINEAR));

    float blend_cue;
    float blend_master;
    taper_hp_blend(pos[CTL_HP_BLEND], &blend_cue, &blend_master);
    const float hp_level = taper_level(pos[CTL_HP_LEVEL]);
    regimage_set(img, REG_HP_CUE_GAIN, Q4_20(blend_cue * hp_level));
    regimage_set(img, REG_HP_MASTER_GAIN, Q4_20(blend_master * hp_level));

    regimage_set(img, REG_ECHO_DELAY,
                 echo_delay_samples(ui->bpm, ui->frac_idx, FPGA_FS_HZ, &m->echo_frac_effective));
    regimage_set(img, REG_ECHO_FEEDBACK, Q4_20(ECHO_FEEDBACK));
    regimage_set(img, REG_ECHO_WET, Q4_20(taper_echo_wet(pos[CTL_ECHO_LEVEL])));
    regimage_set(img, REG_ECHO_ON, ui->echo_on ? 1u : 0u);

    regimage_set(img, REG_SMOOTH_SHIFT,
                 SMOOTH_SHIFT(SMOOTH_SHIFT_NORMAL,
                              xcurve == XF_CUT ? SMOOTH_SHIFT_XF_CUT : SMOOTH_SHIFT_XF_BLEND));

    uint32_t control = regimage_get(img, REG_CONTROL) & CONTROL_MUTE;
    if (ui->split_cue) {
        control |= CONTROL_SPLIT_CUE;
    }
    regimage_set(img, REG_CONTROL, control);
}
