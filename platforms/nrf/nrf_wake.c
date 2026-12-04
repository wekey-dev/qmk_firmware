// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Default matrix wake for idle and System OFF (nrf_power.c): put the matrix in
// a state where any key press drives a wake pin, and arm the wake pins.
// Handles the standard COL2ROW / ROW2COL / DIRECT_PINS matrix and quadrature
// encoders; a keyboard with another matrix overrides the weak functions.

#include <stdint.h>
#include <stdbool.h>
#include "quantum.h"
#include "nrf_platform.h"

bool nrf_matrix_wake_key_down;

/* Wake on any change of a sensed line: arm the level opposite to its current
 * one; true if the line is low. Normally every line is high (pull-up) and
 * wakes on a press; a held or
 * stuck key keeps its line low, which then wakes on release instead of
 * waking the chip again at once. */
#define WAKE_SETTLE_US 10

__attribute__((unused)) static void sense_line(pin_t pin) {
    if (pin != NO_PIN) {
        gpio_set_pin_input_high(pin);
    }
}

__attribute__((unused)) static bool arm_change(pin_t pin) {
    if (pin == NO_PIN) {
        return false;
    }
    bool low = !gpio_read_pin(pin);
    nrf_core->gpio_wake_config(pin, low ? NRF_CORE_WAKE_LEVEL_HIGH : NRF_CORE_WAKE_LEVEL_LOW);
    return low;
}

__attribute__((unused)) static void disarm(pin_t pin) {
    if (pin != NO_PIN) {
        nrf_core->gpio_wake_config(pin, NRF_CORE_WAKE_DISABLE);
    }
}

__attribute__((unused)) static void unselect_line(pin_t pin) {
    if (pin == NO_PIN) {
        return;
    }
#ifdef MATRIX_UNSELECT_DRIVE_HIGH
    gpio_set_pin_output(pin);
    gpio_write_pin_high(pin);
#else
    gpio_set_pin_input_high(pin);
#endif
}

__attribute__((unused)) static void select_line(pin_t pin) {
    if (pin != NO_PIN) {
        gpio_set_pin_output(pin);
        gpio_write_pin_low(pin);
    }
}

__attribute__((unused)) static void encoders_arm(void) {
#if defined(ENCODER_ENABLE) && defined(ENCODER_A_PINS) && defined(ENCODER_B_PINS)
    static const pin_t a[] = ENCODER_A_PINS;
    static const pin_t b[] = ENCODER_B_PINS;
    for (unsigned i = 0; i < ARRAY_SIZE(a); i++) {
        arm_change(a[i]);
        arm_change(b[i]);
    }
#endif
}

__attribute__((unused)) static void encoders_disarm(void) {
#if defined(ENCODER_ENABLE) && defined(ENCODER_A_PINS) && defined(ENCODER_B_PINS)
    static const pin_t a[] = ENCODER_A_PINS;
    static const pin_t b[] = ENCODER_B_PINS;
    for (unsigned i = 0; i < ARRAY_SIZE(a); i++) {
        disarm(a[i]);
        disarm(b[i]);
    }
#endif
}

#if defined(DIRECT_PINS)

static const pin_t wake_direct[MATRIX_ROWS][MATRIX_COLS] = DIRECT_PINS;

__attribute__((weak)) bool nrf_matrix_wake_prepare(void) {
    for (unsigned r = 0; r < MATRIX_ROWS; r++) {
        for (unsigned c = 0; c < MATRIX_COLS; c++) {
            sense_line(wake_direct[r][c]);
        }
    }
    nrf_core->busy_wait_us(WAKE_SETTLE_US);
    nrf_matrix_wake_key_down = false;
    for (unsigned r = 0; r < MATRIX_ROWS; r++) {
        for (unsigned c = 0; c < MATRIX_COLS; c++) {
            nrf_matrix_wake_key_down |= arm_change(wake_direct[r][c]);
        }
    }
    encoders_arm();
    return true;
}

__attribute__((weak)) void nrf_matrix_wake_finish(void) {
    for (unsigned r = 0; r < MATRIX_ROWS; r++) {
        for (unsigned c = 0; c < MATRIX_COLS; c++) {
            disarm(wake_direct[r][c]);
        }
    }
    encoders_disarm();
}

#elif defined(MATRIX_ROW_PINS) && defined(MATRIX_COL_PINS) && defined(DIODE_DIRECTION) && !defined(SPLIT_KEYBOARD)

static const pin_t wake_rows[] = MATRIX_ROW_PINS;
static const pin_t wake_cols[] = MATRIX_COL_PINS;

#    if DIODE_DIRECTION == COL2ROW
/* Rows are driven, columns are read */
#        define DRIVEN wake_rows
#        define SENSED wake_cols
#    else
/* Columns are driven, rows are read */
#        define DRIVEN wake_cols
#        define SENSED wake_rows
#    endif

__attribute__((weak)) bool nrf_matrix_wake_prepare(void) {
    for (unsigned i = 0; i < ARRAY_SIZE(DRIVEN); i++) {
        select_line(DRIVEN[i]);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(SENSED); i++) {
        sense_line(SENSED[i]);
    }
    nrf_core->busy_wait_us(WAKE_SETTLE_US);
    nrf_matrix_wake_key_down = false;
    for (unsigned i = 0; i < ARRAY_SIZE(SENSED); i++) {
        nrf_matrix_wake_key_down |= arm_change(SENSED[i]);
    }
    encoders_arm();
    return true;
}

__attribute__((weak)) void nrf_matrix_wake_finish(void) {
    for (unsigned i = 0; i < ARRAY_SIZE(SENSED); i++) {
        disarm(SENSED[i]);
    }
    for (unsigned i = 0; i < ARRAY_SIZE(DRIVEN); i++) {
        unselect_line(DRIVEN[i]);
    }
    encoders_disarm();
}

#else

/* Custom matrix: the keyboard must provide its own implementation to allow
 * idle and System OFF. */
__attribute__((weak)) bool nrf_matrix_wake_prepare(void) {
    return false;
}

__attribute__((weak)) void nrf_matrix_wake_finish(void) {}

#endif
