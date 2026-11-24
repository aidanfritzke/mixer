#include "flash.h"

#include "stm32f446.h"
#include "system.h"

#define FLASH_ERRORS (FLASH_SR_OPERR | FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR | FLASH_SR_RDERR)
#define PSIZE_X32 2u

static bool wait_idle(void)
{
    /* Sector erase takes up to about 4 s for a 128 KB sector. */
    for (uint32_t i = 0; i < 0xFFFFFFFFu; i++) {
        if ((FLASH->SR & FLASH_SR_BSY) == 0u) {
            return (FLASH->SR & FLASH_ERRORS) == 0u;
        }
        if ((i & 0xFFFFu) == 0u) {
            iwdg_refresh();
        }
    }
    return false;
}

static void unlock(void)
{
    if (FLASH->CR & FLASH_CR_LOCK) {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
}

bool flash_write_sector(uint32_t sector, uint32_t addr, const void *data, size_t len)
{
    if ((len & 3u) != 0u) {
        return false;
    }

    iwdg_extend();
    unlock();
    FLASH->SR = FLASH_SR_EOP | FLASH_ERRORS; /* clear stale flags */

    bool ok = wait_idle();
    if (ok) {
        FLASH->CR = (PSIZE_X32 << FLASH_CR_PSIZE_Pos) | FLASH_CR_SER | (sector << FLASH_CR_SNB_Pos);
        FLASH->CR |= FLASH_CR_STRT;
        ok = wait_idle();
        FLASH->CR &= ~(FLASH_CR_SER | FLASH_CR_SNB_Msk);
    }

    if (ok) {
        FLASH->CR = (PSIZE_X32 << FLASH_CR_PSIZE_Pos) | FLASH_CR_PG;
        const uint32_t *src = (const uint32_t *)data;
        volatile uint32_t *dst = (volatile uint32_t *)addr;
        for (size_t i = 0; i < len / 4u && ok; i++) {
            dst[i] = src[i];
            ok = wait_idle();
        }
        FLASH->CR &= ~FLASH_CR_PG;
    }

    FLASH->CR |= FLASH_CR_LOCK;

    /* Drop stale cached data from the old sector contents. */
    FLASH->ACR &= ~FLASH_ACR_DCEN;
    FLASH->ACR |= FLASH_ACR_DCRST;
    FLASH->ACR &= ~FLASH_ACR_DCRST;
    FLASH->ACR |= FLASH_ACR_DCEN;

    iwdg_restore();
    return ok;
}
