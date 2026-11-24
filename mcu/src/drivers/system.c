#include "system.h"

#include "config.h"
#include "stm32f446.h"

#define WAIT_LIMIT 2000000u

static volatile uint32_t s_ms;

static bool wait_set(volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t i = 0; i < WAIT_LIMIT; i++) {
        if ((*reg & mask) == mask) {
            return true;
        }
    }
    return false;
}

bool clock_init(clock_src_t *src)
{
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;

    /* Voltage scale 1, set while the PLL is off. */
    PWR->CR = (PWR->CR & ~PWR_CR_VOS_Msk) | (3UL << PWR_CR_VOS_Pos);

    /* The ST-LINK drives an 8 MHz clock into OSC_IN on the NUCLEO-F446RE. */
    RCC->CR |= RCC_CR_HSEBYP | RCC_CR_HSEON;
    bool hse = false;
    for (uint32_t i = 0; i < 200000u; i++) {
        if (RCC->CR & RCC_CR_HSERDY) {
            hse = true;
            break;
        }
    }
    if (!hse) {
        RCC->CR &= ~(RCC_CR_HSEON | RCC_CR_HSEBYP);
    }
    *src = hse ? CLOCK_SRC_HSE_BYPASS : CLOCK_SRC_HSI;

    /* VCO input 2 MHz, VCO 360 MHz, SYSCLK = VCO / 2 = 180 MHz. */
    const uint32_t pllm = hse ? 4u : 8u;
    RCC->PLLCFGR = (pllm << RCC_PLLCFGR_PLLM_Pos) | (180UL << RCC_PLLCFGR_PLLN_Pos) |
                   (0UL << RCC_PLLCFGR_PLLP_Pos) | (hse ? RCC_PLLCFGR_PLLSRC_HSE : 0u) |
                   (8UL << RCC_PLLCFGR_PLLQ_Pos) | (2UL << RCC_PLLCFGR_PLLR_Pos);
    RCC->CR |= RCC_CR_PLLON;
    if (!wait_set(&RCC->CR, RCC_CR_PLLRDY)) {
        return false;
    }

    /* Over-drive is required above 168 MHz. */
    PWR->CR |= PWR_CR_ODEN;
    if (!wait_set(&PWR->CSR, PWR_CSR_ODRDY)) {
        return false;
    }
    PWR->CR |= PWR_CR_ODSWEN;
    if (!wait_set(&PWR->CSR, PWR_CSR_ODSWRDY)) {
        return false;
    }

    FLASH->ACR = 5u | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    if ((FLASH->ACR & FLASH_ACR_LATENCY_Msk) != 5u) {
        return false;
    }

    /* AHB /1, APB1 /4 (45 MHz), APB2 /2 (90 MHz), then switch to the PLL. */
    RCC->CFGR = (RCC->CFGR & ~((0xFUL << RCC_CFGR_HPRE_Pos) | (7UL << RCC_CFGR_PPRE1_Pos) |
                               (7UL << RCC_CFGR_PPRE2_Pos))) |
                (5UL << RCC_CFGR_PPRE1_Pos) | (4UL << RCC_CFGR_PPRE2_Pos);
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW_Msk) | RCC_CFGR_SW_PLL;
    for (uint32_t i = 0; i < WAIT_LIMIT; i++) {
        if ((RCC->CFGR & RCC_CFGR_SWS_Msk) == RCC_CFGR_SWS_PLL) {
            return true;
        }
    }
    return false;
}

void systick_init(void)
{
    SysTick->LOAD = SYSCLK_HZ / CTRL_TICK_HZ - 1u;
    SysTick->VAL = 0u;
    SCB->SHP[SYSTICK_SHP_INDEX] = (uint8_t)(3u << (8u - NVIC_PRIO_BITS));
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE | SysTick_CTRL_TICKINT | SysTick_CTRL_ENABLE;
}

void SysTick_Handler(void)
{
    s_ms++;
}

uint32_t systick_ms(void)
{
    return s_ms;
}

void delay_ms(uint32_t ms)
{
    const uint32_t start = s_ms;
    while (s_ms - start < ms) {
        iwdg_refresh();
        __WFI();
    }
}

/* LSI is about 32 kHz (17 to 47 kHz). Prescaler /32 gives about 1 ms per count. */
static uint32_t s_iwdg_reload;

static void iwdg_wait_update(void)
{
    for (uint32_t i = 0; i < WAIT_LIMIT && (IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)); i++) {
    }
}

static void iwdg_program(uint32_t prescaler, uint32_t reload)
{
    IWDG->KR = IWDG_KEY_ACCESS;
    iwdg_wait_update();
    IWDG->PR = prescaler;
    IWDG->RLR = reload & 0xFFFu;
    iwdg_wait_update();
    IWDG->KR = IWDG_KEY_RELOAD;
}

void iwdg_init(uint32_t timeout_ms)
{
    /* Stop the watchdog while a debugger halts the core. */
    DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_IWDG_STOP;
    s_iwdg_reload = timeout_ms;
    IWDG->KR = IWDG_KEY_ENABLE;
    iwdg_program(3u, s_iwdg_reload); /* /32 */
}

void iwdg_refresh(void)
{
    IWDG->KR = IWDG_KEY_RELOAD;
}

void iwdg_extend(void)
{
    iwdg_program(7u, 0xFFFu); /* /256, about 32 s */
}

void iwdg_restore(void)
{
    iwdg_program(3u, s_iwdg_reload);
}

reset_cause_t reset_cause_read(void)
{
    const uint32_t csr = RCC->CSR;
    RCC->CSR |= RCC_CSR_RMVF;
    if (csr & RCC_CSR_PORRSTF) {
        return RESET_POWER_ON;
    }
    if (csr & RCC_CSR_BORRSTF) {
        return RESET_BROWNOUT;
    }
    if (csr & (RCC_CSR_IWDGRSTF | RCC_CSR_WWDGRSTF)) {
        return RESET_WATCHDOG;
    }
    if (csr & RCC_CSR_SFTRSTF) {
        return RESET_SOFTWARE;
    }
    if (csr & RCC_CSR_PINRSTF) {
        return RESET_PIN;
    }
    return RESET_OTHER;
}

const char *reset_cause_name(reset_cause_t c)
{
    switch (c) {
    case RESET_POWER_ON: return "power-on";
    case RESET_PIN: return "reset pin";
    case RESET_SOFTWARE: return "software";
    case RESET_WATCHDOG: return "watchdog";
    case RESET_BROWNOUT: return "brownout";
    default: return "other";
    }
}

void system_reset(void)
{
    __DSB();
    SCB->AIRCR = SCB_AIRCR_VECTKEY | (SCB->AIRCR & (7UL << 8)) | SCB_AIRCR_SYSRESETREQ;
    __DSB();
    for (;;) {
    }
}
