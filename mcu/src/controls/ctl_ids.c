#include "ctl_ids.h"

static const char *const k_names[CTL_COUNT] = {
    [CTL_FADER_A] = "fader_a",       [CTL_FADER_B] = "fader_b",
    [CTL_XFADER] = "xfader",         [CTL_FILTER_A] = "filter_a",
    [CTL_FILTER_B] = "filter_b",     [CTL_MASTER] = "master",
    [CTL_HP_LEVEL] = "hp_level",     [CTL_HP_BLEND] = "hp_blend",
    [CTL_ECHO_LEVEL] = "echo_level", [CTL_TRIM_A] = "trim_a",
    [CTL_TRIM_B] = "trim_b",         [CTL_EQ_LOW_A] = "eq_low_a",
    [CTL_EQ_MID_A] = "eq_mid_a",     [CTL_EQ_HIGH_A] = "eq_high_a",
    [CTL_EQ_LOW_B] = "eq_low_b",     [CTL_EQ_MID_B] = "eq_mid_b",
    [CTL_EQ_HIGH_B] = "eq_high_b",
};

const char *ctl_name(ctl_id_t id)
{
    return ((unsigned)id < CTL_COUNT) ? k_names[id] : "?";
}
