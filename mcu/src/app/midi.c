#include "midi.h"

#include <math.h>

#define CH_DECK_A 1u
#define CH_DECK_B 2u
#define CH_MASTER 3u

const midi_map_t midi_ctl_map[CTL_COUNT] = {
    [CTL_TRIM_A] = { CH_DECK_A, 20 },    [CTL_EQ_HIGH_A] = { CH_DECK_A, 21 },
    [CTL_EQ_MID_A] = { CH_DECK_A, 22 },  [CTL_EQ_LOW_A] = { CH_DECK_A, 23 },
    [CTL_FILTER_A] = { CH_DECK_A, 24 },  [CTL_FADER_A] = { CH_DECK_A, 25 },
    [CTL_TRIM_B] = { CH_DECK_B, 20 },    [CTL_EQ_HIGH_B] = { CH_DECK_B, 21 },
    [CTL_EQ_MID_B] = { CH_DECK_B, 22 },  [CTL_EQ_LOW_B] = { CH_DECK_B, 23 },
    [CTL_FILTER_B] = { CH_DECK_B, 24 },  [CTL_FADER_B] = { CH_DECK_B, 25 },
    [CTL_XFADER] = { CH_MASTER, 20 },    [CTL_MASTER] = { CH_MASTER, 21 },
    [CTL_HP_LEVEL] = { CH_MASTER, 22 },  [CTL_HP_BLEND] = { CH_MASTER, 23 },
    [CTL_ECHO_LEVEL] = { CH_MASTER, 24 },
};

const midi_map_t midi_btn_map[BTN_COUNT] = {
    [BTN_CUE_A] = { CH_DECK_A, 26 },   [BTN_CUE_B] = { CH_DECK_B, 26 },
    [BTN_ECHO_ON] = { CH_MASTER, 25 }, [BTN_BEAT] = { CH_MASTER, 26 },
    [BTN_TAP] = { CH_MASTER, 27 },     [BTN_SPLIT] = { CH_MASTER, 28 },
};

uint8_t midi_value(float pos)
{
    if (pos <= 0.0f) {
        return 0u;
    }
    if (pos >= 1.0f) {
        return 127u;
    }
    return (uint8_t)floorf(pos * 127.0f + 0.5f);
}

size_t midi_cc(uint8_t out[3], uint8_t channel, uint8_t cc, uint8_t value)
{
    out[0] = (uint8_t)(0xB0u | ((channel - 1u) & 0x0Fu));
    out[1] = (uint8_t)(cc & 0x7Fu);
    out[2] = (uint8_t)(value & 0x7Fu);
    return 3u;
}
