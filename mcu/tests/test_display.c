#include <string.h>

#include "display.h"
#include "mixer_regs.h"
#include "test.h"

static void test_pack(void)
{
    /* "8" in every digit sets all seven segments of each */
    CHECK_EQ(display_pack("8888"), 0x0FFFFFFFu);
    /* Leftmost character lands in digit 3, bits [27:21] */
    CHECK_EQ(display_pack("1   "), (uint32_t)0x06 << 21);
    CHECK_EQ(display_pack("   1"), 0x06u);
    CHECK_EQ(seg7_glyph('?'), 0);
}

static void test_format_int(void)
{
    char t[5];
    display_format_int(t, 120);
    CHECK(strcmp(t, " 120") == 0);
    display_format_int(t, -6);
    CHECK(strcmp(t, "  -6") == 0);
    display_format_int(t, 0);
    CHECK(strcmp(t, "   0") == 0);
    display_format_int(t, 12345);
    CHECK(strcmp(t, "9999") == 0);
    display_format_int(t, -1234);
    CHECK(strcmp(t, "-999") == 0);
}

static void test_control_text(void)
{
    char t[5];
    display_text_control(t, CTL_EQ_LOW_A, 0.0f);
    CHECK(strcmp(t, " OFF") == 0);
    display_text_control(t, CTL_EQ_LOW_A, 1.0f);
    CHECK(strcmp(t, "   6") == 0);
    display_text_control(t, CTL_TRIM_B, 0.0f);
    CHECK(strcmp(t, " -12") == 0);
    display_text_control(t, CTL_FILTER_A, 0.5f);
    CHECK(strcmp(t, " OFF") == 0);
    display_text_control(t, CTL_FILTER_A, 0.0f);
    CHECK(strcmp(t, "LP99") == 0);
    display_text_control(t, CTL_FILTER_B, 0.75f);
    CHECK(strcmp(t, "HP50") == 0);
    display_text_control(t, CTL_FADER_A, 0.5f);
    CHECK(strcmp(t, "  50") == 0);
    display_text_fraction(t, 2);
    CHECK(strcmp(t, " 3-4") == 0);
}

static void test_hold_and_pin(void)
{
    display_t d;
    display_init(&d);
    char bpm[5];
    display_format_int(bpm, 128);
    CHECK_EQ(display_value(&d, 128.0f, 0), display_pack(bpm));
    display_show(&d, "  50", 1000);
    CHECK_EQ(display_value(&d, 128.0f, 2999), display_pack("  50"));
    CHECK_EQ(display_value(&d, 128.0f, 3000), display_pack(bpm)); /* back to BPM after 2 s */
    display_pin(&d, "CAL");
    display_show(&d, "  10", 4000); /* ignored while pinned */
    CHECK_EQ(display_value(&d, 128.0f, 9000), display_pack("CAL "));
    display_unpin(&d);
    CHECK_EQ(display_value(&d, 128.0f, 9001), display_pack(bpm));
}

void suite_display(void)
{
    RUN(test_pack);
    RUN(test_format_int);
    RUN(test_control_text);
    RUN(test_hold_and_pin);
}
