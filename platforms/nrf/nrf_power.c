// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Power management for the QMK app on the nRF Core.
//
//   active  : USB -> scan at a fixed rate, every NRF_SCAN_INTERVAL_USB_MS
//             dongle (2.4 GHz, 1 ms connection interval) -> fixed rate,
//                    every NRF_SCAN_INTERVAL_DONGLE_MS
//             BLE -> scan right before each connection event
//                    (NRF_CORE_EVT_SCAN_SYNC) and, in between, at least every
//                    NRF_SCAN_FAST_BLE_MS (0: only before events); at a fixed
//                    rate of NRF_SCAN_INTERVAL_BLE_MS if the core cannot sync
//             The fixed rate uses absolute deadlines, so the period does not
//             grow with the time spent scanning.
//   idle    : no key held and no matrix activity for NRF_IDLE_TIMEOUT_MS
//             (keys held: NRF_IDLE_HELD_TIMEOUT_MS)
//             -> matrix is put in "any key pulls a wake pin" mode and the
//                thread blocks in nrf_core->wait_event() (CPU sleeps)
//   off     : no input for NRF_POWER_OFF_TIMEOUT_MS on battery (never on USB
//             power), or nrf_power_off_request() / the core's "nrf off"
//             (NRF_CORE_REQ_POWER_OFF, also on USB power) once every key
//             is released -> System OFF; a key press resets the chip (the
//             core and QMK boot again)
//   LEDs    : RGB / LED Matrix off after NRF_LED_TIMEOUT_BATTERY_MS without
//             input on battery, after RGB_MATRIX_TIMEOUT / LED_MATRIX_TIMEOUT
//             on USB power (led_timeout_task); switched off through the
//             suspend state, so the keyboard may idle while they are off
//
// The matrix wake pins (nrf_matrix_wake_prepare / _finish) are in nrf_wake.c.

#include <stdint.h>
#include <stdbool.h>
#include "quantum.h"
#include "matrix.h"
#include "keyboard.h"
#include "nrf_platform.h"
#ifdef NRF_USB_HOST_MATRIX
#    include "nrf_usb_host.h"
#endif

/* ---- Policy hooks ----------------------------------------------------------- */

__attribute__((weak)) bool nrf_idle_allowed_user(void) {
    return true;
}

/* Idle (no scanning, wait for a key) is not allowed while something needs
 * the main loop to keep running: lit LED animations, backlight breathing,
 * audio playing, a pointing device.
 * LEDs that are off or suspended (RGB_MATRIX_TIMEOUT, host asleep) do not
 * prevent it. Keyboards / keymaps can refine this with the _kb/_user hooks. */
__attribute__((weak)) bool nrf_idle_allowed_kb(void) {
#if defined(POINTING_DEVICE_ENABLE)
    return false;
#endif
#if defined(RGB_MATRIX_ENABLE)
    if (rgb_matrix_is_enabled() && !rgb_matrix_get_suspend_state()) {
        return false;
    }
#endif
#if defined(LED_MATRIX_ENABLE)
    if (led_matrix_is_enabled() && !led_matrix_get_suspend_state()) {
        return false;
    }
#endif
#if defined(RGBLIGHT_ENABLE)
    if (rgblight_is_enabled()) {
        return false;
    }
#endif
#if defined(AUDIO_ENABLE)
    if (nrf_audio_playing()) {
        return false;
    }
#endif
#if defined(BACKLIGHT_ENABLE) && defined(BACKLIGHT_BREATHING)
    /* A steady backlight is held by PWM hardware; breathing needs the loop */
    if (is_backlight_enabled() && is_breathing()) {
        return false;
    }
#endif
    return nrf_idle_allowed_user();
}

__attribute__((weak)) void nrf_power_off_user(void) {}

__attribute__((weak)) void nrf_power_off_kb(void) {
    nrf_power_off_user();
}

/* ---- Key latency trace ----------------------------------------------------------- */

/* After each scan, tell the core which keys started or finished debouncing
 * (nrf_core->key_trace), so the debug console can time a key from the scan
 * that saw it to the host ("nrf lat"). Only when something changed: a few
 * compares per scan otherwise. Uses QMK's matrix (matrix_common.c); a
 * custom matrix without raw_matrix / matrix, or a split keyboard, is not
 * traced; nor are the rows of the USB host port, which have no raw state. */
#ifdef NRF_USB_HOST_MATRIX
#    define KEY_TRACE_ROWS NRF_USB_HOST_ROW
#else
#    define KEY_TRACE_ROWS MATRIX_ROWS
#endif
extern matrix_row_t raw_matrix[] __attribute__((weak));
extern matrix_row_t matrix[] __attribute__((weak));

static void key_trace_report(uint8_t row, matrix_row_t bits, uint32_t event, matrix_row_t pressed) {
    for (uint8_t col = 0; bits != 0; col++, bits >>= 1) {
        if (bits & 1) {
            uint32_t key = NRF_CORE_KEY(row, col);
            if ((pressed >> col) & 1) {
                key |= NRF_CORE_KEY_PRESSED;
            }
            nrf_core->key_trace(event, key);
        }
    }
}

static void key_trace_scan(void) {
#if !defined(SPLIT_KEYBOARD)
    static matrix_row_t prev_pending[KEY_TRACE_ROWS], prev_matrix[KEY_TRACE_ROWS];

    if (raw_matrix == NULL || matrix == NULL) {
        return;
    }
    for (uint8_t r = 0; r < KEY_TRACE_ROWS; r++) {
        matrix_row_t pending = raw_matrix[r] ^ matrix[r]; /* still debouncing */
        matrix_row_t done    = matrix[r] ^ prev_matrix[r]; /* debounced this scan */
        if (pending == prev_pending[r] && done == 0) {
            continue;
        }
        key_trace_report(r, done, NRF_CORE_KEY_DONE, matrix[r]);
        key_trace_report(r, prev_pending[r] & ~pending & ~done, NRF_CORE_KEY_CANCEL, 0);
        key_trace_report(r, pending & ~prev_pending[r], NRF_CORE_KEY_SEEN, 0);
        prev_pending[r] = pending;
        prev_matrix[r]  = matrix[r];
    }
#endif
}

/* ---- Main loop hook ---------------------------------------------------------------- */

static bool any_key_held(void) {
    for (uint8_t r = 0; r < MATRIX_ROWS; r++) {
        if (matrix_get_row(r) != 0) {
            return true;
        }
    }
    return false;
}

/* A key is in debounce: raw and debounced matrix differ (both as for the key
 * latency trace: false for a custom matrix without them). */
static bool debounce_pending(void) {
#if !defined(SPLIT_KEYBOARD)
    if (raw_matrix == NULL || matrix == NULL) {
        return false;
    }
    for (uint8_t r = 0; r < KEY_TRACE_ROWS; r++) {
        if (raw_matrix[r] != matrix[r]) {
            return true;
        }
    }
#endif
    return false;
}

static void ble_sync_set(bool on);

static void power_off(void) {
    static bool impossible = false;
    if (impossible) {
        return;
    }
    ble_sync_set(false);
    /* LEDs, displays, backlight off, as when the host sleeps */
    suspend_power_down_quantum();
    nrf_indicator_off();
    nrf_power_off_kb();
    clear_keyboard(); /* release everything on the host before going away */
    nrf_core->eeprom_flush();
    if (!nrf_matrix_wake_prepare()) {
        impossible = true; /* cannot wake up again: stay on */
        return;
    }
    nrf_core->power_off();
}

/* ---- Scan pacing ----------------------------------------------------------------- */

static uint32_t next_scan_ms;   /* deadline of the next fixed-rate scan */
static bool     pin_woke;       /* idle ended by a wake pin, see nrf_power_task */
static uint32_t pin_wake_ms;    /* when that happened */
static bool     sync_on;        /* core is posting NRF_CORE_EVT_SCAN_SYNC */
static bool     sync_supported = NRF_SCAN_SYNC_ENABLE;

static void ble_sync_set(bool on) {
    if (on == sync_on) {
        return;
    }
    int32_t err = nrf_core->command(NRF_CORE_CMD_SCAN_SYNC, on ? 1 : 0);
    if (on && err != NRF_CORE_OK) {
        sync_supported = false; /* controller cannot sync: timed scanning */
        return;
    }
    sync_on = on;
}

/* Fixed rate: wake on absolute deadlines spaced `interval` apart. */
static void pace_fixed(uint32_t interval) {
    uint32_t now = nrf_core->uptime_ms();

    next_scan_ms += interval;
    int32_t ahead = (int32_t)(next_scan_ms - now);

    if (ahead > (int32_t)interval || ahead <= -(int32_t)interval) {
        /* first scan after idle / sync / a long stall: restart the grid */
        next_scan_ms = now + interval;
    } else if (ahead <= 0) {
        return; /* slightly late: scan again right away */
    }
    nrf_core->sleep_until_ms(next_scan_ms);
}

/* Longest wait for the connection event notice while synced */
#if NRF_SCAN_FAST_BLE_MS > 0 && NRF_SCAN_FAST_BLE_MS < NRF_SCAN_SYNC_TIMEOUT_MS
#    define SCAN_SYNC_WAIT_MS NRF_SCAN_FAST_BLE_MS
#else
#    define SCAN_SYNC_WAIT_MS NRF_SCAN_SYNC_TIMEOUT_MS
#endif

/* Wait for the next scan slot while keys are active. */
static void pace_scan(void) {
    uint32_t state = nrf_core->conn_state();
    bool     ble   = !(state & NRF_CORE_CONN_OUTPUT_USB);

    if (ble && (state & NRF_CORE_CONN_DONGLE)) {
        /* The dongle polls every 1 ms: no sync needed (nor useful) */
        ble_sync_set(false);
        pace_fixed(NRF_SCAN_INTERVAL_DONGLE_MS);
        return;
    }
    if (ble && sync_supported && (state & NRF_CORE_CONN_WIRELESS_SECURED)) {
        ble_sync_set(true);
        if (sync_on) {
            /* Returns at the connection event notice (the scan whose report
             * leaves at that event) or, with fast scanning, after
             * NRF_SCAN_FAST_BLE_MS for a scan in between; other events (LEDs,
             * connection changes) just cause an extra scan. */
            nrf_core->wait_event(SCAN_SYNC_WAIT_MS);
            next_scan_ms = nrf_core->uptime_ms();
            return;
        }
    }

    ble_sync_set(false);
    pace_fixed(ble ? NRF_SCAN_INTERVAL_BLE_MS : NRF_SCAN_INTERVAL_USB_MS);
}

/* ---- LED timeout by power source --------------------------------------------- */

/* QMK's own RGB_MATRIX_TIMEOUT only renders the LEDs black: suspend_state
 * stays false, so nrf_idle_allowed_kb() saw lit LEDs and the keyboard kept
 * scanning until System OFF. Here the timeout goes through the suspend
 * state (RGB_MATRIX_SLEEP), with a shorter one on battery. A suspend set by
 * the computer sleeping (suspend_power_down) is left alone: only a suspend
 * set here is lifted here, and not while the host is asleep. */
#if (defined(RGB_MATRIX_ENABLE) && defined(RGB_MATRIX_SLEEP)) || (defined(LED_MATRIX_ENABLE) && defined(LED_MATRIX_SLEEP))
#    define NRF_LED_TIMEOUT 1

#    if defined(RGB_MATRIX_ENABLE) && defined(RGB_MATRIX_TIMEOUT)
#        define NRF_LED_TIMEOUT_USB_MS RGB_MATRIX_TIMEOUT
#    elif defined(LED_MATRIX_ENABLE) && defined(LED_MATRIX_TIMEOUT)
#        define NRF_LED_TIMEOUT_USB_MS LED_MATRIX_TIMEOUT
#    else
#        define NRF_LED_TIMEOUT_USB_MS 0
#    endif

static bool leds_off_here; /* the suspend below was set by led_timeout_task */

static uint32_t led_timeout_ms(void) {
    uint32_t usb = (uint32_t)NRF_LED_TIMEOUT_USB_MS;
    uint32_t bat = (uint32_t)NRF_LED_TIMEOUT_BATTERY_MS;

    if (nrf_core->conn_state() & NRF_CORE_CONN_USB_POWERED) {
        return usb;
    }
    if (bat == 0 || (usb != 0 && usb < bat)) {
        return usb;
    }
    return bat;
}

static bool leds_suspended(void) {
#    if defined(RGB_MATRIX_ENABLE) && defined(RGB_MATRIX_SLEEP)
    return rgb_matrix_get_suspend_state();
#    else
    return led_matrix_get_suspend_state();
#    endif
}

static void leds_suspend(bool on) {
#    if defined(RGB_MATRIX_ENABLE) && defined(RGB_MATRIX_SLEEP)
    rgb_matrix_set_suspend_state(on);
#    endif
#    if defined(LED_MATRIX_ENABLE) && defined(LED_MATRIX_SLEEP)
    led_matrix_set_suspend_state(on);
#    endif
}

static void led_timeout_task(void) {
    uint32_t t       = led_timeout_ms();
    bool     timeout = t != 0 && last_input_activity_elapsed() > t;

    if (timeout) {
        /* again if something else lifted it (the computer waking up) */
        if (!leds_suspended()) {
            leds_suspend(true);
            leds_off_here = true;
        }
    } else if (leds_off_here) {
        leds_off_here = false;
        if (!(nrf_core->conn_state() & NRF_CORE_CONN_HOST_ASLEEP)) {
            leds_suspend(false);
        }
    }
}
#else
static inline void led_timeout_task(void) {}
#endif

static bool off_requested; /* nrf_power_off_request() / "nrf off" */

void nrf_power_off_request(void) {
    off_requested = true;
}

/* System OFF after NRF_POWER_OFF_TIMEOUT_MS without input, on battery; or
 * when asked, as soon as every key is released (the wake pins are armed on
 * a change: a key held while going off would wake the keyboard when let go) */
static void power_off_check(void) {
    if (!off_requested && (nrf_core->requests() & NRF_CORE_REQ_POWER_OFF)) {
        off_requested = true;
    }
    if (off_requested) {
        if (!any_key_held()) {
            off_requested = false; /* power_off() returns only if it cannot */
            power_off();
        }
        return;
    }
#if NRF_POWER_OFF_TIMEOUT_MS > 0
    /* Before the idle checks: lit LEDs or a pointing device keep the
     * keyboard from idling, but must not keep it on until the battery is
     * flat (power_off() switches the LEDs off first). Not on USB power:
     * System OFF would drop the keyboard from the host (and plugged-in VBUS
     * cannot wake the chip, only a VBUS change can). */
    if (last_input_activity_elapsed() >= NRF_POWER_OFF_TIMEOUT_MS && !(nrf_core->conn_state() & NRF_CORE_CONN_USB_POWERED)) {
        power_off();
    }
#endif
}

/* Called every ~17 ms while the host sleeps (nrf_protocol.c): no scan sync
 * (the CPU would wake for every connection event), and a keyboard on battery
 * typing to a sleeping computer through the dongle still powers off after
 * NRF_POWER_OFF_TIMEOUT_MS (the computer may sleep all night) */
void nrf_power_host_asleep_task(void) {
    ble_sync_set(false);
    power_off_check();
}

void nrf_power_task(void) {
    key_trace_scan(); /* the scan that just ran */
    led_timeout_task();
    power_off_check();

    if (!nrf_idle_allowed_kb()) {
        pace_scan();
        return;
    }
    /* A held key keeps scanning (tap-hold, combos... need it), but not
     * forever: after NRF_IDLE_HELD_TIMEOUT_MS without any matrix change it
     * is treated as held or stuck and the keyboard may idle; its line then
     * wakes on release (arm_change). */
    if (any_key_held()) {
#if NRF_IDLE_HELD_TIMEOUT_MS > 0
        if (last_matrix_activity_elapsed() < NRF_IDLE_HELD_TIMEOUT_MS) {
            pace_scan();
            return;
        }
#else
        pace_scan();
        return;
#endif
    }

#if NRF_IDLE_TIMEOUT_MS > 0
    /* Woken by a key (or encoder) line: the change is still in debounce, so
     * the matrix has not changed for QMK yet (last_matrix_activity counts
     * debounced changes only). Idling again right away would stop scanning
     * mid-debounce and turn one press into several, or lose it: keep
     * scanning for a full idle timeout first. */
    if (pin_woke) {
        if (nrf_core->uptime_ms() - pin_wake_ms < NRF_IDLE_TIMEOUT_MS) {
            pace_scan();
            return;
        }
        pin_woke = false;
    }

    /* Not in the middle of a debounce either (a key pressed in the last
     * milliseconds before the timeout): its line is already low, so it would
     * be armed to wake on release, and the press would be lost. */
    if (last_matrix_activity_elapsed() >= NRF_IDLE_TIMEOUT_MS && !debounce_pending()) {
        /* No connection event wake-ups while idle, and drop events left over
         * from the active phase (the scans since handled them), so that
         * wait_event() does not return immediately. */
        ble_sync_set(false);
        if (nrf_core->wait_event(0) & NRF_CORE_EVT_USB_HOST) {
            return; /* perhaps after the scan: it would wait in its queue */
        }
        if (nrf_matrix_wake_prepare()) {
            if (nrf_matrix_wake_key_down && !any_key_held()) {
                /* pressed after the last scan: scan it instead */
                nrf_matrix_wake_finish();
                pace_scan();
                return;
            }
            uint32_t ev = nrf_core->wait_event(NRF_IDLE_WAKE_INTERVAL_MS);
            nrf_matrix_wake_finish();
            if (ev & NRF_CORE_EVT_GPIO_WAKE) {
                pin_woke    = true;
                pin_wake_ms = nrf_core->uptime_ms();
            }
            return;
        }
    }
#endif

    pace_scan();
}
