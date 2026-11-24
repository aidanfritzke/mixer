#include "ring.h"

void ring_init(ring_t *r, uint8_t *buf, uint16_t size)
{
    r->buf = buf;
    r->mask = (uint16_t)(size - 1u);
    r->head = 0u;
    r->tail = 0u;
}

uint16_t ring_count(const ring_t *r)
{
    return (uint16_t)((r->head - r->tail) & r->mask);
}

uint16_t ring_free(const ring_t *r)
{
    return (uint16_t)(r->mask - ring_count(r));
}

bool ring_put(ring_t *r, uint8_t b)
{
    uint16_t next = (uint16_t)((r->head + 1u) & r->mask);
    if (next == r->tail) {
        return false;
    }
    r->buf[r->head] = b;
    __atomic_signal_fence(__ATOMIC_SEQ_CST); /* data before index */
    r->head = next;
    return true;
}

bool ring_get(ring_t *r, uint8_t *b)
{
    if (r->tail == r->head) {
        return false;
    }
    *b = r->buf[r->tail];
    __atomic_signal_fence(__ATOMIC_SEQ_CST); /* read before releasing the slot */
    r->tail = (uint16_t)((r->tail + 1u) & r->mask);
    return true;
}
