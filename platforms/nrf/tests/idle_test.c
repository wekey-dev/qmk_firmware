// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Presses a key around the moment the keyboard goes idle, with the real
// nrf_power.c and sym_defer_pk.c on a simulated clock: no press may be lost,
// none may come out more than once, the keyboard must still go idle, and a
// key held for long must not stop it. Run with run.sh.
#include <stdio.h>
#include "quantum.h"
#include "nrf_core.h"
#include "nrf_platform.h"

#define STEP_MS 0.02 /* resolution of the simulated clock */
#define TAP_MS 80.0

matrix_row_t raw_matrix[MATRIX_ROWS], matrix[MATRIX_ROWS];

static double   now, press_at, release_at, activity_at;
static double   idle_ms; /* time spent waiting for a wake pin */
static uint32_t armed, output_bits;

/* ---- the key and the core ---- */

static bool key_down(void) {
    return now >= press_at && now < release_at;
}
int gpio_read_pin(pin_t pin) {
    (void)pin;
    return !key_down(); /* pull-up */
}
static uint32_t core_uptime(void) {
    return (uint32_t)now;
}
static void core_busy_wait(uint32_t us) {
    now += us / 1000.0;
}
static void core_sleep_until(uint32_t ms) {
    if (now < ms) {
        now = ms;
    }
}
static int32_t core_wake_config(uint32_t pin, uint32_t mode) {
    (void)pin;
    armed = mode;
    return 0;
}
static uint32_t core_wait_event(uint32_t timeout) {
    double end = now + timeout;
    while (now < end) {
        if ((armed == NRF_CORE_WAKE_LEVEL_LOW && key_down()) || (armed == NRF_CORE_WAKE_LEVEL_HIGH && !key_down())) {
            return NRF_CORE_EVT_GPIO_WAKE;
        }
        now += STEP_MS;
        idle_ms += STEP_MS;
    }
    return 0;
}
static uint32_t core_conn_state(void) {
    return output_bits;
}
static int32_t core_command(uint32_t cmd, uint32_t arg) {
    (void)cmd;
    (void)arg;
    return NRF_CORE_ENOTSUP; /* no scan sync */
}
static uint32_t core_requests(void) {
    return 0;
}
static void core_key_trace(uint32_t event, uint32_t key) {
    (void)event;
    (void)key;
}

static const struct nrf_core_api api = {
    .uptime_ms        = core_uptime,
    .busy_wait_us     = core_busy_wait,
    .sleep_until_ms   = core_sleep_until,
    .gpio_wake_config = core_wake_config,
    .wait_event       = core_wait_event,
    .conn_state       = core_conn_state,
    .command          = core_command,
    .requests         = core_requests,
    .key_trace        = core_key_trace,
};
const struct nrf_core_api *nrf_core = &api;

/* ---- QMK ---- */

fast_timer_t timer_read_fast(void) {
    return (uint32_t)now;
}
matrix_row_t matrix_get_row(uint8_t row) {
    return matrix[row];
}
uint32_t last_matrix_activity_elapsed(void) {
    return (uint32_t)(now - activity_at);
}
uint32_t last_input_activity_elapsed(void) {
    return 0;
}
void suspend_power_down_quantum(void) {}
void clear_keyboard(void) {}

/* ---- the test ---- */

struct result {
    unsigned presses, releases;
};

/* The main loop until `end`: scan, debounce, nrf_power_task(). The key is read
 * at the start of the scan; what follows until the wake pins are armed takes
 * `after_scan` ms (the window for a press that the scan did not see). */
static struct result run(double end, double after_scan) {
    struct result res = {0};
    while (now < end) {
        matrix_row_t raw     = key_down() ? 1 : 0;
        bool         changed = raw != raw_matrix[0];
        matrix_row_t before  = matrix[0];
        raw_matrix[0]        = raw;
        debounce(raw_matrix, matrix, changed);
        if (matrix[0] != before) {
            activity_at = now;
            res.presses += matrix[0] != 0;
            res.releases += matrix[0] == 0;
        }
        now += after_scan;
        nrf_power_task();
        now += STEP_MS;
    }
    return res;
}

static double clock_base;

static void start(double gap, double hold) {
    clock_base += 100000;
    now = activity_at = clock_base;
    press_at          = now + gap;
    release_at        = press_at + hold;
    idle_ms           = 0;
}

int main(void) {
    static const struct {
        const char *name;
        uint32_t    bits;
    } outputs[] = {{"USB", NRF_CORE_CONN_OUTPUT_USB}, {"BLE", 0}, {"dongle", NRF_CORE_CONN_DONGLE}};
    int bad = 0;

    debounce_init();
    for (unsigned o = 0; o < ARRAY_SIZE(outputs); o++) {
        unsigned n = 0, lost = 0, repeated = 0;

        output_bits = outputs[o].bits;
        for (double gap = NRF_IDLE_TIMEOUT_MS - 30; gap < NRF_IDLE_TIMEOUT_MS + 30; gap += 0.03) {
            start(gap, TAP_MS);
            struct result r = run(press_at + 1000, 0.3);
            n++;
            lost += r.presses == 0;
            repeated += r.presses > 1 || r.releases > 1;
        }
        printf("%-6s debounce %2d ms: %u presses, %u lost, %u repeated\n", outputs[o].name, DEBOUNCE, n, lost, repeated);
        bad += lost + repeated;
    }

    start(1e9, TAP_MS);
    run(clock_base + 10000, 0.3);
    printf("untouched for 10 s: idle %.0f ms\n", idle_ms);
    bad += idle_ms < 9000;

    start(100, 30000); /* held: scanned for NRF_IDLE_HELD_TIMEOUT_MS, then idle */
    struct result r = run(clock_base + 32000, 0.3);
    printf("held for 30 s: idle %.0f ms, %u press, %u release\n", idle_ms, r.presses, r.releases);
    bad += idle_ms < 15000 || r.presses != 1 || r.releases != 1;

    puts(bad ? "FAILED" : "OK");
    return bad != 0;
}
