// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Keycodes of the nrf platform (nrf_keycodes.c), for every keyboard.
//
// Own keycodes: at the top of QMK's keyboard range QK_KB (0x7E00..0x7E3F),
// numbered downwards from 0x7E3F, away from the codes QMK and keyboards add
// upwards. Next free code: 0x7E3E.
//
// VIA names: VIA shows a named button only for QK_KB_0 + i, the i-th entry of
// "customKeycodes" in a keyboard's VIA definition. The platform gives the
// first NRF_VIA_KEYCODE_COUNT of them to the keys below (same order as
// platforms/nrf/via/custom_keycodes.json) and translates on the raw HID link:
// the keymap and EEPROM keep the real keycode (BT_PRF1 = 0x7793), VIA sees
// and sends QK_KB_n. A keyboard's own keycodes (keyboard.json "keycodes")
// therefore start after them, at QK_KB_8 (lib/python/qmk/cli/generate/
// keyboard_h.py), and come after the platform's entries in "customKeycodes".
//
//   QK_KB_0 OU_AUTO   QK_KB_1 OU_USB    QK_KB_2 OU_2P4G   QK_KB_3 BT_PRF1
//   QK_KB_4 BT_PRF2   QK_KB_5 BT_PRF3   QK_KB_6 BT_UNPR   QK_KB_7 NRF_OFF
#pragma once

#include <stdint.h>

enum nrf_keycodes {
    NRF_OFF = 0x7E3F, // power off now: nrf_power_off_request()
};

// keyboard.json "keycodes" start right after: QK_KB_8 in keyboard_h.py
#define NRF_VIA_KEYCODE_COUNT 8

// QK_KB_n -> real keycode; others unchanged
uint16_t nrf_via_keycode_from_via(uint16_t keycode);
// Translation on the raw HID link (tmk_core/protocol/nrf/nrf_protocol.c), so
// quantum/via.c stays QMK's. Only the keymap commands (get / set keycode,
// buffer, encoder) are touched; the keymap and EEPROM always get real
// keycodes.
//   nrf_via_request_begin()  a packet from the host, before raw_hid_receive():
//                            QK_KB_n -> real keycode, remembers which slots
//   nrf_via_reply()          a packet sent while the request is open (its
//                            reply): get -> QK_KB_n names, set -> the swapped
//                            slots back, so the echo is what VIA sent
//   nrf_via_request_end()    after raw_hid_receive(): other packets the
//                            keyboard sends are left alone
void nrf_via_request_begin(uint8_t *data, uint8_t length);
void nrf_via_reply(uint8_t *data, uint8_t length);
void nrf_via_request_end(void);
