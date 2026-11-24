/*
 * Application state shared by the main loop and the debug console.
 */
#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

#include "conditioning.h"
#include "ctl_ids.h"
#include "debounce.h"
#include "display.h"
#include "mixer.h"
#include "regimage.h"
#include "session.h"
#include "settings.h"
#include "system.h"
#include "tap_tempo.h"

typedef struct {
    settings_t settings;
    regimage_t img;
    mixer_t mixer;
    session_t session;
    display_t display;
    tap_tempo_t tap;
    ui_state_t ui;
    cal_session_t cal;

    hyst_t hyst[CTL_COUNT];
    uint16_t raw[CTL_COUNT];  /* 16-sample sums from the ADC */
    uint16_t cond[CTL_COUNT]; /* after hysteresis */
    float pos[CTL_COUNT];     /* 0.0 to 1.0 */
    uint8_t last7[CTL_COUNT]; /* last 7-bit value, for movement detection */
    bool controls_valid;

    debounce_t btn[BTN_COUNT];

    clock_src_t clock_src;
    reset_cause_t reset_cause;
    bool settings_from_flash;
    bool ui_restored;
    uint32_t boot_ms;
} app_t;

void app_cal_start(app_t *a);
void app_cal_finish(app_t *a);
bool app_save_settings(app_t *a);

void console_init(void);
void console_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void console_poll(app_t *a);

#endif /* APP_H */
