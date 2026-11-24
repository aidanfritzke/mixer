/*
 * NUCLEO-F446RE pin map. mcu/README.md lists the same assignments with the
 * Nucleo header pins for wiring.
 *
 *   ADC1 (analog)  PA0 IN0 fader A      PA1 IN1 fader B      PA4 IN4 crossfader
 *                  PB0 IN8 filter A     PB1 IN9 filter B     PC0 IN10 master
 *                  PC1 IN11 HP level    PC2 IN12 HP blend    PC3 IN13 echo level
 *                  PC4 IN14 74HC4051 COM (trims, EQ)
 *                  Spare: PA6 IN6, PA7 IN7, PC5 IN15
 *   Mux select     PC6 S0, PC8 S1, PC9 S2
 *   SPI2 to FPGA   PB12 CS (GPIO), PB13 SCK, PB14 MISO, PB15 MOSI (AF5)
 *   FPGA READY     PC7 input, pull-down
 *   Buttons        PC10 cue A, PC11 cue B, PC12 echo on, PD2 beat fraction,
 *                  PB4 tap, PB5 split cue (to ground, internal pull-up)
 *   MIDI out       PA9 USART1 TX (AF7), 31,250 baud
 *   Debug console  PA2 USART2 TX, PA3 USART2 RX (AF7) via ST-LINK, 115,200 baud
 *   Status LED     PA5 LD2
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "ctl_ids.h"
#include "stm32f446.h"

typedef enum {
    GPIO_MODE_INPUT = 0u,
    GPIO_MODE_OUTPUT = 1u,
    GPIO_MODE_AF = 2u,
    GPIO_MODE_ANALOG = 3u,
} gpio_mode_t;

typedef enum {
    GPIO_PULL_NONE = 0u,
    GPIO_PULL_UP = 1u,
    GPIO_PULL_DOWN = 2u,
} gpio_pull_t;

void gpio_config(GPIO_TypeDef *port, unsigned pin, gpio_mode_t mode, gpio_pull_t pull, unsigned af);

static inline void gpio_write(GPIO_TypeDef *port, unsigned pin, bool high)
{
    port->BSRR = high ? (1UL << pin) : (1UL << (pin + 16u));
}

static inline bool gpio_read(const GPIO_TypeDef *port, unsigned pin)
{
    return (port->IDR & (1UL << pin)) != 0u;
}

void board_init(void);

void board_led(bool on);
bool board_fpga_ready(void);
void board_spi_cs(bool asserted);
void board_mux_select(unsigned pos);

/* Raw button states, true while pressed. */
void board_buttons(bool pressed[BTN_COUNT]);

#endif /* BOARD_H */
