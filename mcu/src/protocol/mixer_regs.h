/*
 * FPGA register map. Must match the Register map and Register bit fields
 * tables in docs/mixer_requirements_architecture_v1.md and the FPGA's
 * mixer_regs_pkg. Fixed-point values are right-aligned and sign-extended to
 * 32 bits.
 */
#ifndef MIXER_REGS_H
#define MIXER_REGS_H

#include <stdbool.h>
#include <stdint.h>

#define MIXER_ID_MAGIC            0x4D495852u /* "MIXR" */
#define MIXER_FPGA_MAJOR_REQUIRED 1u          /* register map version this firmware implements */

/* Addresses */
#define REG_ID             0x00u
#define REG_FPGA_REV       0x01u
#define REG_GIT_HASH       0x02u
#define REG_BUILD_TIME     0x03u
#define REG_STATUS         0x04u
#define REG_ERR_COUNT      0x05u
#define REG_CONTROL        0x06u
#define REG_COMMIT         0x07u
#define REG_SCRATCH        0x08u

#define REG_DECK_A         0x10u
#define REG_DECK_B         0x20u
#define DECK_TRIM          0x0u
#define DECK_EQ_LOW        0x1u
#define DECK_EQ_MID        0x2u
#define DECK_EQ_HIGH       0x3u
#define DECK_SVF_G         0x4u
#define DECK_SVF_K         0x5u
#define DECK_SVF_MODE      0x6u
#define DECK_GAIN          0x7u
#define DECK_CUE           0x8u
#define DECK_REG_COUNT     9u

#define REG_MASTER_GAIN    0x30u
#define REG_LIMIT_THRESH   0x31u
#define REG_HP_CUE_GAIN    0x38u
#define REG_HP_MASTER_GAIN 0x39u
#define REG_ECHO_DELAY     0x40u
#define REG_ECHO_FEEDBACK  0x41u
#define REG_ECHO_WET       0x42u
#define REG_ECHO_ON        0x43u
#define REG_SMOOTH_SHIFT   0x48u
#define REG_PEAK_A         0x50u
#define REG_PEAK_B         0x51u
#define REG_PEAK_ML        0x52u
#define REG_PEAK_MR        0x53u
#define REG_DISPLAY        0x58u

#define REG_SPACE          0x60u

/* FPGA_REV */
#define FPGA_REV_MAJOR(v)  (((v) >> 24) & 0xFFu)
#define FPGA_REV_MINOR(v)  (((v) >> 16) & 0xFFu)
#define FPGA_REV_PATCH(v)  ((v) & 0xFFFFu)

/* GIT_HASH */
#define GIT_HASH_DIRTY     (1u << 0)
#define GIT_HASH_VALUE(v)  ((v) >> 4)

/* STATUS */
#define STATUS_READY       (1u << 0)
#define STATUS_MUTED       (1u << 1)
#define STATUS_LINK_LOST   (1u << 2)
#define STATUS_CLIP_MASTER (1u << 3)
#define STATUS_CLIP_HP     (1u << 4)
#define STATUS_OVERFLOW    (1u << 5)
#define STATUS_TEST_ACTIVE (1u << 6)
#define STATUS_STANDALONE  (1u << 7)
#define STATUS_SW_Pos      16u
#define STATUS_SW(v)       (((v) >> STATUS_SW_Pos) & 0xFFu)

/* ERR_COUNT */
#define ERR_COUNT_CRC(v)   ((v) >> 16)
#define ERR_COUNT_FRAME(v) ((v) & 0xFFFFu)

/* CONTROL */
#define CONTROL_MUTE           (1u << 0)
#define CONTROL_SPLIT_CUE      (1u << 1)
#define CONTROL_CLEAR_OVERFLOW (1u << 2) /* write 1 to clear; reads 0 */

/* COMMIT */
#define COMMIT_APPLY       1u

/* SVF_MODE */
#define SVF_MODE_OFF       0u
#define SVF_MODE_LP        1u
#define SVF_MODE_HP        2u

/* SMOOTH_SHIFT */
#define SMOOTH_SHIFT(normal, xfader) (((uint32_t)(normal) & 0xFu) | (((uint32_t)(xfader) & 0xFu) << 4))

/* DISPLAY: four 7-bit segment patterns, digit 0 (rightmost) in [6:0],
 * digit 3 (leftmost) in [27:21]; bit 0 = segment a ... bit 6 = segment g. */
#define DISPLAY_DIGIT_BITS 7u

/* Basys 3 switches as reported in STATUS (architecture: Basys 3 switches) */
#define SW_FADER_CURVE(sw) ((sw) & 0x3u) /* SW0-SW1 */
#define SW_XF_CUT(sw)      (((sw) >> 2) & 0x1u) /* SW2 */

/* Writable parameter registers: the set written on a full refresh. */
static inline bool reg_is_param(uint8_t a)
{
    return a == REG_CONTROL ||
           (a >= REG_DECK_A && a < REG_DECK_A + DECK_REG_COUNT) ||
           (a >= REG_DECK_B && a < REG_DECK_B + DECK_REG_COUNT) ||
           a == REG_MASTER_GAIN || a == REG_LIMIT_THRESH ||
           a == REG_HP_CUE_GAIN || a == REG_HP_MASTER_GAIN ||
           (a >= REG_ECHO_DELAY && a <= REG_ECHO_ON) ||
           a == REG_SMOOTH_SHIFT || a == REG_DISPLAY;
}

#endif /* MIXER_REGS_H */
