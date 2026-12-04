// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The part of QMK that nrf_power.c and the debounce code need, for the test
// on the computer (../idle_test.c). One row of two keys, columns driven.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t  matrix_row_t;
typedef uint32_t pin_t;
typedef uint32_t fast_timer_t;

#define MATRIX_ROWS 1
#define MATRIX_COLS 2
#define MATRIX_ROWS_PER_HAND MATRIX_ROWS
#define MATRIX_ROW_SHIFTER ((matrix_row_t)1)
#define COL2ROW 0
#define ROW2COL 1
#define DIODE_DIRECTION ROW2COL
#define MATRIX_ROW_PINS {10}
#define MATRIX_COL_PINS {1, 2}
#define NO_PIN ((pin_t)~0)
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define TIMER_DIFF_FAST(a, b) ((a) - (b))
#ifndef DEBOUNCE
#    define DEBOUNCE 5
#endif

#define gpio_set_pin_input_high(p) ((void)(p))
#define gpio_set_pin_output(p) ((void)(p))
#define gpio_write_pin_low(p) ((void)(p))
#define gpio_write_pin_high(p) ((void)(p))
int gpio_read_pin(pin_t pin);

fast_timer_t timer_read_fast(void);
matrix_row_t matrix_get_row(uint8_t row);
uint32_t     last_matrix_activity_elapsed(void);
uint32_t     last_input_activity_elapsed(void);
void         suspend_power_down_quantum(void);
void         clear_keyboard(void);
void         debounce_init(void);
bool         debounce(matrix_row_t raw[], matrix_row_t cooked[], bool changed);
