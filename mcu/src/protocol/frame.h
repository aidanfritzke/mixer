/*
 * SPI frame encoding (architecture: FPGA-STM32 interface, Protocol).
 *
 * Write: CMD 0x01, ADDR, COUNT, COUNT x 32-bit data (MSB first), CRC-8 over
 *        the whole frame.
 * Read:  CMD 0x02, ADDR, COUNT, CRC-8 over those three bytes, one turnaround
 *        byte, then the FPGA returns COUNT x 32-bit data and a CRC-8 over the
 *        returned data. The master clocks dummy 0x00 bytes for the reply.
 */
#ifndef FRAME_H
#define FRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FRAME_CMD_WRITE 0x01u
#define FRAME_CMD_READ  0x02u
#define FRAME_MAX_COUNT 32u

#define FRAME_WRITE_LEN(n)     (3u + 4u * (n) + 1u)
#define FRAME_READ_LEN(n)      (3u + 1u + 1u + 4u * (n) + 1u)
#define FRAME_READ_DATA_OFFSET 5u
#define FRAME_MAX_LEN          FRAME_READ_LEN(FRAME_MAX_COUNT)

/* Returns the frame length, or 0 if count is 0 or above FRAME_MAX_COUNT. */
size_t frame_build_write(uint8_t *buf, uint8_t addr, const uint32_t *data, uint8_t count);

/* Builds the full transmit buffer for a read, padding the reply with zeros. */
size_t frame_build_read(uint8_t *buf, uint8_t addr, uint8_t count);

/* Checks the reply CRC and unpacks the data. rx is the full received buffer. */
bool frame_parse_read(const uint8_t *rx, uint8_t count, uint32_t *out);

#endif /* FRAME_H */
