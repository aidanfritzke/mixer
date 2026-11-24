/*
 * SPI2 master to the FPGA: mode 0, 8-bit, MSB first, 5.625 MHz (APB1 / 8).
 * Polled transfers; a whole frame runs with CS held low.
 */
#ifndef SPI_H
#define SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void spi_init(void);

/* Full-duplex transfer of one frame. rx may be NULL. Returns false on a
 * hardware timeout. */
bool spi_transfer(const uint8_t *tx, uint8_t *rx, size_t len);

#endif /* SPI_H */
