/*
 * Debug console on USART2 (ST-LINK virtual COM port, 115,200 baud, 8N1).
 * Type 'help' for the command list.
 */
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "adc.h"
#include "app.h"
#include "config.h"
#include "fmt.h"
#include "link.h"
#include "mixer_regs.h"
#include "uart.h"
#include "version.h"

#define LINE_MAX 64u

static char s_line[LINE_MAX];
static unsigned s_len;

void console_init(void)
{
    s_len = 0u;
}

void console_log(const char *fmt, ...)
{
    char buf[200];
    va_list ap;
    va_start(ap, fmt);
    size_t n = fmt_vformat(buf, sizeof(buf) - 2u, fmt, ap);
    va_end(ap);
    buf[n++] = '\r';
    buf[n++] = '\n';
    (void)uart_write(UART_DEBUG, (const uint8_t *)buf, n);
}

/* Formats a value in tenths as "-12.3". */
static void tenths(char *out, size_t cap, int v10)
{
    const char *sign = v10 < 0 ? "-" : "";
    unsigned m = (unsigned)(v10 < 0 ? -v10 : v10);
    (void)fmt_format(out, cap, "%s%u.%u", sign, m / 10u, m % 10u);
}

static void peak_text(char *out, size_t cap, uint32_t q5_26)
{
    int32_t v = (int32_t)q5_26;
    if (v <= 0) {
        (void)fmt_format(out, cap, "-inf");
        return;
    }
    float db = 20.0f * log10f(ldexpf((float)v, -26));
    tenths(out, cap, (int)floorf(db * 10.0f + 0.5f));
}

static void cmd_status(app_t *a)
{
    const session_t *s = &a->session;
    const link_stats_t *ls = link_stats();
    char buf[16];

    console_log("firmware %s (%s%s), uptime %lu ms, reset %s", FW_VERSION_STRING, FW_GIT_HASH,
                FW_GIT_DIRTY ? ", dirty" : "", (unsigned long)systick_ms(),
                reset_cause_name(a->reset_cause));
    console_log("fpga: state %s, id 0x%08lX, revision %lu.%lu.%lu, hash %07lx%s",
                session_state_name(s->state), (unsigned long)s->id,
                (unsigned long)FPGA_REV_MAJOR(s->fpga_rev), (unsigned long)FPGA_REV_MINOR(s->fpga_rev),
                (unsigned long)FPGA_REV_PATCH(s->fpga_rev), (unsigned long)GIT_HASH_VALUE(s->git_hash),
                (s->git_hash & GIT_HASH_DIRTY) ? " dirty" : "");
    /* Vivado USR_ACCESS TIMESTAMP: day, month, year - 2000, hour, minute, second */
    const uint32_t bt = s->build_time;
    console_log("fpga build: 20%02lu-%02lu-%02lu %02lu:%02lu:%02lu", (unsigned long)((bt >> 17) & 0x3Fu),
                (unsigned long)((bt >> 23) & 0xFu), (unsigned long)(bt >> 27), (unsigned long)((bt >> 12) & 0x1Fu),
                (unsigned long)((bt >> 6) & 0x3Fu), (unsigned long)(bt & 0x3Fu));
    const uint32_t st = s->status;
    console_log("status 0x%08lX:%s%s%s%s%s%s%s%s switches 0x%02lX", (unsigned long)st,
                (st & STATUS_READY) ? " READY" : "", (st & STATUS_MUTED) ? " MUTED" : "",
                (st & STATUS_LINK_LOST) ? " LINK_LOST" : "", (st & STATUS_CLIP_MASTER) ? " CLIP_MASTER" : "",
                (st & STATUS_CLIP_HP) ? " CLIP_HP" : "", (st & STATUS_OVERFLOW) ? " OVERFLOW" : "",
                (st & STATUS_TEST_ACTIVE) ? " TEST" : "", (st & STATUS_STANDALONE) ? " STANDALONE" : "",
                (unsigned long)STATUS_SW(st));
    console_log("link: %lu written, %lu read, %lu reply CRC errors, %lu SPI timeouts",
                (unsigned long)ls->frames_written, (unsigned long)ls->frames_read,
                (unsigned long)ls->read_crc_errors, (unsigned long)ls->spi_timeouts);
    console_log("fpga errors: %lu CRC, %lu framing; starts: %lu cold, %lu warm, %lu handshakes",
                (unsigned long)s->fpga_crc_errors, (unsigned long)s->fpga_frame_errors,
                (unsigned long)s->cold_starts, (unsigned long)s->warm_starts, (unsigned long)s->handshakes);

    char pa[12], pb[12], pl[12], pr[12];
    peak_text(pa, sizeof(pa), s->peak_hold[0]);
    peak_text(pb, sizeof(pb), s->peak_hold[1]);
    peak_text(pl, sizeof(pl), s->peak_hold[2]);
    peak_text(pr, sizeof(pr), s->peak_hold[3]);
    console_log("peaks since last status (dBFS): deck A %s, deck B %s, master L %s, master R %s", pa, pb, pl, pr);
    memset(a->session.peak_hold, 0, sizeof(a->session.peak_hold));

    tenths(buf, sizeof(buf), (int)floorf(a->ui.bpm * 10.0f + 0.5f));
    console_log("ui: bpm %s, beat fraction %u (effective %u), echo %s, cue A %s, cue B %s, split %s", buf,
                (unsigned)a->ui.frac_idx, a->mixer.echo_frac_effective, a->ui.echo_on ? "on" : "off",
                a->ui.cue_a ? "on" : "off", a->ui.cue_b ? "on" : "off", a->ui.split_cue ? "on" : "off");
    console_log("adc restarts %lu, debug bytes dropped %lu, midi messages dropped %lu, cut-in %u permille",
                (unsigned long)adc_restarts(), (unsigned long)uart_dropped(UART_DEBUG),
                (unsigned long)uart_dropped(UART_MIDI), (unsigned)a->settings.xf_cut_in_permille);
}

static void cmd_ctl(const app_t *a)
{
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        const calib_t *c = &a->settings.cal[i];
        console_log("%-10s raw %5u  cond %5u  pos %3u%%  cal %5u..%5u center %5u", ctl_name((ctl_id_t)i),
                    a->raw[i], a->cond[i], (unsigned)floorf(a->pos[i] * 100.0f + 0.5f), c->lo, c->hi,
                    c->center);
    }
}

static void cmd_regs(const app_t *a)
{
    for (unsigned r = 0; r < REG_SPACE; r++) {
        if (reg_is_param((uint8_t)r)) {
            console_log("0x%02X = 0x%08lX", r, (unsigned long)regimage_get(&a->img, (uint8_t)r));
        }
    }
}

/* Splits off the next space-separated word; newlib's strtok pulls in stdio. */
static char *next_word(char **cursor)
{
    char *p = *cursor;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p == '\0') {
        *cursor = p;
        return NULL;
    }
    char *word = p;
    while (*p != '\0' && *p != ' ' && *p != '\t') {
        p++;
    }
    if (*p != '\0') {
        *p++ = '\0';
    }
    *cursor = p;
    return word;
}

static void execute(app_t *a, char *line)
{
    char *cursor = line;
    char *cmd = next_word(&cursor);
    char *arg = next_word(&cursor);
    if (cmd == NULL) {
        return;
    }
    if (strcmp(cmd, "help") == 0) {
        console_log("commands:");
        console_log("  status        firmware, FPGA identity, link and UI state");
        console_log("  ctl           raw, conditioned and normalized control readings");
        console_log("  regs          register image sent to the FPGA");
        console_log("  cal           start control calibration (finish with TAP or 'save')");
        console_log("  cutin <n>     crossfader cut-in, %u to %u permille of travel",
                    (unsigned)XF_CUT_IN_MIN_PERMILLE, (unsigned)XF_CUT_IN_MAX_PERMILLE);
        console_log("  save          save settings to flash (ends calibration if active)");
        console_log("  clrovf        clear the FPGA's sticky OVERFLOW flag");
        console_log("  reset         restart the firmware (audio continues)");
    } else if (strcmp(cmd, "status") == 0) {
        cmd_status(a);
    } else if (strcmp(cmd, "ctl") == 0) {
        cmd_ctl(a);
    } else if (strcmp(cmd, "regs") == 0) {
        cmd_regs(a);
    } else if (strcmp(cmd, "cal") == 0) {
        app_cal_start(a);
    } else if (strcmp(cmd, "save") == 0) {
        if (a->cal.active) {
            app_cal_finish(a);
        } else {
            (void)app_save_settings(a);
        }
    } else if (strcmp(cmd, "cutin") == 0) {
        long v = arg != NULL ? strtol(arg, NULL, 10) : -1;
        if (v < (long)XF_CUT_IN_MIN_PERMILLE || v > (long)XF_CUT_IN_MAX_PERMILLE) {
            console_log("cutin: value must be %u to %u", (unsigned)XF_CUT_IN_MIN_PERMILLE,
                        (unsigned)XF_CUT_IN_MAX_PERMILLE);
            return;
        }
        a->settings.xf_cut_in_permille = (uint16_t)v;
        a->mixer.xf_cut_in = (float)v / 1000.0f;
        console_log("cutin: %ld permille (type 'save' to keep it)", v);
    } else if (strcmp(cmd, "clrovf") == 0) {
        a->session.clear_overflow = true;
        console_log("clrovf: requested");
    } else if (strcmp(cmd, "reset") == 0) {
        console_log("reset");
        uart_flush(UART_DEBUG);
        system_reset();
    } else {
        console_log("unknown command '%s'; type 'help'", cmd);
    }
}

void console_poll(app_t *a)
{
    uint8_t b;
    while (uart_read(UART_DEBUG, &b)) {
        if (b == '\r' || b == '\n') {
            if (s_len > 0u) {
                (void)uart_write(UART_DEBUG, (const uint8_t *)"\r\n", 2u);
                s_line[s_len] = '\0';
                s_len = 0u;
                execute(a, s_line);
            }
        } else if (b == 0x08u || b == 0x7Fu) {
            if (s_len > 0u) {
                s_len--;
                (void)uart_write(UART_DEBUG, (const uint8_t *)"\b \b", 3u);
            }
        } else if (b >= 0x20u && b < 0x7Fu && s_len < LINE_MAX - 1u) {
            s_line[s_len++] = (char)b;
            (void)uart_write(UART_DEBUG, &b, 1u);
        }
    }
}
