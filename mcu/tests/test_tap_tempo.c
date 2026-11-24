#include "config.h"
#include "tap_tempo.h"
#include "test.h"

static void test_taps(void)
{
    tap_tempo_t t;
    tap_init(&t, 120.0f);
    CHECK(!tap_press(&t, 1000)); /* first tap only starts timing */
    CHECK(!tap_press(&t, 1500)); /* 500 ms = 120 BPM: same value, so no change reported */
    CHECK_NEAR(t.bpm, 120.0, 1e-3);
    (void)tap_press(&t, 1500 + 469);
    (void)tap_press(&t, 1969 + 469);
    (void)tap_press(&t, 2438 + 469);
    (void)tap_press(&t, 2907 + 469);
    CHECK_NEAR(t.bpm, 60000.0 / 469.0, 0.01); /* last 4 intervals */

    /* A pause over 2 s starts over without changing the tempo */
    float before = t.bpm;
    CHECK(!tap_press(&t, 10000));
    CHECK_NEAR(t.bpm, before, 1e-6);
    (void)tap_press(&t, 10300); /* 200 BPM clamps to 180 */
    CHECK_NEAR(t.bpm, BPM_MAX, 1e-6);
    (void)tap_press(&t, 13000);
    (void)tap_press(&t, 14500); /* 40 BPM clamps to 70 */
    CHECK_NEAR(t.bpm, BPM_MIN, 1e-6);
}

static void test_echo_delay(void)
{
    unsigned eff = 99;
    uint32_t d = echo_delay_samples(120.0f, 3, FPGA_FS_HZ, &eff);
    CHECK_EQ(eff, 3);
    CHECK_EQ(d, 24007); /* 0.5 s */
    d = echo_delay_samples(120.0f, 0, FPGA_FS_HZ, &eff);
    CHECK_EQ(d, 6002);
    /* One beat fits down to 88 BPM; slower tempos fall back to 3/4 */
    d = echo_delay_samples(88.0f, 3, FPGA_FS_HZ, &eff);
    CHECK_EQ(eff, 3);
    CHECK(d <= ECHO_MAX_DELAY);
    d = echo_delay_samples(87.0f, 3, FPGA_FS_HZ, &eff);
    CHECK_EQ(eff, 2);
    d = echo_delay_samples(70.0f, 3, FPGA_FS_HZ, &eff);
    CHECK_EQ(eff, 2);
    CHECK(d <= ECHO_MAX_DELAY);
}

void suite_tap_tempo(void)
{
    RUN(test_taps);
    RUN(test_echo_delay);
}
