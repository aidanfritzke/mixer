/*
 * Mixer control firmware for the NUCLEO-F446RE.
 *
 * A 1 kHz control tick reads the controls, converts them to gains and
 * coefficients, and sends the changed registers to the FPGA over SPI
 * (architecture: STM32 firmware architecture).
 */
#include <stddef.h>
#include <string.h>

#include "adc.h"
#include "app.h"
#include "board.h"
#include "config.h"
#include "crc.h"
#include "flash.h"
#include "link.h"
#include "midi.h"
#include "spi.h"
#include "system.h"
#include "uart.h"
#include "version.h"

#define BOOT_BUTTON_MS   150u /* button presses before this are ignored */
#define RETAINED_MAGIC   0x52544E31u /* "RTN1" */

/* UI state that survives a watchdog or software reset, so a firmware
 * restart does not change cue, echo or tempo settings (FR-20). */
typedef struct {
    uint32_t magic;
    ui_state_t ui;
    uint32_t crc;
} retained_t;

static retained_t s_retained __attribute__((section(".noinit")));
static app_t s_app;

/* ------------------------------------------------------------ Retained */

static uint32_t retained_crc(const retained_t *r)
{
    return crc32(r, offsetof(retained_t, crc));
}

static bool retained_load(ui_state_t *ui)
{
    if (s_retained.magic != RETAINED_MAGIC || s_retained.crc != retained_crc(&s_retained)) {
        return false;
    }
    memcpy(ui, &s_retained.ui, sizeof(*ui));
    return ui->frac_idx < BEAT_FRACTIONS && ui->bpm >= BPM_MIN && ui->bpm <= BPM_MAX;
}

static void retained_save(const ui_state_t *ui)
{
    if (memcmp(&s_retained.ui, ui, sizeof(*ui)) == 0 && s_retained.magic == RETAINED_MAGIC) {
        return;
    }
    s_retained.magic = RETAINED_MAGIC;
    memcpy(&s_retained.ui, ui, sizeof(*ui));
    s_retained.crc = retained_crc(&s_retained);
}

/* ------------------------------------------------------------ Settings */

static void settings_load(app_t *a)
{
    const settings_t *stored = (const settings_t *)SETTINGS_FLASH_ADDR;
    if (settings_valid(stored)) {
        memcpy(&a->settings, stored, sizeof(a->settings));
        a->settings_from_flash = true;
        unsigned repaired = settings_sanitize(&a->settings);
        if (repaired != 0u) {
            console_log("settings: %u fields out of range, defaults used for them", repaired);
        }
    } else {
        settings_defaults(&a->settings);
        a->settings_from_flash = false;
    }
}

bool app_save_settings(app_t *a)
{
    settings_seal(&a->settings);
    bool ok = flash_write_sector(SETTINGS_FLASH_SECTOR, SETTINGS_FLASH_ADDR, &a->settings,
                                 sizeof(a->settings));
    ok = ok && memcmp((const void *)SETTINGS_FLASH_ADDR, &a->settings, sizeof(a->settings)) == 0;
    console_log("settings: %s", ok ? "saved" : "save FAILED");
    return ok;
}

/* --------------------------------------------------------- Calibration */

void app_cal_start(app_t *a)
{
    cal_begin(&a->cal);
    display_pin(&a->display, "CAL");
    console_log("calibration: move every control from end to end, leave the EQ and "
                "filter knobs at their center detents, then press TAP (or type 'save')");
}

void app_cal_finish(app_t *a)
{
    unsigned n = cal_finish(&a->cal, a->raw, a->settings.cal);
    console_log("calibration: %u of %u controls updated", n, (unsigned)CTL_COUNT);
    bool ok = app_save_settings(a);
    display_unpin(&a->display);
    display_show(&a->display, ok ? "donE" : " Err", systick_ms());
}

/* ---------------------------------------------------------------- MIDI */

static void midi_send(const midi_map_t *m, uint8_t value)
{
    uint8_t msg[3];
    size_t n = midi_cc(msg, m->channel, m->cc, value);
    (void)uart_write(UART_MIDI, msg, n); /* dropped if the queue is full */
}

/* ------------------------------------------------------------ Controls */

static void controls_update(app_t *a, uint32_t now)
{
    adc_readings(a->raw);
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        a->cond[i] = hyst_update(&a->hyst[i], a->raw[i], HYST_BAND);
        a->pos[i] = ctl_normalize(a->cond[i], &a->settings.cal[i], ctl_is_detent((ctl_id_t)i));
    }
    cal_observe(&a->cal, a->raw);

    const bool report = (now - a->boot_ms) >= BOOT_SETTLE_MS && !a->cal.active;
    for (unsigned i = 0; i < CTL_COUNT; i++) {
        uint8_t v = midi_value(a->pos[i]);
        if (v == a->last7[i]) {
            continue;
        }
        a->last7[i] = v;
        if (report) {
            char text[DISPLAY_CHARS + 1u];
            display_text_control(text, (ctl_id_t)i, a->pos[i]);
            display_show(&a->display, text, now);
            midi_send(&midi_ctl_map[i], v);
        }
    }
    a->controls_valid = true;
}

/* ------------------------------------------------------------- Buttons */

static void toggle(app_t *a, bool *flag, btn_id_t id, uint32_t now)
{
    *flag = !*flag;
    char text[DISPLAY_CHARS + 1u];
    display_text_onoff(text, *flag);
    display_show(&a->display, text, now);
    midi_send(&midi_btn_map[id], *flag ? 127u : 0u);
}

static void on_press(app_t *a, btn_id_t id, uint32_t now)
{
    switch (id) {
    case BTN_CUE_A:
        toggle(a, &a->ui.cue_a, id, now);
        break;
    case BTN_CUE_B:
        toggle(a, &a->ui.cue_b, id, now);
        break;
    case BTN_ECHO_ON:
        toggle(a, &a->ui.echo_on, id, now);
        break;
    case BTN_SPLIT:
        toggle(a, &a->ui.split_cue, id, now);
        break;
    case BTN_BEAT: {
        a->ui.frac_idx = (uint8_t)((a->ui.frac_idx + 1u) % BEAT_FRACTIONS);
        unsigned effective = 0u;
        (void)echo_delay_samples(a->ui.bpm, a->ui.frac_idx, FPGA_FS_HZ, &effective);
        char text[DISPLAY_CHARS + 1u];
        display_text_fraction(text, effective);
        display_show(&a->display, text, now);
        midi_send(&midi_btn_map[id], a->ui.frac_idx);
        break;
    }
    case BTN_TAP:
        if (a->cal.active) {
            app_cal_finish(a);
            break;
        }
        if (tap_press(&a->tap, now)) {
            a->ui.bpm = a->tap.bpm;
        }
        a->display.holding = false; /* show the BPM at once */
        midi_send(&midi_btn_map[id], 127u);
        break;
    default:
        break;
    }
}

static void buttons_update(app_t *a, uint32_t now)
{
    bool raw[BTN_COUNT];
    board_buttons(raw);
    const bool active = (now - a->boot_ms) >= BOOT_BUTTON_MS;
    for (unsigned i = 0; i < BTN_COUNT; i++) {
        if (debounce_update(&a->btn[i], raw[i], DEBOUNCE_MS) == BTN_EVENT_PRESS && active) {
            on_press(a, (btn_id_t)i, now);
        }
    }
}

/* -------------------------------------------------------- Session glue */

static void prepare_image(void *ctx, uint32_t switches, uint32_t now, regimage_t *img)
{
    app_t *a = (app_t *)ctx;
    mixer_update(&a->mixer, a->pos, &a->ui, switches, now, img);
}

static void log_session_events(app_t *a)
{
    session_t *s = &a->session;
    const uint32_t ev = s->events;
    s->events = 0u;
    if (ev == 0u) {
        return;
    }
    if (ev & SESS_EV_READY) {
        console_log("fpga: READY");
    }
    if (ev & SESS_EV_READY_LOST) {
        console_log("fpga: READY lost; waiting");
    }
    if (ev & SESS_EV_ID_BAD) {
        console_log("fpga: bad ID 0x%08lX (expected 0x%08lX)", (unsigned long)s->id,
                    (unsigned long)MIXER_ID_MAGIC);
    }
    if (ev & SESS_EV_INCOMPATIBLE) {
        console_log("fpga: revision %lu.%lu.%lu is incompatible (firmware needs major %u); staying muted",
                    (unsigned long)FPGA_REV_MAJOR(s->fpga_rev), (unsigned long)FPGA_REV_MINOR(s->fpga_rev),
                    (unsigned long)FPGA_REV_PATCH(s->fpga_rev), (unsigned)MIXER_FPGA_MAJOR_REQUIRED);
    }
    if (ev & SESS_EV_SCRATCH_BAD) {
        console_log("fpga: SCRATCH read-back mismatch; retrying");
    }
    if (ev & (SESS_EV_COLD_START | SESS_EV_WARM_START)) {
        console_log("fpga: %s start, revision %lu.%lu.%lu, hash %07lx%s",
                    (ev & SESS_EV_COLD_START) ? "cold" : "warm",
                    (unsigned long)FPGA_REV_MAJOR(s->fpga_rev), (unsigned long)FPGA_REV_MINOR(s->fpga_rev),
                    (unsigned long)FPGA_REV_PATCH(s->fpga_rev), (unsigned long)GIT_HASH_VALUE(s->git_hash),
                    (s->git_hash & GIT_HASH_DIRTY) ? " (dirty)" : "");
    }
    if (ev & SESS_EV_FPGA_RESTART) {
        console_log("fpga: restarted (MUTED set); repeating startup");
    }
    if (ev & SESS_EV_LINK_ERRORS) {
        console_log("fpga: reported link errors (crc %lu, framing %lu total); resending all registers",
                    (unsigned long)s->fpga_crc_errors, (unsigned long)s->fpga_frame_errors);
    }
    if (ev & SESS_EV_READ_FAILS) {
        console_log("fpga: %u consecutive failed reads; repeating startup", (unsigned)LINK_READ_FAIL_LIMIT);
    }
    if (ev & SESS_EV_WRITE_FAIL) {
        console_log("fpga: SPI write timeout");
    }
}

/* ----------------------------------------------------------------- LED */

static void led_update(const app_t *a, uint32_t now)
{
    bool on;
    if (a->cal.active) {
        on = (now / 50u) & 1u; /* 10 Hz */
    } else {
        switch (a->session.state) {
        case SESS_RUN:
            on = (now % 1000u) < 100u; /* heartbeat */
            break;
        case SESS_INCOMPATIBLE:
            on = true;
            break;
        default:
            on = (now / 125u) & 1u; /* 4 Hz: waiting for the FPGA */
            break;
        }
    }
    board_led(on);
}

/* ---------------------------------------------------------------- Main */

static void tick(app_t *a, uint32_t now)
{
    iwdg_refresh();

    if (adc_service()) {
        console_log("adc: overrun, scan restarted");
    }
    /* Every multiplexed control has a reading after 9 blocks (4.5 ms). */
    if (adc_blocks() >= 9u) {
        controls_update(a, now);
    }
    buttons_update(a, now);

    /* Holding cue A and cue B at power-up starts calibration. */
    static bool boot_check_done;
    if (!boot_check_done && now - a->boot_ms >= BOOT_BUTTON_MS) {
        boot_check_done = true;
        if (a->btn[BTN_CUE_A].pressed && a->btn[BTN_CUE_B].pressed) {
            app_cal_start(a);
        }
    }

    if (a->controls_valid) {
        mixer_update(&a->mixer, a->pos, &a->ui, session_switches(&a->session), now, &a->img);
        regimage_set(&a->img, REG_DISPLAY, display_value(&a->display, a->ui.bpm, now));
        session_tick(&a->session, &a->img, now);
        log_session_events(a);
    }

    console_poll(a);
    led_update(a, now);
    retained_save(&a->ui);
}

int main(void)
{
    app_t *a = &s_app;
    memset(a, 0, sizeof(*a));

    bool clock_ok = clock_init(&a->clock_src);
    systick_init();
    board_init();
    if (!clock_ok) {
        /* No usable system clock: blink fast until the watchdog resets. */
        iwdg_init(IWDG_TIMEOUT_MS);
        for (;;) {
            board_led(true);
            for (volatile uint32_t i = 0; i < 200000u; i++) {
            }
            board_led(false);
            for (volatile uint32_t i = 0; i < 200000u; i++) {
            }
        }
    }
    iwdg_init(IWDG_TIMEOUT_MS);
    a->reset_cause = reset_cause_read();

    uart_init();
    console_init();
    __enable_irq();

    console_log("%s", "");
    console_log("mixer mcu %s (%s%s), reset: %s, clock: %s", FW_VERSION_STRING, FW_GIT_HASH,
                FW_GIT_DIRTY ? ", dirty" : "", reset_cause_name(a->reset_cause),
                a->clock_src == CLOCK_SRC_HSE_BYPASS ? "HSE 8 MHz" : "HSI 16 MHz (HSE failed)");

    settings_load(a);
    console_log("settings: %s", a->settings_from_flash ? "loaded from flash" : "defaults (none stored)");

    ui_state_default(&a->ui);
    const bool warm = a->reset_cause != RESET_POWER_ON && a->reset_cause != RESET_BROWNOUT;
    if (warm && retained_load(&a->ui)) {
        a->ui_restored = true;
        console_log("ui: restored cue, echo and tempo state");
    }
    tap_init(&a->tap, a->ui.bpm);

    regimage_init(&a->img);
    mixer_init(&a->mixer, (float)a->settings.xf_cut_in_permille / 1000.0f);
    display_init(&a->display);

    link_ops_t ops;
    link_get_ops(&ops);
    session_init(&a->session, &ops, prepare_image, a);

    spi_init();
    adc_init();

    a->boot_ms = systick_ms();
    uint32_t last = a->boot_ms;
    for (;;) {
        uint32_t now;
        while ((now = systick_ms()) == last) {
            __WFI();
        }
        last = now;
        tick(a, now);
    }
}
