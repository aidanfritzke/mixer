#include "display.h"

#include <math.h>
#include <string.h>

#include "config.h"
#include "mixer_regs.h"
#include "tapers.h"

/* Segments: bit 0 = a (top), 1 = b, 2 = c, 3 = d (bottom), 4 = e, 5 = f, 6 = g (middle). */
uint8_t seg7_glyph(char c)
{
    static const uint8_t digits[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
    if (c >= '0' && c <= '9') {
        return digits[c - '0'];
    }
    switch (c) {
    case 'A': return 0x77;
    case 'b': return 0x7C;
    case 'C': return 0x39;
    case 'd': return 0x5E;
    case 'E': return 0x79;
    case 'F': return 0x71;
    case 'H': return 0x76;
    case 'L': return 0x38;
    case 'n': return 0x54;
    case 'o': return 0x5C;
    case 'O': return 0x3F;
    case 'P': return 0x73;
    case 'r': return 0x50;
    case 'S': return 0x6D;
    case 't': return 0x78;
    case 'U': return 0x3E;
    case 'y': return 0x6E;
    case '-': return 0x40;
    case '_': return 0x08;
    default:  return 0x00;
    }
}

uint32_t display_pack(const char *text)
{
    uint32_t v = 0u;
    for (unsigned i = 0; i < DISPLAY_CHARS; i++) {
        char c = text[i];
        if (c == '\0') {
            break;
        }
        unsigned digit = DISPLAY_CHARS - 1u - i; /* text[0] is digit 3 */
        v |= (uint32_t)seg7_glyph(c) << (digit * DISPLAY_DIGIT_BITS);
    }
    return v;
}

void display_format_int(char out[DISPLAY_CHARS + 1u], int value)
{
    if (value > 9999) {
        value = 9999;
    }
    if (value < -999) {
        value = -999;
    }
    bool neg = value < 0;
    unsigned mag = (unsigned)(neg ? -value : value);
    memset(out, ' ', DISPLAY_CHARS);
    out[DISPLAY_CHARS] = '\0';
    int i = (int)DISPLAY_CHARS - 1;
    do {
        out[i--] = (char)('0' + mag % 10u);
        mag /= 10u;
    } while (mag != 0u && i >= 0);
    if (neg && i >= 0) {
        out[i] = '-';
    }
}

/* Copies up to four characters, padding with spaces. */
static void copy_text(char *dst, const char *src)
{
    unsigned i = 0;
    for (; i < DISPLAY_CHARS && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    for (; i < DISPLAY_CHARS; i++) {
        dst[i] = ' ';
    }
    dst[DISPLAY_CHARS] = '\0';
}

void display_init(display_t *d)
{
    memset(d, 0, sizeof(*d));
}

void display_show(display_t *d, const char *text, uint32_t now_ms)
{
    if (d->pinned) {
        return;
    }
    copy_text(d->text, text);
    d->until_ms = now_ms + DISPLAY_HOLD_MS;
    d->holding = true;
}

void display_pin(display_t *d, const char *text)
{
    copy_text(d->text, text);
    d->pinned = true;
}

void display_unpin(display_t *d)
{
    d->pinned = false;
    d->holding = false;
}

uint32_t display_value(display_t *d, float bpm, uint32_t now_ms)
{
    if (d->pinned) {
        return display_pack(d->text);
    }
    if (d->holding && (int32_t)(now_ms - d->until_ms) < 0) {
        return display_pack(d->text);
    }
    d->holding = false;
    char t[DISPLAY_CHARS + 1u];
    display_format_int(t, (int)floorf(bpm + 0.5f));
    return display_pack(t);
}

static int round_int(float x)
{
    return (int)floorf(x + 0.5f);
}

void display_text_control(char out[DISPLAY_CHARS + 1u], ctl_id_t id, float pos)
{
    switch (id) {
    case CTL_TRIM_A:
    case CTL_TRIM_B:
        display_format_int(out, round_int(taper_trim_db(pos)));
        return;
    case CTL_EQ_LOW_A:
    case CTL_EQ_MID_A:
    case CTL_EQ_HIGH_A:
    case CTL_EQ_LOW_B:
    case CTL_EQ_MID_B:
    case CTL_EQ_HIGH_B: {
        float g = taper_eq(pos);
        if (g <= 0.0f) {
            copy_text(out, " OFF");
        } else {
            display_format_int(out, round_int(gain_to_db(g)));
        }
        return;
    }
    case CTL_FILTER_A:
    case CTL_FILTER_B: {
        filter_target_t t = taper_filter(pos);
        if (t.mode == FILTER_OFF) {
            copy_text(out, " OFF");
            return;
        }
        int depth = round_int(t.depth * 99.0f);
        out[0] = t.mode == FILTER_LP ? 'L' : 'H';
        out[1] = 'P';
        out[2] = (char)('0' + depth / 10);
        out[3] = (char)('0' + depth % 10);
        out[4] = '\0';
        return;
    }
    default:
        display_format_int(out, round_int(pos * 100.0f));
        return;
    }
}

void display_text_onoff(char out[DISPLAY_CHARS + 1u], bool on)
{
    copy_text(out, on ? "  On" : " OFF");
}

void display_text_fraction(char out[DISPLAY_CHARS + 1u], unsigned frac_idx)
{
    static const char *const k_text[4] = { " 1-4", " 1-2", " 3-4", "   1" };
    copy_text(out, k_text[frac_idx < 4u ? frac_idx : 3u]);
}
