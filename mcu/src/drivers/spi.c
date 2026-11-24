#include "spi.h"

#include "board.h"
#include "stm32f446.h"

#define SPI_WAIT_LIMIT 10000u

/* CS-high time between frames and CS-to-clock setup: at least 1 us, so the
 * FPGA's synchronizers see every edge (about 180 cycles at 180 MHz). */
static void cs_gap(void)
{
    for (volatile uint32_t i = 0; i < 60u; i++) {
    }
}

void spi_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_SPI2EN;
    (void)RCC->APB1ENR;
    SPI2->CR1 = 0u;
    /* Master, CPOL 0, CPHA 0, BR = 010 (/8), software NSS held high. */
    SPI2->CR1 = SPI_CR1_MSTR | (2UL << SPI_CR1_BR_Pos) | SPI_CR1_SSM | SPI_CR1_SSI;
    SPI2->CR1 |= SPI_CR1_SPE;
}

static bool wait_flag(uint32_t flag, bool set)
{
    for (uint32_t i = 0; i < SPI_WAIT_LIMIT; i++) {
        if (((SPI2->SR & flag) != 0u) == set) {
            return true;
        }
    }
    return false;
}

bool spi_transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    bool ok = true;

    /* Discard any stale received byte. */
    while (SPI2->SR & SPI_SR_RXNE) {
        (void)SPI2->DR;
    }

    board_spi_cs(true);
    cs_gap();
    for (size_t i = 0; i < len && ok; i++) {
        ok = wait_flag(SPI_SR_TXE, true);
        if (!ok) {
            break;
        }
        *(volatile uint8_t *)&SPI2->DR = tx[i];
        ok = wait_flag(SPI_SR_RXNE, true);
        if (!ok) {
            break;
        }
        uint8_t b = *(volatile uint8_t *)&SPI2->DR;
        if (rx != NULL) {
            rx[i] = b;
        }
    }
    ok = wait_flag(SPI_SR_BSY, false) && ok;
    board_spi_cs(false);
    cs_gap();
    return ok;
}
