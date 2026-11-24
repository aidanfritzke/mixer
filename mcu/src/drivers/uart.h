/*
 * Interrupt-driven UARTs: USART2 debug console (115,200 baud, through the
 * ST-LINK virtual COM port) and USART1 MIDI out (31,250 baud, transmit only).
 */
#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    UART_DEBUG,
    UART_MIDI,
    UART_COUNT
} uart_id_t;

void uart_init(void);

/* Queues bytes for transmission. Returns false, queuing nothing, if the
 * whole buffer does not fit. */
bool uart_write(uart_id_t id, const uint8_t *data, size_t len);
size_t uart_tx_free(uart_id_t id);

/* Reads one received byte (debug console only). */
bool uart_read(uart_id_t id, uint8_t *b);

/* Blocks until everything queued has been sent (used before a reset). */
void uart_flush(uart_id_t id);

uint32_t uart_dropped(uart_id_t id);

#endif /* UART_H */
