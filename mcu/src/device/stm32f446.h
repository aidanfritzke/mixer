/*
 * Minimal STM32F446 register definitions for the mixer firmware.
 *
 * Only the peripherals the firmware uses are defined. Type, instance and
 * register names follow ST's CMSIS device header (stm32f446xx.h), so this file
 * can be replaced by the official header without changing driver code.
 * Base addresses and register offsets were checked against ST's
 * STM32F446.svd; the static assertions at the end guard the struct layouts.
 */
#ifndef STM32F446_H
#define STM32F446_H

#include <stddef.h>
#include <stdint.h>

#define __IO volatile
#define __I  volatile const

/* ---------------------------------------------------------------- Core */

typedef struct {
    __IO uint32_t CTRL;
    __IO uint32_t LOAD;
    __IO uint32_t VAL;
    __I  uint32_t CALIB;
} SysTick_Type;

typedef struct {
    __IO uint32_t ISER[8];
    uint32_t RESERVED0[24];
    __IO uint32_t ICER[8];
    uint32_t RESERVED1[24];
    __IO uint32_t ISPR[8];
    uint32_t RESERVED2[24];
    __IO uint32_t ICPR[8];
    uint32_t RESERVED3[24];
    __IO uint32_t IABR[8];
    uint32_t RESERVED4[56];
    __IO uint8_t IP[240];
} NVIC_Type;

typedef struct {
    __I  uint32_t CPUID;
    __IO uint32_t ICSR;
    __IO uint32_t VTOR;
    __IO uint32_t AIRCR;
    __IO uint32_t SCR;
    __IO uint32_t CCR;
    __IO uint8_t  SHP[12];
    __IO uint32_t SHCSR;
    __IO uint32_t CFSR;
    __IO uint32_t HFSR;
    __IO uint32_t DFSR;
    __IO uint32_t MMFAR;
    __IO uint32_t BFAR;
    __IO uint32_t AFSR;
    __I  uint32_t PFR[2];
    __I  uint32_t DFR;
    __I  uint32_t ADR;
    __I  uint32_t MMFR[4];
    __I  uint32_t ISAR[5];
    uint32_t RESERVED0[5];
    __IO uint32_t CPACR;
} SCB_Type;

typedef struct {
    __I  uint32_t IDCODE;
    __IO uint32_t CR;
    __IO uint32_t APB1FZ;
    __IO uint32_t APB2FZ;
} DBGMCU_TypeDef;

#define SysTick ((SysTick_Type *)0xE000E010UL)
#define NVIC    ((NVIC_Type *)0xE000E100UL)
#define SCB     ((SCB_Type *)0xE000ED00UL)
#define DBGMCU  ((DBGMCU_TypeDef *)0xE0042000UL)

#define SysTick_CTRL_ENABLE    (1UL << 0)
#define SysTick_CTRL_TICKINT   (1UL << 1)
#define SysTick_CTRL_CLKSOURCE (1UL << 2)

#define SCB_AIRCR_VECTKEY      (0x05FAUL << 16)
#define SCB_AIRCR_SYSRESETREQ  (1UL << 2)

#define DBGMCU_APB1_FZ_DBG_IWDG_STOP (1UL << 12)

/* Interrupt numbers (STM32F446.svd) */
typedef enum {
    USART1_IRQn       = 37,
    USART2_IRQn       = 38,
    DMA2_Stream0_IRQn = 56,
} IRQn_Type;

#define SYSTICK_SHP_INDEX 11u /* exception 15 - 4 */
#define NVIC_PRIO_BITS    4u

static inline void __enable_irq(void)  { __asm volatile("cpsie i" ::: "memory"); }
static inline void __disable_irq(void) { __asm volatile("cpsid i" ::: "memory"); }
static inline void __WFI(void)         { __asm volatile("wfi"); }
static inline void __NOP(void)         { __asm volatile("nop"); }
static inline void __DSB(void)         { __asm volatile("dsb 0xF" ::: "memory"); }
static inline void __ISB(void)         { __asm volatile("isb 0xF" ::: "memory"); }

static inline uint32_t __get_PRIMASK(void)
{
    uint32_t r;
    __asm volatile("mrs %0, primask" : "=r"(r));
    return r;
}

static inline void __set_PRIMASK(uint32_t v)
{
    __asm volatile("msr primask, %0" ::"r"(v) : "memory");
}

static inline void NVIC_EnableIRQ(IRQn_Type irq)
{
    NVIC->ISER[(uint32_t)irq >> 5] = 1UL << ((uint32_t)irq & 31u);
}

static inline void NVIC_SetPriority(IRQn_Type irq, uint32_t prio)
{
    NVIC->IP[(uint32_t)irq] = (uint8_t)(prio << (8u - NVIC_PRIO_BITS));
}

/* ----------------------------------------------------------- Peripherals */

typedef struct {
    __IO uint32_t CR;
    __IO uint32_t PLLCFGR;
    __IO uint32_t CFGR;
    __IO uint32_t CIR;
    __IO uint32_t AHB1RSTR;
    __IO uint32_t AHB2RSTR;
    __IO uint32_t AHB3RSTR;
    uint32_t RESERVED0;
    __IO uint32_t APB1RSTR;
    __IO uint32_t APB2RSTR;
    uint32_t RESERVED1[2];
    __IO uint32_t AHB1ENR;
    __IO uint32_t AHB2ENR;
    __IO uint32_t AHB3ENR;
    uint32_t RESERVED2;
    __IO uint32_t APB1ENR;
    __IO uint32_t APB2ENR;
    uint32_t RESERVED3[2];
    __IO uint32_t AHB1LPENR;
    __IO uint32_t AHB2LPENR;
    __IO uint32_t AHB3LPENR;
    uint32_t RESERVED4;
    __IO uint32_t APB1LPENR;
    __IO uint32_t APB2LPENR;
    uint32_t RESERVED5[2];
    __IO uint32_t BDCR;
    __IO uint32_t CSR;
    uint32_t RESERVED6[2];
    __IO uint32_t SSCGR;
    __IO uint32_t PLLI2SCFGR;
    __IO uint32_t PLLSAICFGR;
    __IO uint32_t DCKCFGR;
    __IO uint32_t CKGATENR;
    __IO uint32_t DCKCFGR2;
} RCC_TypeDef;

typedef struct {
    __IO uint32_t CR;
    __IO uint32_t CSR;
} PWR_TypeDef;

typedef struct {
    __IO uint32_t ACR;
    __IO uint32_t KEYR;
    __IO uint32_t OPTKEYR;
    __IO uint32_t SR;
    __IO uint32_t CR;
    __IO uint32_t OPTCR;
} FLASH_TypeDef;

typedef struct {
    __IO uint32_t MODER;
    __IO uint32_t OTYPER;
    __IO uint32_t OSPEEDR;
    __IO uint32_t PUPDR;
    __IO uint32_t IDR;
    __IO uint32_t ODR;
    __IO uint32_t BSRR;
    __IO uint32_t LCKR;
    __IO uint32_t AFR[2];
} GPIO_TypeDef;

typedef struct {
    __IO uint32_t SR;
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t SMPR1;
    __IO uint32_t SMPR2;
    __IO uint32_t JOFR1;
    __IO uint32_t JOFR2;
    __IO uint32_t JOFR3;
    __IO uint32_t JOFR4;
    __IO uint32_t HTR;
    __IO uint32_t LTR;
    __IO uint32_t SQR1;
    __IO uint32_t SQR2;
    __IO uint32_t SQR3;
    __IO uint32_t JSQR;
    __IO uint32_t JDR1;
    __IO uint32_t JDR2;
    __IO uint32_t JDR3;
    __IO uint32_t JDR4;
    __IO uint32_t DR;
} ADC_TypeDef;

typedef struct {
    __IO uint32_t CSR;
    __IO uint32_t CCR;
    __IO uint32_t CDR;
} ADC_Common_TypeDef;

typedef struct {
    __IO uint32_t CR;
    __IO uint32_t NDTR;
    __IO uint32_t PAR;
    __IO uint32_t M0AR;
    __IO uint32_t M1AR;
    __IO uint32_t FCR;
} DMA_Stream_TypeDef;

typedef struct {
    __IO uint32_t LISR;
    __IO uint32_t HISR;
    __IO uint32_t LIFCR;
    __IO uint32_t HIFCR;
} DMA_TypeDef;

typedef struct {
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t SR;
    __IO uint32_t DR;
    __IO uint32_t CRCPR;
    __IO uint32_t RXCRCR;
    __IO uint32_t TXCRCR;
    __IO uint32_t I2SCFGR;
    __IO uint32_t I2SPR;
} SPI_TypeDef;

typedef struct {
    __IO uint32_t SR;
    __IO uint32_t DR;
    __IO uint32_t BRR;
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t CR3;
    __IO uint32_t GTPR;
} USART_TypeDef;

typedef struct {
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t SMCR;
    __IO uint32_t DIER;
    __IO uint32_t SR;
    __IO uint32_t EGR;
    __IO uint32_t CCMR1;
    __IO uint32_t CCMR2;
    __IO uint32_t CCER;
    __IO uint32_t CNT;
    __IO uint32_t PSC;
    __IO uint32_t ARR;
    __IO uint32_t RCR;
    __IO uint32_t CCR1;
    __IO uint32_t CCR2;
    __IO uint32_t CCR3;
    __IO uint32_t CCR4;
    __IO uint32_t BDTR;
    __IO uint32_t DCR;
    __IO uint32_t DMAR;
    __IO uint32_t OR;
} TIM_TypeDef;

typedef struct {
    __IO uint32_t KR;
    __IO uint32_t PR;
    __IO uint32_t RLR;
    __IO uint32_t SR;
} IWDG_TypeDef;

#define TIM2         ((TIM_TypeDef *)0x40000000UL)
#define IWDG         ((IWDG_TypeDef *)0x40003000UL)
#define SPI2         ((SPI_TypeDef *)0x40003800UL)
#define USART2       ((USART_TypeDef *)0x40004400UL)
#define PWR          ((PWR_TypeDef *)0x40007000UL)
#define USART1       ((USART_TypeDef *)0x40011000UL)
#define ADC1         ((ADC_TypeDef *)0x40012000UL)
#define ADC123_COMMON ((ADC_Common_TypeDef *)0x40012300UL)
#define GPIOA        ((GPIO_TypeDef *)0x40020000UL)
#define GPIOB        ((GPIO_TypeDef *)0x40020400UL)
#define GPIOC        ((GPIO_TypeDef *)0x40020800UL)
#define GPIOD        ((GPIO_TypeDef *)0x40020C00UL)
#define RCC          ((RCC_TypeDef *)0x40023800UL)
#define FLASH        ((FLASH_TypeDef *)0x40023C00UL)
#define DMA2         ((DMA_TypeDef *)0x40026400UL)
#define DMA2_Stream0 ((DMA_Stream_TypeDef *)(0x40026400UL + 0x010UL))

/* ----------------------------------------------------------- Bit fields */

/* RCC */
#define RCC_CR_HSEON   (1UL << 16)
#define RCC_CR_HSERDY  (1UL << 17)
#define RCC_CR_HSEBYP  (1UL << 18)
#define RCC_CR_PLLON   (1UL << 24)
#define RCC_CR_PLLRDY  (1UL << 25)

#define RCC_PLLCFGR_PLLM_Pos   0u
#define RCC_PLLCFGR_PLLN_Pos   6u
#define RCC_PLLCFGR_PLLP_Pos   16u
#define RCC_PLLCFGR_PLLSRC_HSE (1UL << 22)
#define RCC_PLLCFGR_PLLQ_Pos   24u
#define RCC_PLLCFGR_PLLR_Pos   28u

#define RCC_CFGR_SW_Pos    0u
#define RCC_CFGR_SW_Msk    (3UL << 0)
#define RCC_CFGR_SW_PLL    (2UL << 0)
#define RCC_CFGR_SWS_Msk   (3UL << 2)
#define RCC_CFGR_SWS_PLL   (2UL << 2)
#define RCC_CFGR_HPRE_Pos  4u
#define RCC_CFGR_PPRE1_Pos 10u
#define RCC_CFGR_PPRE2_Pos 13u

#define RCC_AHB1ENR_GPIOAEN (1UL << 0)
#define RCC_AHB1ENR_GPIOBEN (1UL << 1)
#define RCC_AHB1ENR_GPIOCEN (1UL << 2)
#define RCC_AHB1ENR_GPIODEN (1UL << 3)
#define RCC_AHB1ENR_DMA2EN  (1UL << 22)

#define RCC_APB1ENR_TIM2EN   (1UL << 0)
#define RCC_APB1ENR_SPI2EN   (1UL << 14)
#define RCC_APB1ENR_USART2EN (1UL << 17)
#define RCC_APB1ENR_PWREN    (1UL << 28)

#define RCC_APB2ENR_USART1EN (1UL << 4)
#define RCC_APB2ENR_ADC1EN   (1UL << 8)

#define RCC_CSR_LSION    (1UL << 0)
#define RCC_CSR_RMVF     (1UL << 24)
#define RCC_CSR_BORRSTF  (1UL << 25)
#define RCC_CSR_PINRSTF  (1UL << 26)
#define RCC_CSR_PORRSTF  (1UL << 27)
#define RCC_CSR_SFTRSTF  (1UL << 28)
#define RCC_CSR_IWDGRSTF (1UL << 29)
#define RCC_CSR_WWDGRSTF (1UL << 30)
#define RCC_CSR_LPWRRSTF (1UL << 31)

/* PWR */
#define PWR_CR_VOS_Pos   14u
#define PWR_CR_VOS_Msk   (3UL << 14)
#define PWR_CR_ODEN      (1UL << 16)
#define PWR_CR_ODSWEN    (1UL << 17)
#define PWR_CSR_ODRDY    (1UL << 16)
#define PWR_CSR_ODSWRDY  (1UL << 17)

/* FLASH */
#define FLASH_ACR_LATENCY_Msk (7UL << 0)
#define FLASH_ACR_PRFTEN (1UL << 8)
#define FLASH_ACR_ICEN   (1UL << 9)
#define FLASH_ACR_DCEN   (1UL << 10)
#define FLASH_ACR_ICRST  (1UL << 11)
#define FLASH_ACR_DCRST  (1UL << 12)

#define FLASH_SR_EOP     (1UL << 0)
#define FLASH_SR_OPERR   (1UL << 1)
#define FLASH_SR_WRPERR  (1UL << 4)
#define FLASH_SR_PGAERR  (1UL << 5)
#define FLASH_SR_PGPERR  (1UL << 6)
#define FLASH_SR_PGSERR  (1UL << 7)
#define FLASH_SR_RDERR   (1UL << 8)
#define FLASH_SR_BSY     (1UL << 16)

#define FLASH_CR_PG      (1UL << 0)
#define FLASH_CR_SER     (1UL << 1)
#define FLASH_CR_SNB_Pos 3u
#define FLASH_CR_SNB_Msk (0xFUL << 3)
#define FLASH_CR_PSIZE_Pos 8u
#define FLASH_CR_PSIZE_Msk (3UL << 8)
#define FLASH_CR_STRT    (1UL << 16)
#define FLASH_CR_LOCK    (1UL << 31)

#define FLASH_KEY1 0x45670123UL
#define FLASH_KEY2 0xCDEF89ABUL

/* ADC */
#define ADC_SR_OVR        (1UL << 5)
#define ADC_CR1_SCAN      (1UL << 8)
#define ADC_CR2_ADON      (1UL << 0)
#define ADC_CR2_DMA       (1UL << 8)
#define ADC_CR2_DDS       (1UL << 9)
#define ADC_CR2_EXTSEL_Pos 24u
#define ADC_CR2_EXTEN_Pos  28u
#define ADC_SQR1_L_Pos    20u
#define ADC_CCR_ADCPRE_Pos 16u

/* DMA stream */
#define DMA_SxCR_EN       (1UL << 0)
#define DMA_SxCR_TEIE     (1UL << 2)
#define DMA_SxCR_HTIE     (1UL << 3)
#define DMA_SxCR_TCIE     (1UL << 4)
#define DMA_SxCR_CIRC     (1UL << 8)
#define DMA_SxCR_MINC     (1UL << 10)
#define DMA_SxCR_PSIZE_Pos 11u
#define DMA_SxCR_MSIZE_Pos 13u
#define DMA_SxCR_PL_Pos    16u
#define DMA_SxCR_CHSEL_Pos 25u

#define DMA_LISR_FEIF0  (1UL << 0)
#define DMA_LISR_DMEIF0 (1UL << 2)
#define DMA_LISR_TEIF0  (1UL << 3)
#define DMA_LISR_HTIF0  (1UL << 4)
#define DMA_LISR_TCIF0  (1UL << 5)
#define DMA_LISR_ALL0   (DMA_LISR_FEIF0 | DMA_LISR_DMEIF0 | DMA_LISR_TEIF0 | DMA_LISR_HTIF0 | DMA_LISR_TCIF0)

/* SPI */
#define SPI_CR1_CPHA     (1UL << 0)
#define SPI_CR1_CPOL     (1UL << 1)
#define SPI_CR1_MSTR     (1UL << 2)
#define SPI_CR1_BR_Pos   3u
#define SPI_CR1_SPE      (1UL << 6)
#define SPI_CR1_SSI      (1UL << 8)
#define SPI_CR1_SSM      (1UL << 9)
#define SPI_SR_RXNE      (1UL << 0)
#define SPI_SR_TXE       (1UL << 1)
#define SPI_SR_OVR       (1UL << 6)
#define SPI_SR_BSY       (1UL << 7)

/* USART */
#define USART_SR_ORE     (1UL << 3)
#define USART_SR_RXNE    (1UL << 5)
#define USART_SR_TC      (1UL << 6)
#define USART_SR_TXE     (1UL << 7)
#define USART_CR1_RE     (1UL << 2)
#define USART_CR1_TE     (1UL << 3)
#define USART_CR1_RXNEIE (1UL << 5)
#define USART_CR1_TXEIE  (1UL << 7)
#define USART_CR1_UE     (1UL << 13)

/* TIM */
#define TIM_CR1_CEN      (1UL << 0)
#define TIM_CR2_MMS_Pos  4u
#define TIM_EGR_UG       (1UL << 0)

/* IWDG */
#define IWDG_KEY_ENABLE  0xCCCCUL
#define IWDG_KEY_RELOAD  0xAAAAUL
#define IWDG_KEY_ACCESS  0x5555UL
#define IWDG_SR_PVU      (1UL << 0)
#define IWDG_SR_RVU      (1UL << 1)

/* ------------------------------------------------- Interrupt handlers */

void SysTick_Handler(void);
void USART1_IRQHandler(void);
void USART2_IRQHandler(void);
void DMA2_Stream0_IRQHandler(void);

/* ------------------------------------------------- Layout checks (SVD) */

#define REG_OFFSET_CHECK(type, member, off) \
    _Static_assert(offsetof(type, member) == (off), #type "." #member " offset")

REG_OFFSET_CHECK(RCC_TypeDef, AHB1ENR, 0x30);
REG_OFFSET_CHECK(RCC_TypeDef, APB1ENR, 0x40);
REG_OFFSET_CHECK(RCC_TypeDef, APB2ENR, 0x44);
REG_OFFSET_CHECK(RCC_TypeDef, CSR, 0x74);
REG_OFFSET_CHECK(RCC_TypeDef, DCKCFGR2, 0x94);
REG_OFFSET_CHECK(FLASH_TypeDef, CR, 0x10);
REG_OFFSET_CHECK(GPIO_TypeDef, AFR, 0x20);
REG_OFFSET_CHECK(ADC_TypeDef, SQR1, 0x2C);
REG_OFFSET_CHECK(ADC_TypeDef, DR, 0x4C);
REG_OFFSET_CHECK(DMA_Stream_TypeDef, FCR, 0x14);
REG_OFFSET_CHECK(SPI_TypeDef, I2SPR, 0x20);
REG_OFFSET_CHECK(USART_TypeDef, GTPR, 0x18);
REG_OFFSET_CHECK(TIM_TypeDef, ARR, 0x2C);
REG_OFFSET_CHECK(TIM_TypeDef, OR, 0x50);
REG_OFFSET_CHECK(IWDG_TypeDef, SR, 0x0C);
REG_OFFSET_CHECK(NVIC_Type, ICER, 0x80);
REG_OFFSET_CHECK(NVIC_Type, IP, 0x300);
REG_OFFSET_CHECK(SCB_Type, SHP, 0x18);
REG_OFFSET_CHECK(SCB_Type, CPACR, 0x88);

#endif /* STM32F446_H */
