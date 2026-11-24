/*
 * Image of the FPGA's writable registers, with a dirty flag per register so
 * each tick sends only what changed.
 */
#ifndef REGIMAGE_H
#define REGIMAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "mixer_regs.h"

typedef struct {
    uint32_t val[REG_SPACE];
    bool dirty[REG_SPACE];
} regimage_t;

void regimage_init(regimage_t *img);
void regimage_set(regimage_t *img, uint8_t addr, uint32_t value);
uint32_t regimage_get(const regimage_t *img, uint8_t addr);
void regimage_mark_all(regimage_t *img);
bool regimage_any_dirty(const regimage_t *img);

/* Finds the next run of contiguous dirty registers at or after *addr, at
 * most max_count long. Returns false when none is left. */
bool regimage_next_run(const regimage_t *img, uint8_t *addr, uint8_t *count, uint8_t max_count);
void regimage_clear(regimage_t *img, uint8_t addr, uint8_t count);

#endif /* REGIMAGE_H */
