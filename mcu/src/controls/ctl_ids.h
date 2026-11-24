/*
 * Identifiers for the 17 analog controls and 6 buttons.
 */
#ifndef CTL_IDS_H
#define CTL_IDS_H

#include <stdbool.h>

typedef enum {
    /* Direct ADC inputs, in scan order */
    CTL_FADER_A,
    CTL_FADER_B,
    CTL_XFADER,
    CTL_FILTER_A,
    CTL_FILTER_B,
    CTL_MASTER,
    CTL_HP_LEVEL,
    CTL_HP_BLEND,
    CTL_ECHO_LEVEL,
    /* 74HC4051 inputs Y0-Y7, in select order */
    CTL_TRIM_A,
    CTL_TRIM_B,
    CTL_EQ_LOW_A,
    CTL_EQ_MID_A,
    CTL_EQ_HIGH_A,
    CTL_EQ_LOW_B,
    CTL_EQ_MID_B,
    CTL_EQ_HIGH_B,
    CTL_COUNT
} ctl_id_t;

#define CTL_DIRECT_COUNT 9u
#define CTL_MUX_FIRST    CTL_TRIM_A
#define CTL_MUX_COUNT    8u

typedef enum {
    BTN_CUE_A,
    BTN_CUE_B,
    BTN_ECHO_ON,
    BTN_BEAT,
    BTN_TAP,
    BTN_SPLIT,
    BTN_COUNT
} btn_id_t;

/* Center-detent knobs: EQ and filter (architecture: Platform). */
static inline bool ctl_is_detent(ctl_id_t id)
{
    return id == CTL_FILTER_A || id == CTL_FILTER_B ||
           (id >= CTL_EQ_LOW_A && id <= CTL_EQ_HIGH_B);
}

const char *ctl_name(ctl_id_t id);

#endif /* CTL_IDS_H */
