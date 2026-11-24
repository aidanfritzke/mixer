/*
 * Byte ring buffer, single producer and single consumer (one side may be an
 * interrupt). Size must be a power of two.
 */
#ifndef RING_H
#define RING_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint16_t mask;
    volatile uint16_t head; /* written by the producer */
    volatile uint16_t tail; /* written by the consumer */
} ring_t;

void ring_init(ring_t *r, uint8_t *buf, uint16_t size);
bool ring_put(ring_t *r, uint8_t b);
bool ring_get(ring_t *r, uint8_t *b);
uint16_t ring_count(const ring_t *r);
uint16_t ring_free(const ring_t *r);

#endif /* RING_H */
