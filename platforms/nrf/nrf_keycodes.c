// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// QMK's standard connection keycodes, handled by the nrf platform for every
// keyboard (quantum.c calls process_record_nrf() right after
// process_record_kb(), so a keyboard or keymap can still override them):
//
//   OU_AUTO          automatic mode (also at every boot): pick USB (set up
//                    by a computer) > dongle (paired, within 3 s) > BLE now,
//                    then follow the cable
//   OU_USB           USB; leaves the wireless link after 5 s (core
//                    CONFIG_NRF_CORE_USB_WIRELESS_OFF_MS)
//   OU_BT            BLE, current profile (leaves the dongle)
//   OU_2P4G          the 2.4 GHz USB dongle, also with USB plugged in;
//                    without a dongle bond the keyboard waits for one to pair
//   OU_NEXT/OU_PREV  USB -> dongle -> BLE -> USB / the other way
//   BT_PRF1..BT_PRF5 type to BLE host 1..5 (one profile each), also with USB
//                    plugged in; profiles beyond CONFIG_NRF_CORE_BLE_PROFILES
//                    (3 by default) do nothing
//   BT_NEXT/BT_PREV  next / previous BLE profile
//   BT_UNPR          forget the host of the current profile (or the dongle,
//                    after OU_2P4G), advertise again
//
// The other output keys and BT_PRFn / BT_NEXT / BT_PREV switch at once and
// leave automatic mode until OU_AUTO; the core keeps that choice across
// restarts and System OFF (and, in automatic mode, the wireless link that
// connected last, tried first at boot).
//
// OU_NONE does nothing. QMK's own CONNECTION_ENABLE is not used: the core
// keeps the output.
//
// The platform's own keycodes (nrf_keycodes.h, from 0x7E3F down):
//
//   NRF_OFF          power off now (nrf_power_off_request(): System OFF once
//                    every key is released; any key or USB wakes it)
//
// VIA names (nrf_keycodes.h): QK_KB_0..QK_KB_7 stand for OU_AUTO ... NRF_OFF.
// The VIA link translates them, so the keymap holds the real keycode; a
// QK_KB_n that still reaches a key (written some other way) acts the same.
#include "quantum.h"
#include "nrf_core.h"

_Static_assert((int)NRF_OFF <= (int)QK_KB_MAX && (int)NRF_OFF > (int)QK_KB_31, "nrf keycodes: top of QK_KB, above the keyboard's own");

_Static_assert(NRF_VIA_KEYCODE_COUNT == 8, "keyboard.json keycodes start at QK_KB_8 (lib/python/qmk/cli/generate/keyboard_h.py): change both");

// Order = QK_KB_0.. = platforms/nrf/via/custom_keycodes.json
static const uint16_t via_keycodes[NRF_VIA_KEYCODE_COUNT] = {
    QK_OUTPUT_AUTO, QK_OUTPUT_USB, QK_OUTPUT_2P4GHZ, QK_BLUETOOTH_PROFILE1, QK_BLUETOOTH_PROFILE2, QK_BLUETOOTH_PROFILE3, QK_BLUETOOTH_UNPAIR, NRF_OFF,
};

uint16_t nrf_via_keycode_from_via(uint16_t keycode) {
    if (keycode >= QK_KB_0 && keycode < QK_KB_0 + NRF_VIA_KEYCODE_COUNT) {
        return via_keycodes[keycode - QK_KB_0];
    }
    return keycode;
}

#ifdef VIA_ENABLE
#    include "via.h"

static uint16_t keycode_to_via(uint16_t keycode) {
    for (uint8_t i = 0; i < NRF_VIA_KEYCODE_COUNT; i++) {
        if (via_keycodes[i] == keycode) {
            return QK_KB_0 + i;
        }
    }
    return keycode;
}

// Keycode slots of a keymap command: big-endian 16-bit keycodes at
// data[first..end), first slot at data[first]. VIA packet: [0] command, then
// for get / set keycode and encoder [1..3] layer, row / encoder, column /
// direction, [4..5] keycode; for get / set buffer [1..2] offset, [3] size,
// [4..] keycodes (an odd offset begins with half a keycode: VIA never does
// that). False for every other command.
static bool keycode_slots(const uint8_t *data, uint8_t length, uint8_t *first, uint8_t *end) {
    if (length < 6) {
        return false;
    }
    switch (data[0]) {
        case id_dynamic_keymap_get_keycode:
        case id_dynamic_keymap_set_keycode:
        case id_dynamic_keymap_get_encoder:
        case id_dynamic_keymap_set_encoder:
            *first = 4;
            *end   = 6;
            return true;
        case id_dynamic_keymap_get_buffer:
        case id_dynamic_keymap_set_buffer: {
            uint16_t e = 4 + data[3];
            *first     = 4 + (data[2] & 1);
            *end       = e < length ? e : length;
            return true;
        }
        default:
            return false;
    }
}

static bool is_set_command(uint8_t command) {
    return command == id_dynamic_keymap_set_keycode || command == id_dynamic_keymap_set_encoder || command == id_dynamic_keymap_set_buffer;
}

static uint16_t slot_get(const uint8_t *data, uint8_t i) {
    return (data[i] << 8) | data[i + 1];
}

static void slot_put(uint8_t *data, uint8_t i, uint16_t keycode) {
    data[i]     = keycode >> 8;
    data[i + 1] = keycode & 0xFF;
}

// The request being answered: open from nrf_via_request_begin() to
// nrf_via_request_end(), around raw_hid_receive(), which answers on the same
// call (via.c -> raw_hid_send()). `swapped` marks the slots of a set command
// that came as QK_KB_n and were changed to the real keycode.
_Static_assert((NRF_CORE_RAW_HID_SIZE - 4) / 2 <= 16, "one bit per keycode slot in a uint16_t");
static struct {
    bool     open;
    uint8_t  command;
    uint16_t swapped;
} request;

void nrf_via_request_begin(uint8_t *data, uint8_t length) {
    uint8_t first, end;
    request.open    = true;
    request.command = data[0];
    request.swapped = 0;
    if (!is_set_command(data[0]) || !keycode_slots(data, length, &first, &end)) {
        return;
    }
    for (uint8_t i = first, slot = 0; i + 1 < end; i += 2, slot++) {
        uint16_t keycode = slot_get(data, i);
        uint16_t real    = nrf_via_keycode_from_via(keycode);
        if (real != keycode) {
            slot_put(data, i, real);
            request.swapped |= 1u << slot;
        }
    }
}

void nrf_via_request_end(void) {
    request.open = false;
}

void nrf_via_reply(uint8_t *data, uint8_t length) {
    uint8_t first, end;
    // Only the one reply of the open request, and only if via.c handled it
    // (an unknown command comes back as id_unhandled)
    if (!request.open || data[0] != request.command) {
        return;
    }
    request.open = false;
    if (!keycode_slots(data, length, &first, &end)) {
        return;
    }
    bool set = is_set_command(data[0]);
    for (uint8_t i = first, slot = 0; i + 1 < end; i += 2, slot++) {
        // set: the echo goes back as VIA sent it (only the swapped slots);
        // get: the keymap's real keycodes get their VIA names
        if (!set || (request.swapped & (1u << slot))) {
            slot_put(data, i, keycode_to_via(slot_get(data, i)));
        }
    }
}
#endif

bool process_record_nrf(uint16_t keycode, keyrecord_t *record) {
    keycode = nrf_via_keycode_from_via(keycode);
    if (keycode == NRF_OFF) {
        if (record->event.pressed) {
            nrf_power_off_request();
        }
        return false;
    }
    if (!IS_CONNECTION_KEYCODE(keycode)) {
        return true;
    }
    if (!record->event.pressed) {
        return false;
    }
    switch (keycode) {
        case QK_OUTPUT_AUTO:
            nrf_core_output_auto();
            break;
        case QK_OUTPUT_USB:
            nrf_core_output_usb();
            break;
        case QK_OUTPUT_BLUETOOTH:
            if (nrf_core_wireless_is_dongle()) {
                nrf_core_ble_profile_select(nrf_core_ble_profile()); // back to the BLE host
            } else {
                nrf_core_output_wireless();
            }
            break;
        case QK_OUTPUT_2P4GHZ:
            nrf_core_output_dongle();
            break;
        case QK_OUTPUT_NEXT:
            nrf_core_output_next();
            break;
        case QK_OUTPUT_PREV:
            nrf_core_output_prev();
            break;
        case QK_BLUETOOTH_PROFILE1 ... QK_BLUETOOTH_PROFILE5:
            nrf_core_ble_profile_select(keycode - QK_BLUETOOTH_PROFILE1);
            break;
        case QK_BLUETOOTH_PROFILE_NEXT:
            nrf_core_ble_profile_next();
            break;
        case QK_BLUETOOTH_PROFILE_PREV:
            nrf_core_ble_profile_prev();
            break;
        case QK_BLUETOOTH_UNPAIR:
            nrf_core_unpair_current();
            break;
        default: // QK_OUTPUT_NONE: not available
            break;
    }
    return false;
}
