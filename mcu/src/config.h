/*
 * Firmware-wide constants. Values that the architecture document specifies
 * cite it; the rest are tuning defaults.
 */
#ifndef CONFIG_H
#define CONFIG_H

/* Clocks */
#define SYSCLK_HZ        180000000u
#define APB1_HZ          45000000u
#define APB2_HZ          90000000u
#define APB1_TIMER_HZ    90000000u
#define CTRL_TICK_HZ     1000u

/* FPGA sample rate: 100 MHz x 59 / (5 x 12) / 2048 (architecture: Clocking). */
#define FPGA_FS_HZ       48014.3229f

#define MIXER_PI         3.14159265f

/* Control conditioning */
#define HYST_BAND        24u      /* 16-bit scale; 1.5 LSB of the 12-bit ADC */
#define DETENT_ZONE      0.03f    /* +/- fraction of travel around center */
#define END_ZONE         0.01f    /* fraction of travel clamped at each end */
#define BOOT_SETTLE_MS   500u     /* no display or MIDI events before this */

/* Tapers (architecture: Mapping) */
#define FADER_FLOOR_DB   (-60.0f)
#define FADER_MUTE_POS   0.005f
#define TRIM_RANGE_DB    12.0f
#define EQ_BOOST_DB      6.0f
#define FILTER_FC_MIN    20.0f
#define FILTER_FC_MAX    20000.0f
#define FILTER_Q         1.0f
#define FILTER_ARM_MS    10u      /* g settles before a filter mode fades in */
#define XF_CUT_IN_DEFAULT_PERMILLE 30u
#define XF_CUT_IN_MIN_PERMILLE     5u
#define XF_CUT_IN_MAX_PERMILLE     100u

/* Master section */
#define LIMIT_THRESH_LINEAR 0.70795f /* -3 dBFS */
#define ECHO_FEEDBACK       0.6f     /* at most 0.9 (architecture: Echo) */
#define ECHO_MAX_DELAY      32767u

/* Smoothing shift values: time constant about 2^n samples at 48 kHz */
#define SMOOTH_SHIFT_NORMAL   8u /* 5.3 ms */
#define SMOOTH_SHIFT_XF_BLEND 7u /* 2.7 ms */
#define SMOOTH_SHIFT_XF_CUT   5u /* 0.7 ms */

/* Tap tempo */
#define BPM_MIN          70.0f
#define BPM_MAX          180.0f
#define BPM_DEFAULT      120.0f
#define TAP_RESET_MS     2000u
#define TAP_AVERAGE      4u

/* Buttons and display */
#define DEBOUNCE_MS      5u
#define DISPLAY_HOLD_MS  2000u

/* FPGA link */
#define LINK_REFRESH_MS      1000u /* full register resend */
#define LINK_RETRY_MS        100u
#define LINK_INCOMPAT_RETRY_MS 1000u
#define LINK_READ_FAIL_LIMIT 10u

/* Watchdog */
#define IWDG_TIMEOUT_MS  250u

#endif /* CONFIG_H */
