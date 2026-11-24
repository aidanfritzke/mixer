#include "session.h"

#include <string.h>

#include "config.h"
#include "frame.h"
#include "mixer_regs.h"

static bool due(uint32_t now, uint32_t at)
{
    return (int32_t)(now - at) >= 0;
}

static bool link_write(session_t *s, uint8_t addr, const uint32_t *data, uint8_t count)
{
    if (!s->ops.write(s->ops.ctx, addr, data, count)) {
        s->events |= SESS_EV_WRITE_FAIL;
        return false;
    }
    return true;
}

static bool link_read(session_t *s, uint8_t addr, uint32_t *data, uint8_t count)
{
    if (!s->ops.read(s->ops.ctx, addr, data, count)) {
        s->read_failures++;
        return false;
    }
    return true;
}

static bool flush(session_t *s, regimage_t *img)
{
    uint8_t addr = 0u;
    uint8_t count = 0u;
    while (regimage_next_run(img, &addr, &count, FRAME_MAX_COUNT)) {
        if (!link_write(s, addr, &img->val[addr], count)) {
            return false;
        }
        regimage_clear(img, addr, count);
        addr = (uint8_t)(addr + count);
    }
    return true;
}

static bool commit(session_t *s)
{
    const uint32_t v = COMMIT_APPLY;
    return link_write(s, REG_COMMIT, &v, 1u);
}

static void set_mute(regimage_t *img, bool mute)
{
    uint32_t c = regimage_get(img, REG_CONTROL) & ~CONTROL_MUTE;
    regimage_set(img, REG_CONTROL, mute ? (c | CONTROL_MUTE) : c);
}

static void retry_later(session_t *s, uint32_t now, uint32_t delay)
{
    s->state = SESS_IDENTIFY;
    s->next_try_ms = now + delay;
}

/* Startup steps 2-5 of the architecture document. */
static void handshake(session_t *s, regimage_t *img, uint32_t now)
{
    s->handshakes++;

    uint32_t ident[4];
    if (!link_read(s, REG_ID, ident, 4u)) {
        retry_later(s, now, LINK_RETRY_MS);
        return;
    }
    s->id = ident[0];
    s->fpga_rev = ident[1];
    s->git_hash = ident[2];
    s->build_time = ident[3];

    if (s->id != MIXER_ID_MAGIC) {
        s->events |= SESS_EV_ID_BAD;
        retry_later(s, now, LINK_RETRY_MS);
        return;
    }
    if (FPGA_REV_MAJOR(s->fpga_rev) != MIXER_FPGA_MAJOR_REQUIRED) {
        /* Leave the FPGA muted; check again in case it is reprogrammed. */
        s->events |= SESS_EV_INCOMPATIBLE;
        s->state = SESS_INCOMPATIBLE;
        s->next_try_ms = now + LINK_INCOMPAT_RETRY_MS;
        return;
    }

    const uint32_t pattern = 0xA5C30000u ^ s->handshakes;
    uint32_t back = 0u;
    if (!link_write(s, REG_SCRATCH, &pattern, 1u) || !link_read(s, REG_SCRATCH, &back, 1u) ||
        back != pattern) {
        s->events |= SESS_EV_SCRATCH_BAD;
        retry_later(s, now, LINK_RETRY_MS);
        return;
    }

    uint32_t status = 0u;
    if (!link_read(s, REG_STATUS, &status, 1u) || (status & STATUS_READY) == 0u) {
        retry_later(s, now, LINK_RETRY_MS);
        return;
    }
    s->status = status;
    s->status_valid = true;
    if (s->prepare != 0) {
        s->prepare(s->prepare_ctx, STATUS_SW(status), now, img);
    }

    /* MUTED set: the FPGA has just started. Clear: only the STM32 restarted,
     * so the audio keeps running and MUTE is never touched. */
    const bool cold = (status & STATUS_MUTED) != 0u;
    regimage_mark_all(img);
    set_mute(img, cold);
    if (!flush(s, img) || !commit(s)) {
        retry_later(s, now, LINK_RETRY_MS);
        return;
    }
    if (cold) {
        set_mute(img, false);
        if (!flush(s, img) || !commit(s)) {
            retry_later(s, now, LINK_RETRY_MS);
            return;
        }
        s->cold_starts++;
        s->events |= SESS_EV_COLD_START;
    } else {
        s->warm_starts++;
        s->events |= SESS_EV_WARM_START;
    }

    s->state = SESS_RUN;
    s->last_refresh_ms = now;
    s->read_fail_streak = 0u;
}

static void run_tick(session_t *s, regimage_t *img, uint32_t now)
{
    set_mute(img, false);

    if (s->clear_overflow) {
        /* CONTROL is shadowed, so the clear request needs its own commit. */
        const uint32_t c = regimage_get(img, REG_CONTROL) | CONTROL_CLEAR_OVERFLOW;
        if (link_write(s, REG_CONTROL, &c, 1u) && commit(s)) {
            s->clear_overflow = false;
            img->dirty[REG_CONTROL] = true; /* the flush below restores the plain value */
        }
    }

    if (now - s->last_refresh_ms >= LINK_REFRESH_MS) {
        regimage_mark_all(img);
        s->last_refresh_ms = now;
    }

    /* COMMIT every tick, even with nothing changed: it feeds the FPGA's link watchdog. */
    (void)flush(s, img);
    (void)commit(s);

    /* CRC-8 with a zero initial value accepts an all-zero reply, which is
     * what a disconnected MISO line returns. STATUS always has READY set, so
     * a reply without it counts as a failed read. */
    uint32_t st[2];
    if (!link_read(s, REG_STATUS, st, 2u) || (st[0] & STATUS_READY) == 0u) {
        if (++s->read_fail_streak >= LINK_READ_FAIL_LIMIT) {
            s->events |= SESS_EV_READ_FAILS;
            s->status_valid = false;
            retry_later(s, now, LINK_RETRY_MS);
        }
        return;
    }
    s->read_fail_streak = 0u;
    s->status = st[0];
    s->status_valid = true;

    const uint32_t crc_err = ERR_COUNT_CRC(st[1]);
    const uint32_t frame_err = ERR_COUNT_FRAME(st[1]);
    if (crc_err != 0u || frame_err != 0u) {
        /* A frame was dropped; resend everything on the next tick. */
        s->fpga_crc_errors += crc_err;
        s->fpga_frame_errors += frame_err;
        s->events |= SESS_EV_LINK_ERRORS;
        regimage_mark_all(img);
    }

    if (st[0] & STATUS_MUTED) {
        /* Only an FPGA restart sets MUTED while running. */
        s->events |= SESS_EV_FPGA_RESTART;
        retry_later(s, now, 0u);
        return;
    }

    uint32_t peaks[4];
    if (link_read(s, REG_PEAK_A, peaks, 4u)) {
        for (unsigned i = 0; i < 4u; i++) {
            if ((int32_t)peaks[i] > (int32_t)s->peak_hold[i]) {
                s->peak_hold[i] = peaks[i];
            }
        }
    }
}

void session_init(session_t *s, const link_ops_t *ops, session_prepare_fn prepare, void *prepare_ctx)
{
    memset(s, 0, sizeof(*s));
    s->ops = *ops;
    s->prepare = prepare;
    s->prepare_ctx = prepare_ctx;
    s->state = SESS_WAIT_READY;
}

void session_tick(session_t *s, regimage_t *img, uint32_t now_ms)
{
    const bool ready = s->ops.ready(s->ops.ctx);

    if (s->state != SESS_WAIT_READY && !ready) {
        s->state = SESS_WAIT_READY;
        s->status_valid = false;
        s->events |= SESS_EV_READY_LOST;
        return;
    }

    switch (s->state) {
    case SESS_WAIT_READY:
        if (ready) {
            s->events |= SESS_EV_READY;
            s->state = SESS_IDENTIFY;
            s->next_try_ms = now_ms;
            handshake(s, img, now_ms);
        }
        break;
    case SESS_IDENTIFY:
    case SESS_INCOMPATIBLE:
        if (due(now_ms, s->next_try_ms)) {
            handshake(s, img, now_ms);
        }
        break;
    case SESS_RUN:
        run_tick(s, img, now_ms);
        break;
    }
}

uint32_t session_switches(const session_t *s)
{
    return s->status_valid ? STATUS_SW(s->status) : 0u;
}

const char *session_state_name(sess_state_t st)
{
    switch (st) {
    case SESS_WAIT_READY:
        return "wait_ready";
    case SESS_IDENTIFY:
        return "identify";
    case SESS_RUN:
        return "run";
    case SESS_INCOMPATIBLE:
        return "incompatible";
    }
    return "?";
}
