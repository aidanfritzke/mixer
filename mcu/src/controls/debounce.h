/*
 * Integrating debounce, sampled once per control tick (1 ms).
 */
#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BTN_EVENT_NONE = 0,
    BTN_EVENT_PRESS = 1,
    BTN_EVENT_RELEASE = 2,
} btn_event_t;

typedef struct {
    uint8_t integrator;
    bool pressed;
} debounce_t;

btn_event_t debounce_update(debounce_t *d, bool raw_pressed, uint8_t limit);

#endif /* DEBOUNCE_H */
