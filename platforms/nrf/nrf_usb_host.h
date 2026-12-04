// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The keyboard on the USB host port (NRF_USB_HOST_MAX3421E) as rows of this
// keyboard's matrix: keymaps, layers, combos, VIA... work on its keys as on
// the keyboard's own. The keyboard
//   - has MATRIX_COLS 8 and NRF_USB_HOST_ROWS rows without pins at the end of
//     its matrix (null in keyboard.json's matrix_pins),
//   - defines NRF_USB_HOST_MATRIX in config.h,
//   - calls nrf_usb_host_matrix_scan() from matrix_scan_kb(),
//   - and its keymaps fill the rows: NRF_USB_HOST_KEYS / _TRNS below.
#pragma once

#include <stdint.h>
#include <stdbool.h>

/* First row: the 8 modifiers (usages 0xE0..0xE7); first, so that Shift is down
 * before the letter of the same report. Then usages 0x00..0x97, 8 per row:
 * everything a 104 / 105 / 109 key keyboard has. */
#define NRF_USB_HOST_ROWS 20
#define NRF_USB_HOST_ROW (MATRIX_ROWS - NRF_USB_HOST_ROWS)

/* After each debounce (matrix_scan_kb()): puts the next report into matrix[],
 * and passes this keyboard's host LEDs on */
void nrf_usb_host_matrix_scan(void);

/* Switch the host on / off (also on again after it stopped by itself); on?
 * Off after a restart. */
void nrf_usb_host_toggle(void);
bool nrf_usb_host_is_on(void);

/* In a keymap, after the layers' LAYOUT(): each key as itself on this layer;
 * every key transparent.
 *     [_BASE] = LAYOUT(...),  NRF_USB_HOST_KEYS(_BASE),
 *     [_FN]   = LAYOUT(...),  NRF_USB_HOST_TRNS(_FN),
 * A layer with neither has KC_NO there: no external key types on it. */
#define NRF_USB_HOST_KEYS_ROW_(layer, n, u) [layer][NRF_USB_HOST_ROW + (n)] = {(u), (u) + 1, (u) + 2, (u) + 3, (u) + 4, (u) + 5, (u) + 6, (u) + 7}
// clang-format off
#define NRF_USB_HOST_KEYS(layer) \
    NRF_USB_HOST_KEYS_ROW_(layer, 0, KC_LEFT_CTRL), \
    [layer][NRF_USB_HOST_ROW + 1] = {KC_NO, KC_NO, KC_NO, KC_NO, KC_A, KC_B, KC_C, KC_D}, \
    NRF_USB_HOST_KEYS_ROW_(layer, 2, 0x08), \
    NRF_USB_HOST_KEYS_ROW_(layer, 3, 0x10), \
    NRF_USB_HOST_KEYS_ROW_(layer, 4, 0x18), \
    NRF_USB_HOST_KEYS_ROW_(layer, 5, 0x20), \
    NRF_USB_HOST_KEYS_ROW_(layer, 6, 0x28), \
    NRF_USB_HOST_KEYS_ROW_(layer, 7, 0x30), \
    NRF_USB_HOST_KEYS_ROW_(layer, 8, 0x38), \
    NRF_USB_HOST_KEYS_ROW_(layer, 9, 0x40), \
    NRF_USB_HOST_KEYS_ROW_(layer, 10, 0x48), \
    NRF_USB_HOST_KEYS_ROW_(layer, 11, 0x50), \
    NRF_USB_HOST_KEYS_ROW_(layer, 12, 0x58), \
    NRF_USB_HOST_KEYS_ROW_(layer, 13, 0x60), \
    NRF_USB_HOST_KEYS_ROW_(layer, 14, 0x68), \
    NRF_USB_HOST_KEYS_ROW_(layer, 15, 0x70), \
    NRF_USB_HOST_KEYS_ROW_(layer, 16, 0x78), \
    NRF_USB_HOST_KEYS_ROW_(layer, 17, 0x80), \
    NRF_USB_HOST_KEYS_ROW_(layer, 18, 0x88), \
    NRF_USB_HOST_KEYS_ROW_(layer, 19, 0x90)
#define NRF_USB_HOST_TRNS(layer) \
    [layer][NRF_USB_HOST_ROW ... MATRIX_ROWS - 1] = {[0 ... MATRIX_COLS - 1] = KC_TRNS}
// clang-format on
