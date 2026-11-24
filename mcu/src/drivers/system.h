/*
 * Clock tree, 1 kHz SysTick, independent watchdog, reset cause and software
 * reset.
 */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    CLOCK_SRC_HSE_BYPASS, /* 8 MHz from the ST-LINK MCO */
    CLOCK_SRC_HSI,        /* fallback when the HSE does not start */
} clock_src_t;

/* 180 MHz SYSCLK, APB1 45 MHz, APB2 90 MHz, over-drive on, 5 wait states.
 * Returns false if the PLL fails to lock. */
bool clock_init(clock_src_t *src);

void systick_init(void);
uint32_t systick_ms(void);
void delay_ms(uint32_t ms);

void iwdg_init(uint32_t timeout_ms);
void iwdg_refresh(void);
/* Lengthens the timeout to about 32 s for flash erase, then restores it. */
void iwdg_extend(void);
void iwdg_restore(void);

typedef enum {
    RESET_POWER_ON,
    RESET_PIN,
    RESET_SOFTWARE,
    RESET_WATCHDOG,
    RESET_BROWNOUT,
    RESET_OTHER,
} reset_cause_t;

/* Reads and clears the reset flags. Call once at startup. */
reset_cause_t reset_cause_read(void);
const char *reset_cause_name(reset_cause_t c);

void system_reset(void) __attribute__((noreturn));

#endif /* SYSTEM_H */
