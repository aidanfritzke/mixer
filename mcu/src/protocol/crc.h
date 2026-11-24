/*
 * CRC-8/SMBUS for the SPI link (polynomial 0x07, init 0x00, no reflection,
 * no final XOR; check value 0xF4) and CRC-32/ISO-HDLC for stored data
 * (check value 0xCBF43926).
 */
#ifndef CRC_H
#define CRC_H

#include <stddef.h>
#include <stdint.h>

uint8_t crc8_update(uint8_t crc, const uint8_t *data, size_t len);
uint32_t crc32(const void *data, size_t len);

static inline uint8_t crc8(const uint8_t *data, size_t len)
{
    return crc8_update(0u, data, len);
}

#endif /* CRC_H */
