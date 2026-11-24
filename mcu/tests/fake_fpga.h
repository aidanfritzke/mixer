/*
 * Simulated FPGA register file for host tests: shadow and active banks,
 * COMMIT, read-back, STATUS and ERR_COUNT behavior as documented.
 */
#ifndef FAKE_FPGA_H
#define FAKE_FPGA_H

#include <stdbool.h>
#include <stdint.h>

#include "mixer_regs.h"
#include "session.h"

#define FAKE_MAX_COMMITS 64u

typedef struct {
    bool ready;
    uint32_t id;
    uint32_t rev;
    uint32_t git_hash;
    uint32_t build_time;
    uint32_t switches;
    uint32_t err_count; /* returned once, then cleared */

    uint32_t shadow[REG_SPACE];
    uint32_t active[REG_SPACE];
    uint32_t scratch;

    bool fail_reads; /* reads return false (CRC error) */
    bool zero_reads; /* reads return all zeros, as with MISO disconnected */

    unsigned commits;
    uint32_t commit_control[FAKE_MAX_COMMITS];
    uint32_t commit_master[FAKE_MAX_COMMITS];
    unsigned writes[REG_SPACE];
    unsigned param_writes;
    bool wrote_mute_set;
} fake_fpga_t;

/* Power-on state: registers zero, MUTE set. */
void fake_fpga_power_on(fake_fpga_t *f);
void fake_fpga_ops(fake_fpga_t *f, link_ops_t *ops);

#endif /* FAKE_FPGA_H */
