#include <string.h>

#include "crc.h"
#include "fixed.h"
#include "frame.h"
#include "regimage.h"
#include "ring.h"
#include "test.h"

static void test_crc_check_values(void)
{
    const uint8_t msg[] = "123456789";
    CHECK_EQ(crc8(msg, 9), 0xF4);         /* CRC-8/SMBUS */
    CHECK_EQ(crc32(msg, 9), 0xCBF43926u); /* CRC-32/ISO-HDLC */
}

static void test_write_frame(void)
{
    uint8_t buf[FRAME_MAX_LEN];
    const uint32_t data[2] = { 0x11223344u, 0xAABBCCDDu };
    size_t n = frame_build_write(buf, 0x10, data, 2);
    CHECK_EQ(n, FRAME_WRITE_LEN(2));
    CHECK_EQ(buf[0], FRAME_CMD_WRITE);
    CHECK_EQ(buf[1], 0x10);
    CHECK_EQ(buf[2], 2);
    CHECK_EQ(buf[3], 0x11);
    CHECK_EQ(buf[6], 0x44);
    CHECK_EQ(buf[7], 0xAA);
    CHECK_EQ(buf[n - 1], crc8(buf, n - 1));
    CHECK_EQ(crc8(buf, n), 0); /* a CRC over a message plus its CRC is zero */

    CHECK_EQ(frame_build_write(buf, 0, data, 0), 0);
    CHECK_EQ(frame_build_write(buf, 0, data, FRAME_MAX_COUNT + 1), 0);
}

static void test_read_frame(void)
{
    uint8_t tx[FRAME_MAX_LEN];
    uint8_t rx[FRAME_MAX_LEN];
    size_t n = frame_build_read(tx, 0x04, 2);
    CHECK_EQ(n, FRAME_READ_LEN(2));
    CHECK_EQ(tx[0], FRAME_CMD_READ);
    CHECK_EQ(tx[3], crc8(tx, 3));
    CHECK_EQ(tx[4], 0); /* turnaround */

    /* Reply as the FPGA would shift it out */
    memset(rx, 0, sizeof(rx));
    const uint8_t reply[8] = { 0x00, 0x03, 0x00, 0x01, 0x00, 0x05, 0x00, 0x07 };
    memcpy(&rx[FRAME_READ_DATA_OFFSET], reply, 8);
    rx[FRAME_READ_DATA_OFFSET + 8] = crc8(reply, 8);
    uint32_t out[2];
    CHECK(frame_parse_read(rx, 2, out));
    CHECK_EQ(out[0], 0x00030001u);
    CHECK_EQ(out[1], 0x00050007u);

    rx[FRAME_READ_DATA_OFFSET + 2] ^= 0x10; /* single-bit error */
    CHECK(!frame_parse_read(rx, 2, out));
}

static void test_fixed(void)
{
    CHECK_EQ(Q4_20(1.0f), 1u << 20);
    CHECK_EQ(Q4_20(0.0f), 0u);
    CHECK_EQ((int32_t)Q4_20(-1.0f), -(1 << 20));
    CHECK_EQ((int32_t)Q4_20(100.0f), (1 << 24) - 1); /* saturates at +16 */
    CHECK_EQ((int32_t)Q4_20(-100.0f), -(1 << 24));
    CHECK_EQ(Q2_22(0.5f), 1u << 21);
    CHECK_EQ(Q5_26(1.0f), 1u << 26);
    CHECK_EQ((int32_t)Q5_26(1.0e9f), INT32_MAX);
    CHECK_EQ((int32_t)Q5_26(-1.0e9f), INT32_MIN);
    CHECK_EQ(fixed_from_float(1.5f / 1048576.0f, 20, 25), 2); /* half rounds away from zero */
    CHECK_NEAR(fixed_to_float((int32_t)Q4_20(1.995f), 20), 1.995, 1.0e-6);
}

static void test_regimage_runs(void)
{
    regimage_t img;
    regimage_init(&img);
    regimage_set(&img, REG_DECK_A + DECK_TRIM, 5);
    regimage_set(&img, REG_DECK_A + DECK_EQ_LOW, 6);
    regimage_set(&img, REG_MASTER_GAIN, 7);
    regimage_set(&img, REG_COMMIT, 1);  /* not a parameter: ignored */
    regimage_set(&img, REG_SCRATCH, 1); /* not a parameter: ignored */

    uint8_t addr = 0;
    uint8_t count = 0;
    CHECK(regimage_next_run(&img, &addr, &count, 32));
    CHECK_EQ(addr, REG_DECK_A);
    CHECK_EQ(count, 2);
    regimage_clear(&img, addr, count);
    addr = (uint8_t)(addr + count);
    CHECK(regimage_next_run(&img, &addr, &count, 32));
    CHECK_EQ(addr, REG_MASTER_GAIN);
    CHECK_EQ(count, 1);
    regimage_clear(&img, addr, count);
    CHECK(!regimage_any_dirty(&img));

    /* Setting the same value does not mark it dirty */
    regimage_set(&img, REG_MASTER_GAIN, 7);
    CHECK(!regimage_any_dirty(&img));

    /* Runs are capped at the frame limit */
    regimage_mark_all(&img);
    addr = REG_DECK_A;
    CHECK(regimage_next_run(&img, &addr, &count, 4));
    CHECK_EQ(count, 4);
}

static void test_ring(void)
{
    uint8_t storage[8];
    ring_t r;
    ring_init(&r, storage, sizeof(storage));
    CHECK_EQ(ring_free(&r), 7);
    for (uint8_t i = 0; i < 7; i++) {
        CHECK(ring_put(&r, i));
    }
    CHECK(!ring_put(&r, 99));
    uint8_t b = 0;
    for (uint8_t i = 0; i < 7; i++) {
        CHECK(ring_get(&r, &b));
        CHECK_EQ(b, i);
    }
    CHECK(!ring_get(&r, &b));
}

void suite_protocol(void)
{
    RUN(test_crc_check_values);
    RUN(test_write_frame);
    RUN(test_read_frame);
    RUN(test_fixed);
    RUN(test_regimage_runs);
    RUN(test_ring);
}
