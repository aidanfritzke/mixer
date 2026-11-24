#include "uart.h"

#include "config.h"
#include "ring.h"
#include "stm32f446.h"

typedef struct {
    USART_TypeDef *regs;
    ring_t tx;
    ring_t rx;
    uint32_t dropped;
} uart_t;

static uint8_t s_dbg_tx[2048];
static uint8_t s_dbg_rx[128];
static uint8_t s_midi_tx[256];
static uint8_t s_none[2];

static uart_t s_uart[UART_COUNT];

static void enable_txe(uart_t *u)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    u->regs->CR1 |= USART_CR1_TXEIE;
    __set_PRIMASK(primask);
}

static void isr(uart_t *u)
{
    const uint32_t sr = u->regs->SR;
    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        const uint8_t b = (uint8_t)u->regs->DR; /* also clears ORE */
        if (!ring_put(&u->rx, b)) {
            u->dropped++;
        }
    }
    if ((sr & USART_SR_TXE) && (u->regs->CR1 & USART_CR1_TXEIE)) {
        uint8_t b;
        if (ring_get(&u->tx, &b)) {
            u->regs->DR = b;
        } else {
            u->regs->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

void USART2_IRQHandler(void)
{
    isr(&s_uart[UART_DEBUG]);
}

void USART1_IRQHandler(void)
{
    isr(&s_uart[UART_MIDI]);
}

static void setup(uart_t *u, USART_TypeDef *regs, uint32_t pclk, uint32_t baud, bool rx)
{
    u->regs = regs;
    regs->CR1 = 0u;
    regs->BRR = (pclk + baud / 2u) / baud; /* oversampling by 16 */
    regs->CR2 = 0u;
    regs->CR3 = 0u;
    regs->CR1 = USART_CR1_UE | USART_CR1_TE | (rx ? (USART_CR1_RE | USART_CR1_RXNEIE) : 0u);
}

void uart_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;

    ring_init(&s_uart[UART_DEBUG].tx, s_dbg_tx, sizeof(s_dbg_tx));
    ring_init(&s_uart[UART_DEBUG].rx, s_dbg_rx, sizeof(s_dbg_rx));
    ring_init(&s_uart[UART_MIDI].tx, s_midi_tx, sizeof(s_midi_tx));
    ring_init(&s_uart[UART_MIDI].rx, s_none, sizeof(s_none));

    setup(&s_uart[UART_DEBUG], USART2, APB1_HZ, 115200u, true);
    setup(&s_uart[UART_MIDI], USART1, APB2_HZ, 31250u, false);

    NVIC_SetPriority(USART2_IRQn, 2u);
    NVIC_SetPriority(USART1_IRQn, 2u);
    NVIC_EnableIRQ(USART2_IRQn);
    NVIC_EnableIRQ(USART1_IRQn);
}

bool uart_write(uart_id_t id, const uint8_t *data, size_t len)
{
    uart_t *u = &s_uart[id];
    if (ring_free(&u->tx) < len) {
        u->dropped++;
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        (void)ring_put(&u->tx, data[i]);
    }
    enable_txe(u);
    return true;
}

size_t uart_tx_free(uart_id_t id)
{
    return ring_free(&s_uart[id].tx);
}

bool uart_read(uart_id_t id, uint8_t *b)
{
    return ring_get(&s_uart[id].rx, b);
}

void uart_flush(uart_id_t id)
{
    uart_t *u = &s_uart[id];
    for (uint32_t i = 0; i < 20000000u; i++) {
        if (ring_count(&u->tx) == 0u && (u->regs->SR & USART_SR_TC)) {
            return;
        }
    }
}

uint32_t uart_dropped(uart_id_t id)
{
    return s_uart[id].dropped;
}
