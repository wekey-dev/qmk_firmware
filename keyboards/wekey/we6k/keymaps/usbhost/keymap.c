// Copyright 2026 WeKey
// SPDX-License-Identifier: GPL-2.0-or-later
//
// USB host test: the core's host (NRF_CORE_CMD_USB_HOST), seen from QMK. The
// state and each external key (matrix row, column, keycode) are printed; the
// keys are typed too. Hold OUT and press:
//   1  host on     A  host off
//   *  2 seconds of QMK SPI traffic on the host chip's bus (nothing selected),
//      at other settings than the core's: the host must go on undisturbed

#include QMK_KEYBOARD_H
#include "spi_master.h"
#include "print.h"
#include "nrf_core.h"
#include "nrf_usb_host.h"

enum layers { _BASE, _BT, _SYS, _TEST };
enum keycodes { HOST_ON = SAFE_RANGE, HOST_OFF, SPI_LOAD };

// clang-format off
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [_BASE] = LAYOUT(
        KC_1,    KC_A,    KC_X,    KC_MUTE,
        MO(_BT), MO(_SYS), MO(_TEST)
    ),
    [_BT] = LAYOUT(
        BT_PRF1, BT_PRF2, BT_PRF3, BT_UNPR,
        _______, OU_2P4G, OU_USB
    ),
    [_SYS] = LAYOUT(
        KC_CAPS, RM_TOGG, RM_NEXT, QK_BOOT,
        _______, _______, OU_AUTO
    ),
    [_TEST] = LAYOUT(
        HOST_ON, HOST_OFF, _______, SPI_LOAD,
        _______, _______, _______
    ),
    NRF_USB_HOST_KEYS(_BASE),
    NRF_USB_HOST_TRNS(_BT),
    NRF_USB_HOST_TRNS(_SYS),
    NRF_USB_HOST_TRNS(_TEST)
};
// clang-format on

#if defined(ENCODER_MAP_ENABLE)
const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][NUM_DIRECTIONS] = {
    [0 ... 3] = {ENCODER_CCW_CW(KC_VOLD, KC_VOLU)},
};
#endif

static uint32_t spi_until;
static uint32_t spi_count, spi_errors;

static void spi_load(void) {
    static const uint8_t pattern[64] = {0x55, 0xAA, 0xFF, 0x00};
    if (!spi_start(NO_PIN, true, 3, 64)) { /* 1 MHz, mode 3 */
        spi_errors++;
        return;
    }
    if (spi_transmit(pattern, sizeof(pattern)) != SPI_STATUS_SUCCESS) {
        spi_errors++;
    }
    spi_stop();
    spi_count++;
}

void housekeeping_task_user(void) {
    static uint32_t last_state;
    uint32_t        state = nrf_core->usb_host_state();

    if (state != last_state) {
        last_state = state;
        uprintf("host state 0x%04lX:%s%s%s%s%s%s%s%s\n", (unsigned long)state, state & NRF_CORE_USB_HOST_ENABLED ? " enabled" : "", state & NRF_CORE_USB_HOST_POWERED ? " powered" : "", state & NRF_CORE_USB_HOST_CONNECTED ? " connected" : "", state & NRF_CORE_USB_HOST_READY ? " ready" : "", state & NRF_CORE_USB_HOST_UNSUPPORTED ? " unsupported" : "", state & NRF_CORE_USB_HOST_WAIT_VBUS ? " wait-vbus" : "", state & NRF_CORE_USB_HOST_TIMED_OUT ? " timed-out" : "", state & NRF_CORE_USB_HOST_ERROR ? " error" : "");
    }
    if (spi_until) {
        spi_load();
        if (timer_expired32(timer_read32(), spi_until)) {
            spi_until = 0;
            uprintf("SPI: %lu transfers of 64 bytes, %lu errors\n", (unsigned long)spi_count, (unsigned long)spi_errors);
        }
    }
}

/* Idle would stop the SPI load */
bool nrf_idle_allowed_user(void) {
    return !spi_until;
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (record->event.type == KEY_EVENT && record->event.key.row >= NRF_USB_HOST_ROW) {
        uprintf("external key %u,%u: 0x%04X %s\n", record->event.key.row, record->event.key.col, keycode, record->event.pressed ? "down" : "up");
    }
    if (keycode < HOST_ON || keycode > SPI_LOAD) {
        return true;
    }
    if (record->event.pressed) {
        switch (keycode) {
            case HOST_ON:
                uprintf("host on: %ld\n", (long)nrf_core_command(NRF_CORE_CMD_USB_HOST, 1));
                break;
            case HOST_OFF:
                uprintf("host off: %ld\n", (long)nrf_core_command(NRF_CORE_CMD_USB_HOST, 0));
                break;
            case SPI_LOAD:
                spi_init();
                spi_count = spi_errors = 0;
                spi_until = timer_read32() + 2000;
                break;
        }
    }
    return false;
}
