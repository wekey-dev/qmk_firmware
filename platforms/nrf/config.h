// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

/* EEPROM emulated by the core (CONFIG_NRF_CORE_EEPROM_SIZE, 4 KB by
 * default). Must not exceed what the core provides; checked at start-up. */
#ifndef EEPROM_SIZE
#    define EEPROM_SIZE 4096
#endif

/* Busy-wait after each matrix line is unselected, for the other lines to
 * rise back (QMK's default is 30 us). The nRF52 pull-ups (~13 kOhm) charge
 * a matrix line in a few us; at 30 us the wait was most of every scan
 * (we6k: 60 us of 72). 5 us tested on we6k without ghost keys; a matrix
 * with long wires or extra capacitance can set more in its config.h. */
#ifndef MATRIX_IO_DELAY
#    define MATRIX_IO_DELAY 5
#endif

#ifndef SERIAL_NUMBER_USE_HARDWARE_ID
#    define SERIAL_NUMBER_USE_HARDWARE_ID TRUE
#endif

/* ---- Power management (nrf_power.c) ----------------------------------- */

/* Matrix scan period while keys are active and reports go to USB (ms). */
#ifndef NRF_SCAN_INTERVAL_USB_MS
#    define NRF_SCAN_INTERVAL_USB_MS 1
#endif

/* Matrix scan period while keys are active and reports go to BLE (ms). The BLE
 * connection interval is 7.5-15 ms, so scanning faster than this only costs
 * battery (each scan also busy-waits MATRIX_IO_DELAY per row/column). Adds at
 * most this much latency on top of debouncing. */
#ifndef NRF_SCAN_INTERVAL_BLE_MS
#    define NRF_SCAN_INTERVAL_BLE_MS 3
#endif

/* Matrix scan period while keys are active and reports go to the 2.4 GHz
 * dongle (ms). Its connection interval is 1 ms (LLPM), so a report leaves at
 * most 1 ms after it is queued: scan as fast as over USB. */
#ifndef NRF_SCAN_INTERVAL_DONGLE_MS
#    define NRF_SCAN_INTERVAL_DONGLE_MS 1
#endif

/* Over BLE, scan once right before each connection event instead of every
 * NRF_SCAN_INTERVAL_BLE_MS (falls back to timed scanning when the core
 * cannot sync): lowest and steadiest latency, fewest wake-ups. */
#ifndef NRF_SCAN_SYNC_ENABLE
#    define NRF_SCAN_SYNC_ENABLE 1
#endif

/* While synced, scan anyway if no connection event notice arrived for this
 * long (ms), e.g. while the connection parameters change. */
#ifndef NRF_SCAN_SYNC_TIMEOUT_MS
#    define NRF_SCAN_SYNC_TIMEOUT_MS 16
#endif

/* While synced over BLE and not idle, also scan at least this often between
 * connection events (ms; 0 = only right before each event). Reports still
 * leave at the next event, but the matrix is sampled densely: a key is seen
 * within this long instead of up to one connection interval (15 ms), short
 * taps (held for less than an interval) are not lost, and keys pressed a few
 * ms apart keep their order. Costs wake-ups while typing (333 per second at
 * 3 ms instead of ~67); none while idle, where a key interrupt wakes the
 * keyboard. */
#ifndef NRF_SCAN_FAST_BLE_MS
#    define NRF_SCAN_FAST_BLE_MS NRF_SCAN_INTERVAL_BLE_MS
#endif

/* Stack of the QMK thread, in the app's own RAM (bytes, multiple of 8, at
 * least 1024; a 128-byte overflow guard comes on top). we6k with RGB Matrix,
 * VIA and an encoder uses ~0.6 KB; raise it for deep call chains (Quantum
 * Painter, large OLED renders). An overflow faults and counts as a QMK crash
 * (the core's safe mode after repeated ones). */
#ifndef NRF_QMK_STACK_SIZE
#    define NRF_QMK_STACK_SIZE 4096
#endif

/* After this long without matrix activity (and no key held), stop scanning and
 * wait for a key press interrupt instead (ms). 0 disables. */
#ifndef NRF_IDLE_TIMEOUT_MS
#    define NRF_IDLE_TIMEOUT_MS 500
#endif

/* With keys held (or a stuck key) and no matrix change for this long, idle
 * anyway (ms): the held lines then wake on release. Long enough for
 * tap-hold / combos to have decided. 0 = keep scanning while any key is held. */
#ifndef NRF_IDLE_HELD_TIMEOUT_MS
#    define NRF_IDLE_HELD_TIMEOUT_MS 10000
#endif

/* While idle, wake up at least this often to run QMK housekeeping (ms). */
#ifndef NRF_IDLE_WAKE_INTERVAL_MS
#    define NRF_IDLE_WAKE_INTERVAL_MS 1000
#endif

/* After this long without any input, on battery (not while USB powers the
 * keyboard), enter System OFF; a key press reboots the keyboard (ms).
 * 0 disables. Default: 10 minutes. */
#ifndef NRF_POWER_OFF_TIMEOUT_MS
#    define NRF_POWER_OFF_TIMEOUT_MS (10UL * 60UL * 1000UL)
#endif

/* RGB Matrix / LED Matrix off after this long without input while on
 * battery (ms); on USB power the keyboard's RGB_MATRIX_TIMEOUT /
 * LED_MATRIX_TIMEOUT (keyboard.json rgb_matrix.timeout) applies, the
 * shorter of the two on battery. 0 = the keyboard's timeout on battery too.
 * Needs rgb_matrix.sleep / led_matrix.sleep (RGB_MATRIX_SLEEP): the LEDs are
 * switched off through the suspend state, which also lets the keyboard idle
 * (stop scanning) while they are off. Default: 2 minutes. */
#ifndef NRF_LED_TIMEOUT_BATTERY_MS
#    define NRF_LED_TIMEOUT_BATTERY_MS (2UL * 60UL * 1000UL)
#endif
