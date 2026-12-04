// Copyright 2026 WeKey
// SPDX-License-Identifier: GPL-2.0-or-later

#include QMK_KEYBOARD_H
#include "nrf_usb_host.h"

enum layers {
    _BASE,
    _BT,
    _SYS,
    _MOUSE,
};

// BT_PRF1..3, BT_UNPR, OU_2P4G, OU_USB, OU_AUTO: QMK connection keycodes (platforms/nrf/nrf_keycodes.c);
// NRF_OFF: power off (platforms/nrf/nrf_keycodes.h)

// clang-format off
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    /*
     * ┌─────┬─────┬─────┐
     * │  1  │  A  │  X  ├─────┐
     * ├─────┼─────┼─────┤  *  │   * (or the EC11 push): mute
     * │ BT  │ SYS │ OUT ├─────┘   EC11: volume down / up
     * └─────┴─────┴─────┘
     * BT / SYS / OUT: hold for _BT / _SYS / _MOUSE
     */
    [_BASE] = LAYOUT(
        KC_1,    KC_A,    KC_X,    KC_MUTE,
        MO(_BT), MO(_SYS), MO(_MOUSE)
    ),
    /*
     * Hold BT:
     * 1 / A / X: BT_PRF1..3, type to BLE host 1 / 2 / 3 (also with USB plugged in)
     * *: BT_UNPR, forget the host of the current BLE profile (or the dongle)
     * SYS: OU_2P4G, type to the 2.4 GHz USB dongle (pairs one if none is)
     * OUT: OU_USB, type over USB
     * Each leaves automatic output (USB > dongle > BLE) until SYS + OUT or a restart.
     */
    [_BT] = LAYOUT(
        BT_PRF1, BT_PRF2, BT_PRF3, BT_UNPR,
        _______, OU_2P4G, OU_USB
    ),
    /*
     * Hold SYS:
     * 1: Caps Lock (LED on P0.09); A: RGB on / off; X: next RGB effect;
     * *: bootloader (QK_BOOT); OUT: OU_AUTO, back to automatic output;
     * BT: NRF_OFF, power off now (System OFF once the keys are released; any
     * key wakes the keyboard)
     */
    [_SYS] = LAYOUT(
        KC_CAPS, RM_TOGG, RM_NEXT, QK_BOOT,
        NRF_OFF, _______, OU_AUTO
    ),
    /*
     * Hold OUT (mouse test): 1: left click; A: cursor up; X: right click;
     * *: USBH_TG, the USB host port (another keyboard on J2) on / off
     */
    [_MOUSE] = LAYOUT(
        MS_BTN1, MS_UP,   MS_BTN2, USBH_TG,
        _______, _______, _______
    ),

    /* The keyboard on J2: as it is, on every layer */
    NRF_USB_HOST_KEYS(_BASE),
    NRF_USB_HOST_TRNS(_BT),
    NRF_USB_HOST_TRNS(_SYS),
    NRF_USB_HOST_TRNS(_MOUSE)
};

#if defined(ENCODER_MAP_ENABLE)
// EC11 (optional, shares the matrix position of the * key: its push button)
const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][NUM_DIRECTIONS] = {
    [_BASE]  = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU) },
    [_BT]    = { ENCODER_CCW_CW(_______, _______) },
    [_SYS]   = { ENCODER_CCW_CW(_______, _______) },
    [_MOUSE] = { ENCODER_CCW_CW(_______, _______) },
};
#endif
// clang-format on
