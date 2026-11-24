#include "regimage.h"

#include <string.h>

void regimage_init(regimage_t *img)
{
    memset(img, 0, sizeof(*img));
}

void regimage_set(regimage_t *img, uint8_t addr, uint32_t value)
{
    if (addr >= REG_SPACE || !reg_is_param(addr)) {
        return;
    }
    if (img->val[addr] != value) {
        img->val[addr] = value;
        img->dirty[addr] = true;
    }
}

uint32_t regimage_get(const regimage_t *img, uint8_t addr)
{
    return addr < REG_SPACE ? img->val[addr] : 0u;
}

void regimage_mark_all(regimage_t *img)
{
    for (unsigned a = 0; a < REG_SPACE; a++) {
        if (reg_is_param((uint8_t)a)) {
            img->dirty[a] = true;
        }
    }
}

bool regimage_any_dirty(const regimage_t *img)
{
    for (unsigned a = 0; a < REG_SPACE; a++) {
        if (img->dirty[a]) {
            return true;
        }
    }
    return false;
}

bool regimage_next_run(const regimage_t *img, uint8_t *addr, uint8_t *count, uint8_t max_count)
{
    unsigned a = *addr;
    while (a < REG_SPACE && !img->dirty[a]) {
        a++;
    }
    if (a >= REG_SPACE) {
        return false;
    }
    unsigned n = 0;
    while (a + n < REG_SPACE && img->dirty[a + n] && n < max_count) {
        n++;
    }
    *addr = (uint8_t)a;
    *count = (uint8_t)n;
    return true;
}

void regimage_clear(regimage_t *img, uint8_t addr, uint8_t count)
{
    for (unsigned i = 0; i < count && addr + i < REG_SPACE; i++) {
        img->dirty[addr + i] = false;
    }
}
