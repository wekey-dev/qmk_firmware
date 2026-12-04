// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The keyboard on the USB host port as matrix rows, see nrf_usb_host.h.

#include "quantum.h"
#include "nrf_core.h"
#include "nrf_usb_host.h"

bool nrf_usb_host_is_on(void) {
    uint32_t state = nrf_core->usb_host_state();

    return (state & NRF_CORE_USB_HOST_ENABLED) && !(state & (NRF_CORE_USB_HOST_TIMED_OUT | NRF_CORE_USB_HOST_ERROR));
}

void nrf_usb_host_toggle(void) {
    nrf_core_command(NRF_CORE_CMD_USB_HOST, nrf_usb_host_is_on() ? 0 : 1);
}

#ifdef NRF_USB_HOST_MATRIX

_Static_assert(MATRIX_COLS == 8, "NRF_USB_HOST_MATRIX needs MATRIX_COLS 8");
_Static_assert(MATRIX_ROWS > NRF_USB_HOST_ROWS, "NRF_USB_HOST_MATRIX: the rows of the host port are missing");
_Static_assert(KC_A == 0x04 && KC_LEFT_CTRL == 0xE0, "basic keycodes are HID usages");

#    define USAGE_A 0x04 /* below: no key (0) or an error (1..3) */
#    define USAGE_MODS 0xE0

extern matrix_row_t matrix[MATRIX_ROWS]; /* matrix_common.c, debounced */

static uint8_t host_rows[NRF_USB_HOST_ROWS];

static void key_set(uint8_t rows[], uint8_t usage) {
    if (usage >= USAGE_MODS && usage < USAGE_MODS + 8) {
        rows[0] |= 1U << (usage - USAGE_MODS);
    } else if (usage >= USAGE_A && usage < (NRF_USB_HOST_ROWS - 1) * 8) {
        rows[1 + usage / 8] |= 1U << (usage % 8);
    }
}

/* One boot keyboard report: mods, reserved, keys[6] */
static void report_to_rows(const uint8_t *report, uint8_t rows[]) {
    bool error = false;

    memset(rows, 0, NRF_USB_HOST_ROWS);
    for (uint8_t i = 2; i < NRF_CORE_USB_HOST_REPORT_SIZE; i++) {
        error |= report[i] > 0 && report[i] < USAGE_A;
        key_set(rows, report[i]);
    }
    if (error) {
        /* Too many keys (ErrorRollOver in every slot): which ones is unknown,
         * keep the last; the modifiers are right */
        memcpy(rows, host_rows, NRF_USB_HOST_ROWS);
        rows[0] = 0;
    }
    rows[0] |= report[0];
}

void nrf_usb_host_matrix_scan(void) {
    static uint8_t last_leds;
    uint8_t        report[NRF_CORE_USB_HOST_REPORT_SIZE];
    uint8_t        rows[NRF_USB_HOST_ROWS];

    /* At most one change per scan: a press and its release that both wait
     * must not cancel out */
    while (nrf_core->usb_host_report(report, sizeof(report)) > 0) {
        report_to_rows(report, rows);
        if (memcmp(rows, host_rows, sizeof(rows)) != 0) {
            memcpy(host_rows, rows, sizeof(rows));
            break;
        }
    }
    /* Every scan: debounce() releases keys that are not in raw_matrix[].
     * These need no debounce. */
    for (uint8_t i = 0; i < NRF_USB_HOST_ROWS; i++) {
        matrix[NRF_USB_HOST_ROW + i] = host_rows[i];
    }

    uint8_t leds = host_keyboard_leds();
    if (leds != last_leds) {
        last_leds = leds;
        nrf_core->usb_host_set_leds(leds);
    }
}

#endif
