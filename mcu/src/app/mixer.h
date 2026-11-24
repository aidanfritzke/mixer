/*
 * Mixer mapping: control positions and button states to FPGA register
 * values. Pure logic; no hardware access.
 */
#ifndef MIXER_H
#define MIXER_H

#include <stdbool.h>
#include <stdint.h>

#include "ctl_ids.h"
#include "regimage.h"
#include "tapers.h"

typedef struct {
    bool cue_a;
    bool cue_b;
    bool echo_on;
    bool split_cue;
    uint8_t frac_idx; /* selected beat fraction */
    float bpm;
} ui_state_t;

/* Sweep filter mode changes: g must settle before a new mode fades in, or
 * the filter would briefly sound at the previous side's cutoff. */
typedef struct {
    filter_mode_t mode;      /* mode sent to the FPGA */
    filter_mode_t arm_mode;  /* mode waiting for g to settle */
    bool arming;
    uint32_t arm_until_ms;
    float g;
} filter_ctl_t;

typedef struct {
    filter_ctl_t filter[2];
    float xf_cut_in;           /* fraction of crossfader travel */
    unsigned echo_frac_effective;
} mixer_t;

void ui_state_default(ui_state_t *ui);
void mixer_init(mixer_t *m, float xf_cut_in);
void filter_ctl_init(filter_ctl_t *f);
void filter_ctl_update(filter_ctl_t *f, float pos, float fs, uint32_t now_ms,
                       filter_mode_t *mode, float *g);

fader_curve_t fader_curve_from_switches(uint32_t sw);
xf_curve_t xf_curve_from_switches(uint32_t sw);

/* Writes every parameter register except DISPLAY and the CONTROL MUTE bit,
 * which the display and the session own. sw holds the Basys 3 switch states
 * from STATUS. */
void mixer_update(mixer_t *m, const float pos[CTL_COUNT], const ui_state_t *ui,
                  uint32_t sw, uint32_t now_ms, regimage_t *img);

#endif /* MIXER_H */
