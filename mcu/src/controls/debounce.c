#include "debounce.h"

btn_event_t debounce_update(debounce_t *d, bool raw_pressed, uint8_t limit)
{
    if (raw_pressed) {
        if (d->integrator < limit) {
            d->integrator++;
        }
    } else if (d->integrator > 0u) {
        d->integrator--;
    }

    if (d->integrator >= limit && !d->pressed) {
        d->pressed = true;
        return BTN_EVENT_PRESS;
    }
    if (d->integrator == 0u && d->pressed) {
        d->pressed = false;
        return BTN_EVENT_RELEASE;
    }
    return BTN_EVENT_NONE;
}
