#include "adc.h"

#include "board.h"
#include "config.h"
#include "stm32f446.h"

#define SCAN_LEN     10u  /* 9 direct inputs + multiplexer */
#define BLOCK_SCANS  16u  /* conversions averaged per reading */
#define MUX_RANK     9u   /* position of the multiplexer in the scan */
#define SCAN_RATE_HZ 32000u
#define SMP_28_CYCLES 2u  /* 28 + 12 cycles at 22.5 MHz: 10 channels in 17.8 us */

/* Scan order: ADC channel for each rank, matching ctl_id_t 0-8, then the mux. */
static const uint8_t k_channels[SCAN_LEN] = { 0, 1, 4, 8, 9, 10, 11, 12, 13, 14 };

static volatile uint16_t s_dma[2][BLOCK_SCANS][SCAN_LEN];
static volatile uint16_t s_readings[CTL_COUNT];
static volatile uint32_t s_blocks;
static volatile bool s_dma_error;
static uint32_t s_restarts;
static unsigned s_mux_pos; /* select active while the current block is converted */

static void process_block(unsigned half)
{
    volatile uint16_t(*blk)[SCAN_LEN] = s_dma[half];

    for (unsigned r = 0; r < CTL_DIRECT_COUNT; r++) {
        uint32_t sum = 0u;
        for (unsigned s = 0; s < BLOCK_SCANS; s++) {
            sum += blk[s][r];
        }
        s_readings[r] = (uint16_t)sum;
    }

    /* Drop the first multiplexed sample after the select change; scale the
     * remaining 15 to the same 16-sample range. */
    uint32_t msum = 0u;
    for (unsigned s = 1; s < BLOCK_SCANS; s++) {
        msum += blk[s][MUX_RANK];
    }
    s_readings[CTL_MUX_FIRST + s_mux_pos] =
        (uint16_t)((msum * BLOCK_SCANS + (BLOCK_SCANS - 1u) / 2u) / (BLOCK_SCANS - 1u));

    /* The next scan starts at least 13 us after this interrupt. */
    s_mux_pos = (s_mux_pos + 1u) & (CTL_MUX_COUNT - 1u);
    board_mux_select(s_mux_pos);
    s_blocks++;
}

void DMA2_Stream0_IRQHandler(void)
{
    const uint32_t isr = DMA2->LISR;
    DMA2->LIFCR = isr & DMA_LISR_ALL0;
    if (isr & (DMA_LISR_TEIF0 | DMA_LISR_DMEIF0)) {
        s_dma_error = true;
    }
    if (isr & DMA_LISR_HTIF0) {
        process_block(0);
    }
    if (isr & DMA_LISR_TCIF0) {
        process_block(1);
    }
}

static void start(void)
{
    TIM2->CR1 = 0u;

    DMA2_Stream0->CR = 0u;
    for (uint32_t i = 0; i < 100000u && (DMA2_Stream0->CR & DMA_SxCR_EN); i++) {
    }
    DMA2->LIFCR = DMA_LISR_ALL0;

    ADC1->CR2 &= ~ADC_CR2_DMA;
    ADC1->SR = 0u;

    DMA2_Stream0->PAR = (uint32_t)&ADC1->DR;
    DMA2_Stream0->M0AR = (uint32_t)&s_dma[0][0][0];
    DMA2_Stream0->NDTR = 2u * BLOCK_SCANS * SCAN_LEN;
    DMA2_Stream0->FCR = 0u; /* direct mode */
    DMA2_Stream0->CR = (0UL << DMA_SxCR_CHSEL_Pos) | (2UL << DMA_SxCR_PL_Pos) |
                       (1UL << DMA_SxCR_MSIZE_Pos) | (1UL << DMA_SxCR_PSIZE_Pos) | DMA_SxCR_MINC |
                       DMA_SxCR_CIRC | DMA_SxCR_TCIE | DMA_SxCR_HTIE | DMA_SxCR_TEIE;
    DMA2_Stream0->CR |= DMA_SxCR_EN;

    s_mux_pos = 0u;
    board_mux_select(0u);

    ADC1->CR2 |= ADC_CR2_DMA;
    TIM2->CNT = 0u;
    TIM2->CR1 = TIM_CR1_CEN;
}

void adc_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
    (void)RCC->AHB1ENR;

    ADC123_COMMON->CCR = 1UL << ADC_CCR_ADCPRE_Pos; /* 90 MHz / 4 = 22.5 MHz */

    uint32_t smpr1 = 0u;
    uint32_t smpr2 = 0u;
    for (unsigned ch = 0; ch < 10u; ch++) {
        smpr2 |= (uint32_t)SMP_28_CYCLES << (3u * ch);
    }
    for (unsigned ch = 10; ch < 19u; ch++) {
        smpr1 |= (uint32_t)SMP_28_CYCLES << (3u * (ch - 10u));
    }
    ADC1->SMPR1 = smpr1;
    ADC1->SMPR2 = smpr2;

    uint32_t sqr3 = 0u;
    uint32_t sqr2 = 0u;
    for (unsigned r = 0; r < SCAN_LEN; r++) {
        if (r < 6u) {
            sqr3 |= (uint32_t)k_channels[r] << (5u * r);
        } else {
            sqr2 |= (uint32_t)k_channels[r] << (5u * (r - 6u));
        }
    }
    ADC1->SQR1 = (SCAN_LEN - 1u) << ADC_SQR1_L_Pos;
    ADC1->SQR2 = sqr2;
    ADC1->SQR3 = sqr3;

    ADC1->CR1 = ADC_CR1_SCAN; /* 12-bit */
    /* Rising edge of TIM2 TRGO (EXTSEL 0110), continuous DMA requests. */
    ADC1->CR2 = ADC_CR2_ADON | ADC_CR2_DDS | (1UL << ADC_CR2_EXTEN_Pos) | (6UL << ADC_CR2_EXTSEL_Pos);
    for (volatile uint32_t i = 0; i < 1000u; i++) {
        /* ADC power-up stabilization, a few microseconds */
    }

    TIM2->PSC = 0u;
    TIM2->ARR = APB1_TIMER_HZ / SCAN_RATE_HZ - 1u;
    TIM2->CR2 = 2UL << TIM_CR2_MMS_Pos; /* TRGO on update */
    TIM2->EGR = TIM_EGR_UG;

    NVIC_SetPriority(DMA2_Stream0_IRQn, 1u);
    NVIC_EnableIRQ(DMA2_Stream0_IRQn);

    start();
}

void adc_readings(uint16_t out[CTL_COUNT])
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        out[i] = s_readings[i];
    }
    __set_PRIMASK(primask);
}

uint32_t adc_blocks(void)
{
    return s_blocks;
}

bool adc_service(void)
{
    if ((ADC1->SR & ADC_SR_OVR) == 0u && !s_dma_error) {
        return false;
    }
    s_dma_error = false;
    s_restarts++;
    start();
    return true;
}

uint32_t adc_restarts(void)
{
    return s_restarts;
}
