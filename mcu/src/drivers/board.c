#include "board.h"

#define AF_SPI2  5u
#define AF_USART 7u

typedef struct {
    GPIO_TypeDef *port;
    unsigned pin;
} pin_t;

static const pin_t k_buttons[BTN_COUNT] = {
    [BTN_CUE_A] = { GPIOC, 10 },
    [BTN_CUE_B] = { GPIOC, 11 },
    [BTN_ECHO_ON] = { GPIOC, 12 },
    [BTN_BEAT] = { GPIOD, 2 },
    [BTN_TAP] = { GPIOB, 4 },
    [BTN_SPLIT] = { GPIOB, 5 },
};

static const pin_t k_analog[] = {
    { GPIOA, 0 }, { GPIOA, 1 }, { GPIOA, 4 }, { GPIOB, 0 }, { GPIOB, 1 },
    { GPIOC, 0 }, { GPIOC, 1 }, { GPIOC, 2 }, { GPIOC, 3 }, { GPIOC, 4 },
    /* spares, kept analog to avoid floating digital inputs */
    { GPIOA, 6 }, { GPIOA, 7 }, { GPIOC, 5 },
};

void gpio_config(GPIO_TypeDef *port, unsigned pin, gpio_mode_t mode, gpio_pull_t pull, unsigned af)
{
    const unsigned s2 = pin * 2u;
    port->MODER = (port->MODER & ~(3UL << s2)) | ((uint32_t)mode << s2);
    port->PUPDR = (port->PUPDR & ~(3UL << s2)) | ((uint32_t)pull << s2);
    port->OTYPER &= ~(1UL << pin);
    if (mode == GPIO_MODE_AF || mode == GPIO_MODE_OUTPUT) {
        port->OSPEEDR = (port->OSPEEDR & ~(3UL << s2)) | (2UL << s2); /* fast */
    }
    if (mode == GPIO_MODE_AF) {
        const unsigned reg = pin >> 3;
        const unsigned s4 = (pin & 7u) * 4u;
        port->AFR[reg] = (port->AFR[reg] & ~(0xFUL << s4)) | ((uint32_t)af << s4);
    }
}

void board_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIODEN;
    (void)RCC->AHB1ENR;

    /* Status LED */
    gpio_config(GPIOA, 5, GPIO_MODE_OUTPUT, GPIO_PULL_NONE, 0);
    board_led(false);

    /* Analog inputs */
    for (unsigned i = 0; i < sizeof(k_analog) / sizeof(k_analog[0]); i++) {
        gpio_config(k_analog[i].port, k_analog[i].pin, GPIO_MODE_ANALOG, GPIO_PULL_NONE, 0);
    }

    /* Multiplexer select lines */
    gpio_config(GPIOC, 6, GPIO_MODE_OUTPUT, GPIO_PULL_NONE, 0);
    gpio_config(GPIOC, 8, GPIO_MODE_OUTPUT, GPIO_PULL_NONE, 0);
    gpio_config(GPIOC, 9, GPIO_MODE_OUTPUT, GPIO_PULL_NONE, 0);
    board_mux_select(0);

    /* SPI2: CS idles high before the pins switch to SPI. */
    board_spi_cs(false);
    gpio_config(GPIOB, 12, GPIO_MODE_OUTPUT, GPIO_PULL_NONE, 0);
    gpio_config(GPIOB, 13, GPIO_MODE_AF, GPIO_PULL_NONE, AF_SPI2);
    gpio_config(GPIOB, 14, GPIO_MODE_AF, GPIO_PULL_DOWN, AF_SPI2);
    gpio_config(GPIOB, 15, GPIO_MODE_AF, GPIO_PULL_NONE, AF_SPI2);

    /* READY reads low while the FPGA is unconfigured or disconnected. */
    gpio_config(GPIOC, 7, GPIO_MODE_INPUT, GPIO_PULL_DOWN, 0);

    for (unsigned i = 0; i < BTN_COUNT; i++) {
        gpio_config(k_buttons[i].port, k_buttons[i].pin, GPIO_MODE_INPUT, GPIO_PULL_UP, 0);
    }

    /* UARTs */
    gpio_config(GPIOA, 2, GPIO_MODE_AF, GPIO_PULL_NONE, AF_USART);
    gpio_config(GPIOA, 3, GPIO_MODE_AF, GPIO_PULL_UP, AF_USART);
    gpio_config(GPIOA, 9, GPIO_MODE_AF, GPIO_PULL_NONE, AF_USART);
}

void board_led(bool on)
{
    gpio_write(GPIOA, 5, on);
}

bool board_fpga_ready(void)
{
    return gpio_read(GPIOC, 7);
}

void board_spi_cs(bool asserted)
{
    gpio_write(GPIOB, 12, !asserted);
}

void board_mux_select(unsigned pos)
{
    const uint32_t set = ((pos & 1u) ? (1UL << 6) : 0u) | ((pos & 2u) ? (1UL << 8) : 0u) |
                         ((pos & 4u) ? (1UL << 9) : 0u);
    const uint32_t all = (1UL << 6) | (1UL << 8) | (1UL << 9);
    GPIOC->BSRR = set | ((all & ~set) << 16);
}

void board_buttons(bool pressed[BTN_COUNT])
{
    for (unsigned i = 0; i < BTN_COUNT; i++) {
        pressed[i] = !gpio_read(k_buttons[i].port, k_buttons[i].pin);
    }
}
