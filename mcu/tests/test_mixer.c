#include "config.h"
#include "fixed.h"
#include "mixer.h"
#include "test.h"

static void setup(mixer_t *m, ui_state_t *ui, regimage_t *img, float pos[CTL_COUNT])
{
    mixer_init(m, 0.03f);
    ui_state_default(ui);
    regimage_init(img);
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        pos[i] = 0.5f;
    }
}

static void test_register_values(void)
{
    mixer_t m;
    ui_state_t ui;
    regimage_t img;
    float pos[CTL_COUNT];
    setup(&m, &ui, &img, pos);

    pos[CTL_FADER_A] = 1.0f;
    pos[CTL_FADER_B] = 0.0f;
    pos[CTL_XFADER] = 0.0f; /* full A */
    pos[CTL_MASTER] = 1.0f;
    pos[CTL_TRIM_A] = 1.0f;
    pos[CTL_EQ_HIGH_B] = 0.0f;
    ui.cue_b = true;
    ui.split_cue = true;
    mixer_update(&m, pos, &ui, 0x1u /* linear, blend */, 0, &img);

    CHECK_EQ(img.val[REG_DECK_A + DECK_GAIN], Q4_20(1.0f));
    CHECK_EQ(img.val[REG_DECK_B + DECK_GAIN], 0u);
    CHECK_EQ(img.val[REG_DECK_A + DECK_EQ_MID], Q4_20(1.0f));
    CHECK_EQ(img.val[REG_DECK_B + DECK_EQ_HIGH], 0u); /* kill */
    CHECK_NEAR(fixed_to_float((int32_t)img.val[REG_DECK_A + DECK_TRIM], 20), 3.98107, 1e-4);
    CHECK_EQ(img.val[REG_DECK_A + DECK_SVF_MODE], SVF_MODE_OFF);
    CHECK_EQ(img.val[REG_DECK_A + DECK_SVF_K], Q2_22(1.0f));
    CHECK_EQ(img.val[REG_DECK_B + DECK_CUE], 1u);
    CHECK_EQ(img.val[REG_DECK_A + DECK_CUE], 0u);
    CHECK_EQ(img.val[REG_MASTER_GAIN], Q4_20(1.0f));
    CHECK_EQ(img.val[REG_LIMIT_THRESH], Q5_26(LIMIT_THRESH_LINEAR));
    CHECK_EQ(img.val[REG_ECHO_DELAY], 24007u); /* 1 beat at 120 BPM */
    CHECK_EQ(img.val[REG_ECHO_FEEDBACK], Q4_20(ECHO_FEEDBACK));
    CHECK(fixed_to_float((int32_t)img.val[REG_ECHO_FEEDBACK], 20) <= 0.9f);
    CHECK_EQ(img.val[REG_ECHO_ON], 0u);
    CHECK_EQ(img.val[REG_SMOOTH_SHIFT], SMOOTH_SHIFT(SMOOTH_SHIFT_NORMAL, SMOOTH_SHIFT_XF_BLEND));
    CHECK_EQ(img.val[REG_CONTROL], CONTROL_SPLIT_CUE);

    /* The mixer never touches the MUTE bit the session owns. */
    img.val[REG_CONTROL] |= CONTROL_MUTE;
    mixer_update(&m, pos, &ui, 0x1u, 1, &img);
    CHECK_EQ(img.val[REG_CONTROL], CONTROL_MUTE | CONTROL_SPLIT_CUE);
}

static void test_headroom_limits(void)
{
    /* Worst case for PR-04: every gain at maximum stays inside the documented limits. */
    mixer_t m;
    ui_state_t ui;
    regimage_t img;
    float pos[CTL_COUNT];
    setup(&m, &ui, &img, pos);
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        pos[i] = 1.0f;
    }
    pos[CTL_XFADER] = 0.5f;
    mixer_update(&m, pos, &ui, 0x2u, 0, &img);
    CHECK(fixed_to_float((int32_t)img.val[REG_MASTER_GAIN], 20) <= 1.0f);
    CHECK(fixed_to_float((int32_t)img.val[REG_HP_MASTER_GAIN], 20) <= 1.0f);
    CHECK(fixed_to_float((int32_t)img.val[REG_DECK_A + DECK_GAIN], 20) <= 1.0f);
    CHECK_NEAR(fixed_to_float((int32_t)img.val[REG_DECK_A + DECK_EQ_LOW], 20), 1.99526, 1e-4);
    CHECK(fixed_to_float((int32_t)img.val[REG_DECK_A + DECK_SVF_G], 22) < 4.0f);
}

static void test_filter_mode_arming(void)
{
    filter_ctl_t f;
    filter_ctl_init(&f);
    filter_mode_t mode;
    float g;

    /* From center into low-pass: g is sent first, the mode follows 10 ms later. */
    filter_ctl_update(&f, 0.3f, FPGA_FS_HZ, 100, &mode, &g);
    CHECK_EQ(mode, FILTER_OFF);
    float g_lp = g;
    filter_ctl_update(&f, 0.3f, FPGA_FS_HZ, 105, &mode, &g);
    CHECK_EQ(mode, FILTER_OFF);
    filter_ctl_update(&f, 0.3f, FPGA_FS_HZ, 110, &mode, &g);
    CHECK_EQ(mode, FILTER_LP);
    CHECK_NEAR(g, g_lp, 1e-6);

    /* Sweeping within low-pass changes g at once. */
    filter_ctl_update(&f, 0.1f, FPGA_FS_HZ, 111, &mode, &g);
    CHECK_EQ(mode, FILTER_LP);
    CHECK(g < g_lp);

    /* Back to center: off at once. */
    filter_ctl_update(&f, 0.5f, FPGA_FS_HZ, 112, &mode, &g);
    CHECK_EQ(mode, FILTER_OFF);

    /* Jumping straight from low-pass to high-pass passes through off. */
    filter_ctl_update(&f, 0.2f, FPGA_FS_HZ, 200, &mode, &g);
    filter_ctl_update(&f, 0.2f, FPGA_FS_HZ, 210, &mode, &g);
    CHECK_EQ(mode, FILTER_LP);
    filter_ctl_update(&f, 0.8f, FPGA_FS_HZ, 211, &mode, &g);
    CHECK_EQ(mode, FILTER_OFF);
    filter_ctl_update(&f, 0.8f, FPGA_FS_HZ, 221, &mode, &g);
    CHECK_EQ(mode, FILTER_HP);
}

static void test_curves_from_switches(void)
{
    CHECK_EQ(fader_curve_from_switches(0x0), FADER_SMOOTH);
    CHECK_EQ(fader_curve_from_switches(0x1), FADER_LINEAR);
    CHECK_EQ(fader_curve_from_switches(0x2), FADER_SHARP);
    CHECK_EQ(fader_curve_from_switches(0x3), FADER_SHARP);
    CHECK_EQ(xf_curve_from_switches(0x0), XF_BLEND);
    CHECK_EQ(xf_curve_from_switches(0x4), XF_CUT);
}

void suite_mixer(void)
{
    RUN(test_register_values);
    RUN(test_headroom_limits);
    RUN(test_filter_mode_arming);
    RUN(test_curves_from_switches);
}
