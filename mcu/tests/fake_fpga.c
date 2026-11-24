#include "fake_fpga.h"

#include <string.h>

void fake_fpga_power_on(fake_fpga_t *f)
{
    const bool ready = f->ready;
    const uint32_t id = f->id;
    const uint32_t rev = f->rev;
    memset(f, 0, sizeof(*f));
    f->ready = ready;
    f->id = id != 0u ? id : MIXER_ID_MAGIC;
    f->rev = rev != 0u ? rev : (MIXER_FPGA_MAJOR_REQUIRED << 24) | (2u << 16) | 7u;
    f->git_hash = (0xABCDEF1u << 4) | GIT_HASH_DIRTY;
    f->shadow[REG_CONTROL] = CONTROL_MUTE;
    f->active[REG_CONTROL] = CONTROL_MUTE;
}

static bool fake_ready(void *ctx)
{
    return ((fake_fpga_t *)ctx)->ready;
}

static uint32_t read_reg(fake_fpga_t *f, uint8_t a)
{
    switch (a) {
    case REG_ID:
        return f->id;
    case REG_FPGA_REV:
        return f->rev;
    case REG_GIT_HASH:
        return f->git_hash;
    case REG_BUILD_TIME:
        return f->build_time;
    case REG_STATUS:
        return STATUS_READY | ((f->active[REG_CONTROL] & CONTROL_MUTE) ? STATUS_MUTED : 0u) |
               (f->switches << STATUS_SW_Pos);
    case REG_ERR_COUNT: {
        uint32_t v = f->err_count;
        f->err_count = 0u;
        return v;
    }
    case REG_SCRATCH:
        return f->scratch;
    default:
        return reg_is_param(a) ? f->active[a] : 0u;
    }
}

static bool fake_read(void *ctx, uint8_t addr, uint32_t *data, uint8_t count)
{
    fake_fpga_t *f = (fake_fpga_t *)ctx;
    if (f->fail_reads) {
        return false;
    }
    for (uint8_t i = 0; i < count; i++) {
        data[i] = f->zero_reads ? 0u : read_reg(f, (uint8_t)(addr + i));
    }
    return true;
}

static bool fake_write(void *ctx, uint8_t addr, const uint32_t *data, uint8_t count)
{
    fake_fpga_t *f = (fake_fpga_t *)ctx;
    for (uint8_t i = 0; i < count; i++) {
        const uint8_t a = (uint8_t)(addr + i);
        const uint32_t v = data[i];
        if (a == REG_COMMIT) {
            for (unsigned r = 0; r < REG_SPACE; r++) {
                if (reg_is_param((uint8_t)r)) {
                    f->active[r] = f->shadow[r];
                }
            }
            f->active[REG_CONTROL] &= ~CONTROL_CLEAR_OVERFLOW;
            if (f->commits < FAKE_MAX_COMMITS) {
                f->commit_control[f->commits] = f->active[REG_CONTROL];
                f->commit_master[f->commits] = f->active[REG_MASTER_GAIN];
            }
            f->commits++;
        } else if (a == REG_SCRATCH) {
            f->scratch = v;
        } else if (a < REG_SPACE && reg_is_param(a)) {
            f->shadow[a] = v;
            f->writes[a]++;
            f->param_writes++;
            if (a == REG_CONTROL && (v & CONTROL_MUTE)) {
                f->wrote_mute_set = true;
            }
        }
    }
    return true;
}

void fake_fpga_ops(fake_fpga_t *f, link_ops_t *ops)
{
    ops->ready = fake_ready;
    ops->read = fake_read;
    ops->write = fake_write;
    ops->ctx = f;
}
