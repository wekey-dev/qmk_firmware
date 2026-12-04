// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// VIA names of the nrf keycodes (../nrf_keycodes.c): a request on the raw HID
// link and its reply translated between the real keycodes and QK_KB_0..7.
// Run by run.sh.
#include <stdio.h>
#include <string.h>
#include "quantum.h"
#include "nrf_core.h"
#include "via.h"

bool process_record_nrf(uint16_t keycode, keyrecord_t *record);

// nrf_core.h's inline helpers go through this table; none is called here
const struct nrf_core_api *nrf_core;
static int power_off_calls;
void nrf_power_off_request(void) {
    power_off_calls++;
}

static int failures;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            failures++;                                                \
        }                                                              \
    } while (0)

static uint16_t kc_at(const uint8_t *p, int i) {
    return (p[i] << 8) | p[i + 1];
}

static void put_kc(uint8_t *p, int i, uint16_t kc) {
    p[i]     = kc >> 8;
    p[i + 1] = kc & 0xFF;
}

// One request / reply as raw_hid_task() runs it: the packet from the host
// goes to "via.c" (here: `answer` copies a reply into the same buffer, or
// leaves it as is, i.e. the echo of a set command), the reply goes out.
// `stored` gets what the keymap saw.
static void session(uint8_t *p, const uint8_t *answer, uint8_t *stored) {
    nrf_via_request_begin(p, 32);
    if (stored) memcpy(stored, p, 32);
    if (answer) memcpy(p, answer, 32);
    nrf_via_reply(p, 32);
    nrf_via_request_end();
}

static void packet(uint8_t *p, uint8_t command, uint8_t a, uint8_t b, uint8_t c) {
    memset(p, 0, 32);
    p[0] = command;
    p[1] = a;
    p[2] = b;
    p[3] = c;
}

int main(void) {
    uint8_t p[32], sent[32], stored[32], answer[32];

    // VIA log: "5 1 8 3 126 7" (set_keycode QK_KB_7) was answered with
    // "5 1 8 3 126 63" and VIA reported an error: the keymap gets NRF_OFF,
    // the echo goes back as sent
    packet(p, id_dynamic_keymap_set_keycode, 1, 8, 3);
    put_kc(p, 4, QK_KB_7);
    memcpy(sent, p, 32);
    session(p, NULL, stored);
    CHECK(kc_at(stored, 4) == NRF_OFF);
    CHECK(memcmp(p, sent, 32) == 0);

    // The real keycode from VIA ("Any" key): stored as is, echoed as sent
    packet(p, id_dynamic_keymap_set_keycode, 0, 0, 0);
    put_kc(p, 4, NRF_OFF);
    memcpy(sent, p, 32);
    session(p, NULL, stored);
    CHECK(kc_at(stored, 4) == NRF_OFF);
    CHECK(memcmp(p, sent, 32) == 0);

    // The keyboard's own (QK_KB_8) and plain keys are not ours
    packet(p, id_dynamic_keymap_set_keycode, 0, 0, 0);
    put_kc(p, 4, QK_KB_8);
    session(p, NULL, stored);
    CHECK(kc_at(stored, 4) == QK_KB_8);
    CHECK(kc_at(p, 4) == QK_KB_8);

    // set_buffer: names and real keycodes mixed, each slot back as sent;
    // size clamped to the packet (slot at [30] is the last whole one)
    packet(p, id_dynamic_keymap_set_buffer, 0, 0, 255);
    put_kc(p, 4, QK_KB_3);
    put_kc(p, 6, QK_BLUETOOTH_PROFILE1); // real, "Any" key
    put_kc(p, 8, KC_C);
    put_kc(p, 30, QK_KB_5);
    memcpy(sent, p, 32);
    session(p, NULL, stored);
    CHECK(kc_at(stored, 4) == QK_BLUETOOTH_PROFILE1);
    CHECK(kc_at(stored, 6) == QK_BLUETOOTH_PROFILE1);
    CHECK(kc_at(stored, 8) == KC_C);
    CHECK(kc_at(stored, 30) == QK_BLUETOOTH_PROFILE3);
    CHECK(memcmp(p, sent, 32) == 0);

    // set_encoder
    packet(p, id_dynamic_keymap_set_encoder, 0, 0, 1);
    put_kc(p, 4, QK_KB_2);
    memcpy(sent, p, 32);
    session(p, NULL, stored);
    CHECK(kc_at(stored, 4) == QK_OUTPUT_2P4GHZ);
    CHECK(memcmp(p, sent, 32) == 0);

    // get_keycode / get_encoder: the keymap's real keycode gets its name
    packet(p, id_dynamic_keymap_get_keycode, 0, 1, 2);
    memcpy(answer, p, 32);
    put_kc(answer, 4, QK_BLUETOOTH_PROFILE2);
    session(p, answer, NULL);
    CHECK(kc_at(p, 4) == QK_KB_4);
    put_kc(answer, 4, KC_A);
    session(p, answer, NULL);
    CHECK(kc_at(p, 4) == KC_A);
    packet(p, id_dynamic_keymap_get_encoder, 0, 0, 0);
    memcpy(answer, p, 32);
    put_kc(answer, 4, QK_BLUETOOTH_UNPAIR);
    session(p, answer, NULL);
    CHECK(kc_at(p, 4) == QK_KB_6);

    // get_buffer: only the slots inside size
    packet(p, id_dynamic_keymap_get_buffer, 0, 28, 4); // two keycodes
    memcpy(answer, p, 32);
    put_kc(answer, 4, QK_BLUETOOTH_PROFILE1);
    put_kc(answer, 6, KC_B);
    put_kc(answer, 8, QK_BLUETOOTH_PROFILE3); // beyond size
    session(p, answer, NULL);
    CHECK(kc_at(p, 4) == QK_KB_3);
    CHECK(kc_at(p, 6) == KC_B);
    CHECK(kc_at(p, 8) == QK_BLUETOOTH_PROFILE3);

    // Odd offset: the first byte is half a keycode, slots start at [5]
    packet(p, id_dynamic_keymap_get_buffer, 0, 1, 5);
    memcpy(answer, p, 32);
    put_kc(answer, 5, QK_OUTPUT_AUTO);
    session(p, answer, NULL);
    CHECK(kc_at(p, 5) == QK_KB_0);

    // Other commands untouched both ways
    packet(p, id_get_keyboard_value, 0, 0, 0);
    put_kc(p, 4, QK_KB_0);
    session(p, NULL, stored);
    CHECK(kc_at(stored, 4) == QK_KB_0);
    CHECK(kc_at(p, 4) == QK_KB_0);

    // Not handled by via.c (id_unhandled back): left alone
    packet(p, id_dynamic_keymap_set_keycode, 0, 0, 0);
    put_kc(p, 4, QK_KB_1);
    nrf_via_request_begin(p, 32);
    p[0] = id_unhandled;
    nrf_via_reply(p, 32);
    nrf_via_request_end();
    CHECK(kc_at(p, 4) == QK_OUTPUT_USB);

    // Only one reply per request
    packet(p, id_dynamic_keymap_get_keycode, 0, 0, 0);
    nrf_via_request_begin(p, 32);
    put_kc(p, 4, QK_OUTPUT_USB);
    nrf_via_reply(p, 32);
    CHECK(kc_at(p, 4) == QK_KB_1);
    put_kc(p, 4, QK_OUTPUT_USB);
    nrf_via_reply(p, 32);
    CHECK(kc_at(p, 4) == QK_OUTPUT_USB);
    nrf_via_request_end();

    // Outside a request (the keyboard sending on its own): left alone
    packet(p, id_dynamic_keymap_get_keycode, 0, 0, 0);
    put_kc(p, 4, QK_OUTPUT_USB);
    nrf_via_reply(p, 32);
    CHECK(kc_at(p, 4) == QK_OUTPUT_USB);

    // A QK_KB_n left in the keymap acts as its keycode: QK_KB_7 powers off
    keyrecord_t rec = {.event = {.pressed = true}};
    CHECK(!process_record_nrf(QK_KB_7, &rec));
    CHECK(power_off_calls == 1);
    CHECK(process_record_nrf(QK_KB_8, &rec)); // the keyboard's own: not ours
    CHECK(process_record_nrf(KC_A, &rec));

    if (failures) {
        printf("keycodes_test: %d failed\n", failures);
        return 1;
    }
    printf("keycodes_test: ok\n");
    return 0;
}
