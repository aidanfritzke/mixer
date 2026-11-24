#include "link.h"

#include "board.h"
#include "frame.h"
#include "spi.h"

static link_stats_t s_stats;
static uint8_t s_tx[FRAME_MAX_LEN];
static uint8_t s_rx[FRAME_MAX_LEN];

static bool op_ready(void *ctx)
{
    (void)ctx;
    return board_fpga_ready();
}

static bool op_write(void *ctx, uint8_t addr, const uint32_t *data, uint8_t count)
{
    (void)ctx;
    size_t len = frame_build_write(s_tx, addr, data, count);
    if (len == 0u) {
        return false;
    }
    if (!spi_transfer(s_tx, NULL, len)) {
        s_stats.spi_timeouts++;
        return false;
    }
    s_stats.frames_written++;
    return true;
}

static bool op_read(void *ctx, uint8_t addr, uint32_t *data, uint8_t count)
{
    (void)ctx;
    size_t len = frame_build_read(s_tx, addr, count);
    if (len == 0u) {
        return false;
    }
    if (!spi_transfer(s_tx, s_rx, len)) {
        s_stats.spi_timeouts++;
        return false;
    }
    s_stats.frames_read++;
    if (!frame_parse_read(s_rx, count, data)) {
        s_stats.read_crc_errors++;
        return false;
    }
    return true;
}

void link_get_ops(link_ops_t *ops)
{
    ops->ready = op_ready;
    ops->write = op_write;
    ops->read = op_read;
    ops->ctx = NULL;
}

const link_stats_t *link_stats(void)
{
    return &s_stats;
}
