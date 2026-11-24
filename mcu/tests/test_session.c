#include <string.h>

#include "config.h"
#include "fake_fpga.h"
#include "fixed.h"
#include "mixer.h"
#include "session.h"
#include "test.h"

typedef struct {
    fake_fpga_t fpga;
    session_t sess;
    regimage_t img;
    mixer_t mixer;
    ui_state_t ui;
    float pos[CTL_COUNT];
    uint32_t now;
    unsigned prepare_calls;
    uint32_t prepare_switches;
} rig_t;

static rig_t g_rig;

static void prepare(void *ctx, uint32_t sw, uint32_t now, regimage_t *img)
{
    rig_t *r = (rig_t *)ctx;
    r->prepare_calls++;
    r->prepare_switches = sw;
    mixer_update(&r->mixer, r->pos, &r->ui, sw, now, img);
}

static rig_t *rig_new(bool ready)
{
    rig_t *r = &g_rig;
    memset(r, 0, sizeof(*r));
    r->fpga.ready = ready;
    fake_fpga_power_on(&r->fpga);
    link_ops_t ops;
    fake_fpga_ops(&r->fpga, &ops);
    session_init(&r->sess, &ops, prepare, r);
    regimage_init(&r->img);
    mixer_init(&r->mixer, 0.03f);
    ui_state_default(&r->ui);
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        r->pos[i] = 0.5f;
    }
    r->now = 1000u;
    return r;
}

static void rig_tick(rig_t *r)
{
    r->now++;
    mixer_update(&r->mixer, r->pos, &r->ui, session_switches(&r->sess), r->now, &r->img);
    session_tick(&r->sess, &r->img, r->now);
}

static void test_waits_for_ready(void)
{
    rig_t *r = rig_new(false);
    for (int i = 0; i < 5; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->sess.state, SESS_WAIT_READY);
    CHECK_EQ(r->fpga.param_writes, 0);
    r->fpga.ready = true;
    rig_tick(r);
    CHECK_EQ(r->sess.state, SESS_RUN);
}

static void test_cold_start(void)
{
    rig_t *r = rig_new(true);
    r->fpga.switches = 0x5u; /* linear fader curve, cut crossfader */
    rig_tick(r);
    CHECK_EQ(r->sess.state, SESS_RUN);
    CHECK_EQ(r->sess.cold_starts, 1);
    CHECK(r->sess.events & SESS_EV_COLD_START);
    /* Parameters are applied while muted, then MUTE is cleared in a second commit. */
    CHECK(r->fpga.commits >= 2);
    CHECK(r->fpga.commit_control[0] & CONTROL_MUTE);
    CHECK(r->fpga.commit_master[0] != 0u);
    CHECK((r->fpga.commit_control[1] & CONTROL_MUTE) == 0u);
    CHECK((r->fpga.active[REG_CONTROL] & CONTROL_MUTE) == 0u);
    /* The image sent at the handshake used the switch states read from STATUS. */
    CHECK_EQ(r->prepare_calls, 1);
    CHECK_EQ(r->prepare_switches, 0x5u);
    CHECK_EQ(r->fpga.active[REG_SMOOTH_SHIFT], SMOOTH_SHIFT(SMOOTH_SHIFT_NORMAL, SMOOTH_SHIFT_XF_CUT));
    /* Every parameter register reached the FPGA. */
    for (unsigned a = 0; a < REG_SPACE; a++) {
        if (reg_is_param((uint8_t)a) && a != REG_CONTROL) {
            CHECK_EQ(r->fpga.active[a], r->img.val[a]);
        }
    }
}

static void test_warm_start_never_mutes(void)
{
    rig_t *r = rig_new(true);
    /* The FPGA has been running: unmuted with settings in place. */
    r->fpga.shadow[REG_CONTROL] = 0u;
    r->fpga.active[REG_CONTROL] = 0u;
    r->fpga.active[REG_MASTER_GAIN] = Q4_20(0.5f);
    for (int i = 0; i < 20; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->sess.state, SESS_RUN);
    CHECK_EQ(r->sess.warm_starts, 1);
    CHECK_EQ(r->sess.cold_starts, 0);
    CHECK(!r->fpga.wrote_mute_set);
    for (unsigned i = 0; i < r->fpga.commits && i < FAKE_MAX_COMMITS; i++) {
        CHECK((r->fpga.commit_control[i] & CONTROL_MUTE) == 0u);
    }
}

static void test_incompatible_stays_muted(void)
{
    rig_t *r = rig_new(true);
    r->fpga.rev = (MIXER_FPGA_MAJOR_REQUIRED + 1u) << 24;
    for (int i = 0; i < 3000; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->sess.state, SESS_INCOMPATIBLE);
    CHECK_EQ(r->fpga.param_writes, 0);
    CHECK(r->fpga.active[REG_CONTROL] & CONTROL_MUTE);
    CHECK(r->sess.handshakes >= 3); /* retried about once per second */

    /* Reprogrammed with a compatible bitstream: starts normally. */
    r->fpga.rev = MIXER_FPGA_MAJOR_REQUIRED << 24;
    for (int i = 0; i < 1100; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->sess.state, SESS_RUN);
}

static void test_bad_id_retries(void)
{
    rig_t *r = rig_new(true);
    r->fpga.id = 0x12345678u;
    rig_tick(r);
    CHECK_EQ(r->sess.state, SESS_IDENTIFY);
    CHECK(r->sess.events & SESS_EV_ID_BAD);
    unsigned hs = r->sess.handshakes;
    for (int i = 0; i < 50; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->sess.handshakes, hs); /* waits 100 ms between attempts */
    for (int i = 0; i < 60; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->sess.handshakes, hs + 1);
}

static void test_run_sends_changes_and_commits(void)
{
    rig_t *r = rig_new(true);
    rig_tick(r);
    unsigned commits = r->fpga.commits;
    unsigned master_writes = r->fpga.writes[REG_MASTER_GAIN];
    rig_tick(r);
    CHECK_EQ(r->fpga.commits, commits + 1); /* COMMIT every tick feeds the watchdog */
    CHECK_EQ(r->fpga.writes[REG_MASTER_GAIN], master_writes); /* unchanged: not resent */

    r->pos[CTL_MASTER] = 1.0f;
    rig_tick(r);
    CHECK_EQ(r->fpga.writes[REG_MASTER_GAIN], master_writes + 1);
    CHECK_EQ(r->fpga.active[REG_MASTER_GAIN], Q4_20(1.0f));

    /* Full refresh once per second */
    for (int i = 0; i < (int)LINK_REFRESH_MS; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->fpga.writes[REG_MASTER_GAIN], master_writes + 2);
}

static void test_link_errors_resend_all(void)
{
    rig_t *r = rig_new(true);
    rig_tick(r);
    rig_tick(r);
    unsigned trim_writes = r->fpga.writes[REG_DECK_B + DECK_TRIM];
    r->fpga.err_count = (1u << 16) | 0u; /* one CRC error */
    rig_tick(r);
    CHECK(r->sess.events & SESS_EV_LINK_ERRORS);
    CHECK_EQ(r->sess.fpga_crc_errors, 1);
    rig_tick(r);
    CHECK_EQ(r->fpga.writes[REG_DECK_B + DECK_TRIM], trim_writes + 1);
}

static void test_fpga_restart(void)
{
    rig_t *r = rig_new(true);
    rig_tick(r);
    CHECK_EQ(r->sess.state, SESS_RUN);
    fake_fpga_power_on(&r->fpga); /* reconfigured: registers lost, muted */
    rig_tick(r);
    CHECK(r->sess.events & SESS_EV_FPGA_RESTART);
    rig_tick(r);
    CHECK_EQ(r->sess.state, SESS_RUN);
    CHECK_EQ(r->sess.cold_starts, 2);
    CHECK((r->fpga.active[REG_CONTROL] & CONTROL_MUTE) == 0u);
    CHECK_EQ(r->fpga.active[REG_MASTER_GAIN], r->img.val[REG_MASTER_GAIN]);
}

static void test_ready_lost(void)
{
    rig_t *r = rig_new(true);
    rig_tick(r);
    r->fpga.ready = false;
    rig_tick(r);
    CHECK_EQ(r->sess.state, SESS_WAIT_READY);
    CHECK(!r->sess.status_valid);
}

static void test_read_failures(void)
{
    rig_t *r = rig_new(true);
    rig_tick(r);
    r->fpga.fail_reads = true;
    for (unsigned i = 0; i < LINK_READ_FAIL_LIMIT - 1u; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->sess.state, SESS_RUN);
    rig_tick(r);
    CHECK_EQ(r->sess.state, SESS_IDENTIFY);
    CHECK(r->sess.events & SESS_EV_READ_FAILS);
}

static void test_disconnected_miso(void)
{
    /* All-zero replies pass CRC-8 (init 0) but lack STATUS.READY. */
    rig_t *r = rig_new(true);
    r->fpga.zero_reads = true;
    rig_tick(r);
    CHECK(r->sess.state != SESS_RUN);
    CHECK(r->sess.events & SESS_EV_ID_BAD);

    r = rig_new(true);
    rig_tick(r);
    r->fpga.zero_reads = true;
    for (unsigned i = 0; i < LINK_READ_FAIL_LIMIT; i++) {
        rig_tick(r);
    }
    CHECK_EQ(r->sess.state, SESS_IDENTIFY);
}

static void test_clear_overflow(void)
{
    rig_t *r = rig_new(true);
    rig_tick(r);
    unsigned control_writes = r->fpga.writes[REG_CONTROL];
    r->sess.clear_overflow = true;
    rig_tick(r);
    CHECK(!r->sess.clear_overflow);
    CHECK(r->fpga.writes[REG_CONTROL] >= control_writes + 2); /* request, then plain value */
    CHECK_EQ(r->fpga.shadow[REG_CONTROL] & CONTROL_CLEAR_OVERFLOW, 0);
}

void suite_session(void)
{
    RUN(test_waits_for_ready);
    RUN(test_cold_start);
    RUN(test_warm_start_never_mutes);
    RUN(test_incompatible_stays_muted);
    RUN(test_bad_id_retries);
    RUN(test_run_sends_changes_and_commits);
    RUN(test_link_errors_resend_all);
    RUN(test_fpga_restart);
    RUN(test_ready_lost);
    RUN(test_read_failures);
    RUN(test_disconnected_miso);
    RUN(test_clear_overflow);
}
