// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The nRF Core for keyboards and keymaps: connections and output, battery,
// power, and the hooks a keyboard may override. Include it from a keyboard's
// or keymap's .c file. (Platform internals: nrf_platform.h.)
//
// `nrf_core` points at the API table the core passed to nrf_app_entry(). It is
// valid for the whole life of the app (set before any constructor or main()).
// The functions below wrap it; nrf_core->... is the raw API (nrf_core_api.h).
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "nrf_core_api.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const struct nrf_core_api *nrf_core;

/* ---- Connections and output -------------------------------------------------
 * QMK's connection keycodes (BT_PRF1, BT_UNPR, OU_BT, ...) already call these
 * (nrf_keycodes.c); use them directly for anything else, e.g. in
 * process_record_user():
 *     case MY_UNPAIR_ALL: if (record->event.pressed) nrf_core_unpair_profiles(); return false;
 */

/* NRF_CORE_CONN_* bits; raw command (NRF_CORE_CMD_*) */
static inline uint32_t nrf_core_conn_state(void) {
    return nrf_core->conn_state();
}
static inline int32_t nrf_core_command(uint32_t cmd, uint32_t arg) {
    return nrf_core->command(cmd, arg);
}

/* Output. Automatic mode: pick USB (set up by a computer) > the wireless
 * link (the target that connected last; OU_AUTO itself calls the dongle
 * first) now, then follow the cable (a charger changes nothing). The others
 * switch at once and leave automatic mode until nrf_core_output_auto(): USB
 * (the wireless link leaves after 5 s), the wireless link (dongle or BLE
 * profile, as last picked), the dongle, next / previous in
 * USB -> dongle -> BLE. Kept across restarts and sleep. */
static inline int32_t nrf_core_output_auto(void) {
    return nrf_core->command(NRF_CORE_CMD_OUTPUT_AUTO, 0);
}
static inline int32_t nrf_core_output_usb(void) {
    return nrf_core->command(NRF_CORE_CMD_OUTPUT_USB, 0);
}
static inline int32_t nrf_core_output_wireless(void) {
    return nrf_core->command(NRF_CORE_CMD_OUTPUT_WIRELESS, 0);
}
/* The 2.4 GHz USB dongle (pairs with one if there is no dongle bond;
 * nrf_core_unpair_current() then forgets it). A BLE profile goes back to
 * the BLE hosts. */
static inline int32_t nrf_core_output_dongle(void) {
    return nrf_core->command(NRF_CORE_CMD_OUTPUT_DONGLE, 0);
}
static inline int32_t nrf_core_output_next(void) {
    return nrf_core->command(NRF_CORE_CMD_OUTPUT_NEXT, 0);
}
static inline int32_t nrf_core_output_prev(void) {
    return nrf_core->command(NRF_CORE_CMD_OUTPUT_PREV, 0);
}
static inline bool nrf_core_output_is_auto(void) {
    return (nrf_core->conn_state() & NRF_CORE_CONN_AUTO) != 0;
}
static inline bool nrf_core_output_is_usb(void) {
    return (nrf_core->conn_state() & NRF_CORE_CONN_OUTPUT_USB) != 0;
}

/* The wireless link: the BLE host of the active profile, or the dongle */
static inline bool nrf_core_wireless_connected(void) { /* connected and encrypted */
    return (nrf_core->conn_state() & NRF_CORE_CONN_WIRELESS_SECURED) != 0;
}
static inline bool nrf_core_wireless_is_dongle(void) { /* also while USB is the output */
    return (nrf_core->conn_state() & NRF_CORE_CONN_DONGLE) != 0;
}

/* BLE profiles (one host each). Selecting one types to it. */
static inline int32_t nrf_core_ble_profile_select(uint8_t profile) {
    return nrf_core->command(NRF_CORE_CMD_BLE_PROFILE_SELECT, profile);
}
static inline int32_t nrf_core_ble_profile_next(void) {
    return nrf_core->command(NRF_CORE_CMD_BLE_PROFILE_NEXT, 0);
}
static inline int32_t nrf_core_ble_profile_prev(void) {
    return nrf_core->command(NRF_CORE_CMD_BLE_PROFILE_PREV, 0);
}
static inline uint8_t nrf_core_ble_profile(void) {
    return (uint8_t)((nrf_core->conn_state() & NRF_CORE_CONN_PROFILE_MASK) >> NRF_CORE_CONN_PROFILE_SHIFT);
}

/* Forget the host of the current BLE profile (or the dongle, while it is the
 * wireless target) and advertise to pair a new one; every BLE profile (the
 * dongle stays) */
static inline int32_t nrf_core_unpair_current(void) {
    return nrf_core->command(NRF_CORE_CMD_UNPAIR_CURRENT, 0);
}
static inline int32_t nrf_core_unpair_profiles(void) {
    return nrf_core->command(NRF_CORE_CMD_UNPAIR_PROFILES, 0);
}

/* ---- Battery and charging ---------------------------------------------------- */

/* 0..100, 0xFF if not measured */
static inline uint8_t nrf_core_battery_level(void) {
    return (uint8_t)nrf_core->battery_level();
}
/* Charger (keyboards declaring NRF_CHARGER_*): NRF_CORE_CHARGE_UNKNOWN,
 * _DISCHARGING (on battery), _CHARGING, _FULL, _DISABLED. Changes are
 * signalled with NRF_CORE_EVT_BATTERY. */
static inline uint32_t nrf_core_charge_state(void) {
    return nrf_core->charge_state();
}
static inline bool nrf_core_charging(void) {
    return nrf_core->charge_state() == NRF_CORE_CHARGE_CHARGING;
}
/* Charging is on by default; switch it off / on again (e.g. from a keycode). */
static inline int32_t nrf_core_charge_enable(bool on) {
    return nrf_core->command(NRF_CORE_CMD_CHARGE_ENABLE, on ? 1 : 0);
}

/* ---- Power (nrf_power.c) ----------------------------------------------------- */

/* Power off now (System OFF, as after NRF_POWER_OFF_TIMEOUT_MS), also on USB
 * power: LEDs off, then off as soon as every key is released (a key still
 * held would wake the keyboard again when it is let go). Any key press wakes
 * it (the core and QMK boot again), as does plugging USB in. The keycode
 * NRF_OFF (nrf_keycodes.h) calls it; call it yourself from a combo or tap
 * dance. The core's console command "nrf off" does the same. */
void nrf_power_off_request(void);

/* ---- Peripherals ------------------------------------------------------------- */

/* I2C writes run in the background (platforms/nrf/drivers/i2c_master.c):
 * wait until every queued one is on the bus, e.g. before timing a delay
 * from a reset command. true when done within timeout_ms. */
bool nrf_i2c_wait(uint16_t timeout_ms);

/* ---- Hooks a keyboard or keymap may override (weak: nrf_power.c, nrf_wake.c) - */

/* Return false to keep scanning continuously (e.g. while an RGB animation runs). */
bool nrf_idle_allowed_kb(void);
bool nrf_idle_allowed_user(void);

/* Called right before System OFF: switch external hardware off (an LED
 * driver's shutdown pin...). A _kb version must call nrf_power_off_user(). */
void nrf_power_off_kb(void);
void nrf_power_off_user(void);

/* Put the matrix in a state where any key press drives a wake pin, and arm the
 * wake pins with nrf_core->gpio_wake_config(). The default implementation
 * handles the standard COL2ROW / ROW2COL / DIRECT_PINS matrix and quadrature
 * encoders. Return false if the matrix cannot wake the MCU (custom matrix):
 * the keyboard then keeps scanning and never enters idle or System OFF. */
bool nrf_matrix_wake_prepare(void);
/* Undo nrf_matrix_wake_prepare() so matrix_scan() works again. */
void nrf_matrix_wake_finish(void);

#ifdef __cplusplus
}
#endif
