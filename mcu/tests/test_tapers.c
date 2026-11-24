#include "config.h"
#include "tapers.h"
#include "test.h"

static void test_fader_curves(void)
{
    CHECK_EQ(taper_fader(0.0f, FADER_LINEAR), 0);
    CHECK_EQ(taper_fader(0.004f, FADER_LINEAR), 0); /* bottom of travel mutes */
    CHECK_NEAR(taper_fader(1.0f, FADER_LINEAR), 1.0, 1e-6);
    CHECK_NEAR(gain_to_db(taper_fader(0.5f, FADER_LINEAR)), -30.0, 1e-3);
    CHECK_NEAR(gain_to_db(taper_fader(0.5f, FADER_SHARP)), -15.0, 1e-3);
    CHECK_NEAR(gain_to_db(taper_fader(0.5f, FADER_SMOOTH)), -42.4264, 1e-3);
    CHECK(gain_to_db(taper_fader(0.006f, FADER_LINEAR)) > -60.1f); /* -60 dB just above mute */
    /* Monotonic */
    for (int c = 0; c < 3; c++) {
        float prev = 0.0f;
        for (int i = 0; i <= 100; i++) {
            float g = taper_fader((float)i / 100.0f, (fader_curve_t)c);
            CHECK(g >= prev);
            prev = g;
        }
    }
}

static void test_xfader_blend(void)
{
    float a;
    float b;
    taper_xfader(0.0f, XF_BLEND, 0.03f, &a, &b);
    CHECK_NEAR(a, 1.0, 1e-6);
    CHECK_EQ(b, 0);
    taper_xfader(1.0f, XF_BLEND, 0.03f, &a, &b);
    CHECK_EQ(a, 0);
    CHECK_NEAR(b, 1.0, 1e-6);
    taper_xfader(0.5f, XF_BLEND, 0.03f, &a, &b);
    CHECK_NEAR(gain_to_db(a), -3.0103, 1e-3);
    CHECK_NEAR(a * a + b * b, 1.0, 1e-5); /* constant power */
}

static void test_xfader_cut(void)
{
    float a;
    float b;
    taper_xfader(0.0f, XF_CUT, 0.03f, &a, &b);
    CHECK_NEAR(a, 1.0, 1e-6);
    CHECK_EQ(b, 0);
    taper_xfader(0.03f, XF_CUT, 0.03f, &a, &b);
    CHECK_NEAR(a, 1.0, 1e-6);
    CHECK_NEAR(b, 1.0, 1e-6); /* full level by the cut-in point */
    taper_xfader(0.5f, XF_CUT, 0.03f, &a, &b);
    CHECK_NEAR(a, 1.0, 1e-6);
    CHECK_NEAR(b, 1.0, 1e-6);
    taper_xfader(0.985f, XF_CUT, 0.03f, &a, &b);
    CHECK(a > 0.0f && a < 1.0f);
    taper_xfader(1.0f, XF_CUT, 0.03f, &a, &b);
    CHECK_EQ(a, 0);
}

static void test_eq_trim_level(void)
{
    CHECK_EQ(taper_eq(0.0f), 0);                       /* full kill */
    CHECK_NEAR(taper_eq(0.5f), 1.0, 1e-6);             /* unity at the detent */
    CHECK_NEAR(gain_to_db(taper_eq(1.0f)), 6.0, 1e-3); /* +6 dB */
    CHECK_NEAR(taper_eq(0.25f), 0.25, 1e-6);
    CHECK_NEAR(gain_to_db(taper_trim(0.0f)), -12.0, 1e-3);
    CHECK_NEAR(gain_to_db(taper_trim(0.5f)), 0.0, 1e-3);
    CHECK_NEAR(gain_to_db(taper_trim(1.0f)), 12.0, 1e-3);
    CHECK_EQ(taper_level(0.0f), 0);
    CHECK_NEAR(taper_level(1.0f), 1.0, 1e-6); /* master tops out at 0 dB */
    float cue;
    float master;
    taper_hp_blend(0.0f, &cue, &master);
    CHECK_NEAR(cue, 1.0, 1e-6);
    CHECK_EQ(master, 0);
    taper_hp_blend(1.0f, &cue, &master);
    CHECK_EQ(cue, 0);
    CHECK_NEAR(master, 1.0, 1e-6);
}

static void test_filter(void)
{
    filter_target_t t = taper_filter(0.5f);
    CHECK_EQ(t.mode, FILTER_OFF);
    t = taper_filter(0.0f);
    CHECK_EQ(t.mode, FILTER_LP);
    CHECK_NEAR(t.fc, FILTER_FC_MIN, 0.01);
    t = taper_filter(0.4999f);
    CHECK_EQ(t.mode, FILTER_LP);
    CHECK(t.fc > 19900.0f); /* low-pass starts at 20 kHz */
    t = taper_filter(1.0f);
    CHECK_EQ(t.mode, FILTER_HP);
    CHECK_NEAR(t.fc, FILTER_FC_MAX, 1.0);
    t = taper_filter(0.5001f);
    CHECK(t.fc < 20.1f); /* high-pass starts at 20 Hz */

    /* g stays below 4 so it fits Q2.22 */
    CHECK(svf_g(FILTER_FC_MAX, FPGA_FS_HZ) < 4.0f);
    CHECK(svf_g(1.0e6f, FPGA_FS_HZ) < 4.0f); /* clamped */
    CHECK_NEAR(svf_g(1000.0f, FPGA_FS_HZ), 0.065522, 1e-5);
    CHECK_NEAR(svf_k(FILTER_Q), 1.0, 1e-6);
}

void suite_tapers(void)
{
    RUN(test_fader_curves);
    RUN(test_xfader_blend);
    RUN(test_xfader_cut);
    RUN(test_eq_trim_level);
    RUN(test_filter);
}
