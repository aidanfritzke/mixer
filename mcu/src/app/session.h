/*
 * FPGA link session: startup handshake, cold and warm start, per-tick
 * register updates, status polling and recovery (architecture: Startup and
 * fault handling). Talks to the FPGA only through link_ops_t, so it runs
 * against a simulated FPGA in the host tests.
 */
#ifndef SESSION_H
#define SESSION_H

#include <stdbool.h>
#include <stdint.h>

#include "regimage.h"

typedef struct {
    bool (*ready)(void *ctx);
    bool (*write)(void *ctx, uint8_t addr, const uint32_t *data, uint8_t count);
    bool (*read)(void *ctx, uint8_t addr, uint32_t *data, uint8_t count);
    void *ctx;
} link_ops_t;

/* Called during the handshake, after STATUS is read and before the full
 * register set is sent, so the image reflects the current switch states. */
typedef void (*session_prepare_fn)(void *ctx, uint32_t switches, uint32_t now_ms, regimage_t *img);

typedef enum {
    SESS_WAIT_READY,
    SESS_IDENTIFY,
    SESS_RUN,
    SESS_INCOMPATIBLE,
} sess_state_t;

/* Events for the debug log; the caller reads and clears them. */
#define SESS_EV_READY        (1u << 0)
#define SESS_EV_READY_LOST   (1u << 1)
#define SESS_EV_ID_BAD       (1u << 2)
#define SESS_EV_INCOMPATIBLE (1u << 3)
#define SESS_EV_SCRATCH_BAD  (1u << 4)
#define SESS_EV_COLD_START   (1u << 5)
#define SESS_EV_WARM_START   (1u << 6)
#define SESS_EV_FPGA_RESTART (1u << 7)
#define SESS_EV_LINK_ERRORS  (1u << 8)
#define SESS_EV_READ_FAILS   (1u << 9)
#define SESS_EV_WRITE_FAIL   (1u << 10)

typedef struct {
    sess_state_t state;
    link_ops_t ops;
    session_prepare_fn prepare;
    void *prepare_ctx;
    uint32_t events;

    /* Identification, read at each handshake */
    uint32_t id;
    uint32_t fpga_rev;
    uint32_t git_hash;
    uint32_t build_time;

    /* Latest status */
    uint32_t status;
    bool status_valid;
    uint32_t peak_hold[4]; /* PEAK_A, PEAK_B, PEAK_ML, PEAK_MR; max since last console read */

    /* Statistics */
    uint32_t fpga_crc_errors;
    uint32_t fpga_frame_errors;
    uint32_t read_failures;
    uint32_t read_fail_streak;
    uint32_t cold_starts;
    uint32_t warm_starts;
    uint32_t handshakes;

    uint32_t next_try_ms;
    uint32_t last_refresh_ms;
    bool clear_overflow; /* one-shot request from the console */
} session_t;

void session_init(session_t *s, const link_ops_t *ops, session_prepare_fn prepare, void *prepare_ctx);
void session_tick(session_t *s, regimage_t *img, uint32_t now_ms);

/* Switch states SW0-SW7 from the last STATUS read (0 when unknown). */
uint32_t session_switches(const session_t *s);

const char *session_state_name(sess_state_t st);

#endif /* SESSION_H */
