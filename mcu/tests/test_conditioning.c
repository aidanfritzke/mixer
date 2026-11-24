#include "conditioning.h"
#include "debounce.h"
#include "settings.h"
#include "test.h"

static void test_hysteresis(void)
{
    hyst_t h = { 0, false };
    CHECK_EQ(hyst_update(&h, 1000, 24), 1000);
    CHECK_EQ(hyst_update(&h, 1020, 24), 1000); /* inside the band */
    CHECK_EQ(hyst_update(&h, 980, 24), 1000);
    CHECK_EQ(hyst_update(&h, 1030, 24), 1006); /* tracks with a lag of the band */
    CHECK_EQ(hyst_update(&h, 900, 24), 924);
    CHECK_EQ(hyst_update(&h, 0, 24), 24);
}

static void test_normalize_linear(void)
{
    calib_t c = { 1000, 61000, 31000 };
    CHECK_NEAR(ctl_normalize(1000, &c, false), 0.0, 1e-6);
    CHECK_NEAR(ctl_normalize(0, &c, false), 0.0, 1e-6);    /* below the end stop */
    CHECK_NEAR(ctl_normalize(61000, &c, false), 1.0, 1e-6);
    CHECK_NEAR(ctl_normalize(65000, &c, false), 1.0, 1e-6);
    CHECK_NEAR(ctl_normalize(31000, &c, false), 0.5, 1e-6);
    CHECK_NEAR(ctl_normalize(1500, &c, false), 0.0, 1e-6); /* inside the 1% end zone */
}

static void test_normalize_detent(void)
{
    calib_t c = { 1000, 61000, 32000 }; /* center off the midpoint */
    CHECK_NEAR(ctl_normalize(32000, &c, true), 0.5, 1e-6);
    CHECK_NEAR(ctl_normalize(32000 + 1700, &c, true), 0.5, 1e-6); /* inside +/-3% zone */
    CHECK_NEAR(ctl_normalize(32000 - 1700, &c, true), 0.5, 1e-6);
    CHECK(ctl_normalize(32000 + 2000, &c, true) > 0.5f);
    CHECK(ctl_normalize(32000 - 2000, &c, true) < 0.5f);
    CHECK_NEAR(ctl_normalize(1000, &c, true), 0.0, 1e-6);
    CHECK_NEAR(ctl_normalize(61000, &c, true), 1.0, 1e-6);
    /* Monotonic across the range */
    float prev = -1.0f;
    for (unsigned v = 0; v <= 65000; v += 500) {
        float p = ctl_normalize((uint16_t)v, &c, true);
        CHECK(p >= prev);
        prev = p;
    }
}

static void test_calibration_session(void)
{
    cal_session_t s;
    calib_t cal[CTL_COUNT];
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        calib_default(&cal[i]);
    }
    cal_begin(&s);
    uint16_t raw[CTL_COUNT];
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        raw[i] = 30000;
    }
    cal_observe(&s, raw);
    raw[CTL_FADER_A] = 500;
    raw[CTL_EQ_LOW_A] = 800;
    cal_observe(&s, raw);
    raw[CTL_FADER_A] = 64000;
    raw[CTL_EQ_LOW_A] = 63000;
    cal_observe(&s, raw);
    raw[CTL_EQ_LOW_A] = 33000; /* left at its detent */

    unsigned n = cal_finish(&s, raw, cal);
    CHECK_EQ(n, 2);
    CHECK(!s.active);
    CHECK_EQ(cal[CTL_FADER_A].lo, 500);
    CHECK_EQ(cal[CTL_FADER_A].hi, 64000);
    CHECK_EQ(cal[CTL_EQ_LOW_A].center, 33000);
    /* Controls not swept keep their previous calibration */
    calib_t def;
    calib_default(&def);
    CHECK_EQ(cal[CTL_MASTER].lo, def.lo);
}

static void test_settings_codec(void)
{
    settings_t s;
    settings_defaults(&s);
    CHECK(settings_valid(&s));
    CHECK_EQ(settings_sanitize(&s), 0);
    s.cal[3].lo = 1;
    CHECK(!settings_valid(&s)); /* CRC no longer matches */
    settings_seal(&s);
    CHECK(settings_valid(&s));
    s.xf_cut_in_permille = 500;
    s.cal[CTL_EQ_LOW_A].center = s.cal[CTL_EQ_LOW_A].lo; /* implausible detent */
    settings_seal(&s);
    CHECK_EQ(settings_sanitize(&s), 2);
    CHECK(settings_valid(&s));
    CHECK_EQ(sizeof(settings_t) % 4u, 0);
}

static void test_debounce(void)
{
    debounce_t d = { 0, false };
    CHECK_EQ(debounce_update(&d, true, 5), BTN_EVENT_NONE);
    CHECK_EQ(debounce_update(&d, false, 5), BTN_EVENT_NONE); /* bounce */
    int press_at = -1;
    for (int i = 0; i < 10; i++) {
        if (debounce_update(&d, true, 5) == BTN_EVENT_PRESS) {
            press_at = i;
        }
    }
    CHECK_EQ(press_at, 4);
    CHECK(d.pressed);
    int release_at = -1;
    for (int i = 0; i < 10; i++) {
        if (debounce_update(&d, false, 5) == BTN_EVENT_RELEASE) {
            release_at = i;
        }
    }
    CHECK_EQ(release_at, 4);
}

void suite_conditioning(void)
{
    RUN(test_hysteresis);
    RUN(test_normalize_linear);
    RUN(test_normalize_detent);
    RUN(test_calibration_session);
    RUN(test_settings_codec);
    RUN(test_debounce);
}
