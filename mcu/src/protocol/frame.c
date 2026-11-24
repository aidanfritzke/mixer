#include "frame.h"

#include <string.h>

#include "crc.h"

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t get_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

size_t frame_build_write(uint8_t *buf, uint8_t addr, const uint32_t *data, uint8_t count)
{
    if (count == 0u || count > FRAME_MAX_COUNT) {
        return 0u;
    }
    buf[0] = FRAME_CMD_WRITE;
    buf[1] = addr;
    buf[2] = count;
    for (uint8_t i = 0; i < count; i++) {
        put_be32(&buf[3u + 4u * i], data[i]);
    }
    size_t n = 3u + 4u * (size_t)count;
    buf[n] = crc8(buf, n);
    return n + 1u;
}

size_t frame_build_read(uint8_t *buf, uint8_t addr, uint8_t count)
{
    if (count == 0u || count > FRAME_MAX_COUNT) {
        return 0u;
    }
    size_t len = FRAME_READ_LEN(count);
    memset(buf, 0, len);
    buf[0] = FRAME_CMD_READ;
    buf[1] = addr;
    buf[2] = count;
    buf[3] = crc8(buf, 3u);
    /* buf[4] is the turnaround byte; the reply bytes stay zero. */
    return len;
}

bool frame_parse_read(const uint8_t *rx, uint8_t count, uint32_t *out)
{
    if (count == 0u || count > FRAME_MAX_COUNT) {
        return false;
    }
    const uint8_t *data = &rx[FRAME_READ_DATA_OFFSET];
    size_t n = 4u * (size_t)count;
    if (crc8(data, n) != data[n]) {
        return false;
    }
    for (uint8_t i = 0; i < count; i++) {
        out[i] = get_be32(&data[4u * i]);
    }
    return true;
}
