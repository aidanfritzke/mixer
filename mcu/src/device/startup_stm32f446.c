/*
 * Reset handler and vector table for the STM32F446 (97 peripheral interrupts).
 *
 * Unused interrupts go to Default_Handler, which stops in a loop; the
 * independent watchdog then resets the MCU. The FPGA keeps its last settings
 * while the firmware restarts.
 */
#include <stdint.h>

#include "stm32f446.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;

int main(void);

void Reset_Handler(void);
void Default_Handler(void);

void NMI_Handler(void) __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler(void) __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void) __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void) __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void) __attribute__((weak, alias("Default_Handler")));
void USART1_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));
void USART2_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));
void DMA2_Stream0_IRQHandler(void) __attribute__((weak, alias("Default_Handler")));

#define CORE_VECTORS 16u
#define IRQ_VECTORS  97u

typedef void (*vector_t)(void);

/* Ranged designators fill every slot, then named entries override them. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverride-init"
__attribute__((section(".isr_vector"), used))
const vector_t g_vectors[CORE_VECTORS + IRQ_VECTORS] = {
    [0 ... CORE_VECTORS + IRQ_VECTORS - 1] = Default_Handler,
    [0]  = (vector_t)(uintptr_t)&_estack,
    [1]  = Reset_Handler,
    [2]  = NMI_Handler,
    [3]  = HardFault_Handler,
    [4]  = MemManage_Handler,
    [5]  = BusFault_Handler,
    [6]  = UsageFault_Handler,
    [7]  = 0,
    [8]  = 0,
    [9]  = 0,
    [10] = 0,
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    [13] = 0,
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,
    [CORE_VECTORS + USART1_IRQn]       = USART1_IRQHandler,
    [CORE_VECTORS + USART2_IRQn]       = USART2_IRQHandler,
    [CORE_VECTORS + DMA2_Stream0_IRQn] = DMA2_Stream0_IRQHandler,
};
#pragma GCC diagnostic pop

/* Keep GCC from turning the copy loops into library calls before .data exists. */
__attribute__((optimize("no-tree-loop-distribute-patterns")))
void Reset_Handler(void)
{
    /* Enable the FPU (CP10 and CP11 full access) before any floating-point code. */
    SCB->CPACR |= (0xFUL << 20);
    __DSB();
    __ISB();

    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0u;
    }

    (void)main();
    for (;;) {
    }
}

void Default_Handler(void)
{
    __disable_irq();
    for (;;) {
    }
}
