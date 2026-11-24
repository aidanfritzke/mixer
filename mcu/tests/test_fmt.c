#include <string.h>

#include "fmt.h"
#include "midi.h"
#include "test.h"

static void test_formats(void)
{
    char b[64];
    fmt_format(b, sizeof(b), "a %d b %u c %x d %X", -42, 42u, 0xBEEFu, 0xBEEFu);
    CHECK(strcmp(b, "a -42 b 42 c beef d BEEF") == 0);
    fmt_format(b, sizeof(b), "[%5d][%-5s][%05u][%08lX]", -7, "ab", 42u, 0xABCDUL);
    CHECK(strcmp(b, "[   -7][ab   ][00042][0000ABCD]") == 0);
    fmt_format(b, sizeof(b), "%s %c %%", "x", 'y');
    CHECK(strcmp(b, "x y %") == 0);
    fmt_format(b, sizeof(b), "%ld", -2147483647L - 1L);
    CHECK(strcmp(b, "-2147483648") == 0);
}

static void test_truncation(void)
{
    char b[6];
    size_t n = fmt_format(b, sizeof(b), "%s", "abcdefgh");
    CHECK_EQ(n, 5);
    CHECK(strcmp(b, "abcde") == 0);
}

static void test_midi(void)
{
    uint8_t m[3];
    CHECK_EQ(midi_cc(m, 3, 20, 127), 3);
    CHECK_EQ(m[0], 0xB2);
    CHECK_EQ(m[1], 20);
    CHECK_EQ(m[2], 127);
    CHECK_EQ(midi_value(0.0f), 0);
    CHECK_EQ(midi_value(1.0f), 127);
    CHECK_EQ(midi_value(0.5f), 64);
    /* Every control has a unique (channel, CC) pair */
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        CHECK(midi_ctl_map[i].channel >= 1 && midi_ctl_map[i].channel <= 3);
        for (unsigned j = i + 1; j < CTL_COUNT; j++) {
            CHECK(midi_ctl_map[i].channel != midi_ctl_map[j].channel || midi_ctl_map[i].cc != midi_ctl_map[j].cc);
        }
        for (unsigned j = 0; j < BTN_COUNT; j++) {
            CHECK(midi_ctl_map[i].channel != midi_btn_map[j].channel || midi_ctl_map[i].cc != midi_btn_map[j].cc);
        }
    }
}

void suite_fmt(void)
{
    RUN(test_formats);
    RUN(test_truncation);
    RUN(test_midi);
}
