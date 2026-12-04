// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Connection indicator LEDs, set up in the keyboard's config.h:
//
//   NRF_INDICATOR_BLE1_PIN .. NRF_INDICATOR_BLE5_PIN
//                             LED of BLE profile 1..5 (no gaps: BLE3 needs
//                             BLE2). A profile without a LED shows nothing.
//   NRF_INDICATOR_USB_PIN     LED for the USB output
//   NRF_INDICATOR_DONGLE_PIN  LED for the dongle (without it every BLE LED
//                             lights together)
//   Any one of these pins turns the LEDs on (nrf_platform.h): a keyboard may
//   have only USB, only the dongle, BLE profiles, or any mix.
//   NRF_INDICATOR_ACTIVE_LOW  low = on (common anode); default high = on
//   NRF_INDICATOR_TIMEOUT_MS  how long the LEDs stay on after the output, the
//                             profile or the connection changed, and at
//                             start-up (default 3000; 0 = always on)
//
// While the keyboard idles the main loop runs about once a second, so the
// LEDs may stay on up to a second longer. They keep their state while the
// host sleeps, and go off before System OFF (nrf_indicator_off), together
// with the Caps Lock LED of keyboard.json (indicators.caps_lock).
#include "quantum.h"
#include "nrf_core.h"
#include "nrf_platform.h"

#ifdef NRF_INDICATOR_ENABLED

#    ifndef NRF_INDICATOR_TIMEOUT_MS
#        define NRF_INDICATOR_TIMEOUT_MS 3000
#    endif
#    ifdef NRF_INDICATOR_ACTIVE_LOW
#        define IND_ON  0
#    else
#        define IND_ON  1
#    endif

#    if defined(NRF_INDICATOR_BLE5_PIN) && !defined(NRF_INDICATOR_BLE4_PIN) || defined(NRF_INDICATOR_BLE4_PIN) && !defined(NRF_INDICATOR_BLE3_PIN) || defined(NRF_INDICATOR_BLE3_PIN) && !defined(NRF_INDICATOR_BLE2_PIN) || defined(NRF_INDICATOR_BLE2_PIN) && !defined(NRF_INDICATOR_BLE1_PIN)
#        error "NRF_INDICATOR_BLEn_PIN: no gaps (BLE2 needs BLE1, BLE3 needs BLE2, ...)"
#    endif

/* BLE LEDs first (index = profile), then USB, then dongle; at least one */
static const pin_t leds[] = {
#    ifdef NRF_INDICATOR_BLE1_PIN
    NRF_INDICATOR_BLE1_PIN,
#    endif
#    ifdef NRF_INDICATOR_BLE2_PIN
    NRF_INDICATOR_BLE2_PIN,
#    endif
#    ifdef NRF_INDICATOR_BLE3_PIN
    NRF_INDICATOR_BLE3_PIN,
#    endif
#    ifdef NRF_INDICATOR_BLE4_PIN
    NRF_INDICATOR_BLE4_PIN,
#    endif
#    ifdef NRF_INDICATOR_BLE5_PIN
    NRF_INDICATOR_BLE5_PIN,
#    endif
#    ifdef NRF_INDICATOR_USB_PIN
    NRF_INDICATOR_USB_PIN,
#    endif
#    ifdef NRF_INDICATOR_DONGLE_PIN
    NRF_INDICATOR_DONGLE_PIN,
#    endif
};

#    if defined(NRF_INDICATOR_USB_PIN) && defined(NRF_INDICATOR_DONGLE_PIN)
#        define BLE_LEDS (ARRAY_SIZE(leds) - 2)
#    elif defined(NRF_INDICATOR_USB_PIN) || defined(NRF_INDICATOR_DONGLE_PIN)
#        define BLE_LEDS (ARRAY_SIZE(leds) - 1)
#    else
#        define BLE_LEDS ARRAY_SIZE(leds)
#    endif
#    define BLE_BITS ((1u << BLE_LEDS) - 1) /* 0 without BLE LEDs */
#    ifdef NRF_INDICATOR_USB_PIN
#        define USB_BIT (1u << BLE_LEDS)
#    endif
#    ifdef NRF_INDICATOR_DONGLE_PIN
#        define DONGLE_BIT (1u << (ARRAY_SIZE(leds) - 1))
#    endif

#    define CONN_BITS (NRF_CORE_CONN_PROFILE_MASK | NRF_CORE_CONN_OUTPUT_USB | NRF_CORE_CONN_DONGLE | NRF_CORE_CONN_WIRELESS_SECURED)

static uint32_t lit = UINT32_MAX; /* LEDs on now (bit = index in leds[]) */

static void leds_write(uint32_t on) {
    if (on == lit) {
        return;
    }
    lit = on;
    for (uint8_t i = 0; i < ARRAY_SIZE(leds); i++) {
        gpio_write_pin(leds[i], (on & (1u << i)) ? IND_ON : !IND_ON);
    }
}

/* The LEDs for a connection state */
static uint32_t leds_for(uint32_t state) {
    if (state & NRF_CORE_CONN_OUTPUT_USB) {
#    ifdef USB_BIT
        return USB_BIT;
#    else
        return 0;
#    endif
    }
    if (state & NRF_CORE_CONN_DONGLE) {
#    ifdef DONGLE_BIT
        return DONGLE_BIT;
#    else
        return BLE_BITS;
#    endif
    }
    uint32_t profile = (state & NRF_CORE_CONN_PROFILE_MASK) >> NRF_CORE_CONN_PROFILE_SHIFT;
    return (1u << profile) & BLE_BITS; /* profile < 16 */
}

void nrf_indicator_init(void) {
    /* Off before they become outputs: no flash at start-up */
    for (uint8_t i = 0; i < ARRAY_SIZE(leds); i++) {
        gpio_write_pin(leds[i], !IND_ON);
        gpio_set_pin_output(leds[i]);
    }
    lit = 0;
}

void nrf_indicator_task(void) {
    static uint32_t last_state = UINT32_MAX;
    static uint32_t shown_at;

    uint32_t state = nrf_core->conn_state() & CONN_BITS;
    uint32_t now   = nrf_core->uptime_ms();

    if (state != last_state) {
        last_state = state;
        shown_at   = now;
    }
    bool show = NRF_INDICATOR_TIMEOUT_MS == 0 || now - shown_at < NRF_INDICATOR_TIMEOUT_MS;
    leds_write(show ? leds_for(state) : 0);
}

#endif

#if defined(NRF_INDICATOR_ENABLED) || defined(LED_CAPS_LOCK_PIN)
/* QMK's suspend already switches Caps Lock off (led_suspend), unless the
 * keymap's led_update_user() keeps it: System OFF would hold it on */
void nrf_indicator_off(void) {
#    ifdef NRF_INDICATOR_ENABLED
    leds_write(0);
#    endif
#    ifdef LED_CAPS_LOCK_PIN
#        ifndef LED_PIN_ON_STATE
#            define LED_PIN_ON_STATE 1
#        endif
    gpio_write_pin(LED_CAPS_LOCK_PIN, !LED_PIN_ON_STATE);
#    endif
}
#endif
