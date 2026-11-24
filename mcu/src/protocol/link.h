/*
 * FPGA register access over SPI2, presented as session link operations.
 */
#ifndef LINK_H
#define LINK_H

#include <stdint.h>

#include "session.h"

typedef struct {
    uint32_t frames_written;
    uint32_t frames_read;
    uint32_t read_crc_errors;
    uint32_t spi_timeouts;
} link_stats_t;

void link_get_ops(link_ops_t *ops);
const link_stats_t *link_stats(void);

#endif /* LINK_H */
