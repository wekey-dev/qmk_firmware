// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Connection LEDs (../nrf_indicator.c) on a simulated clock and connection
// state. Built by run.sh three times: three BLE LEDs + USB, active low, no
// dongle LED (as we65i / we67lite); with a dongle LED, active high
// (-DWITH_DONGLE); only USB and dongle LEDs (-DWITH_DONGLE -DNO_BLE).
#include <stdio.h>
#include <string.h>
#include "quantum.h"
#include "nrf_core.h"
#include "nrf_platform.h"

#define BLE1 2
#define BLE2 3
#define BLE3 4
#define USB 5
#define DONGLE 6
#define CAPS 7

static uint32_t now, state;
static int      level[32] = {[0 ... 31] = -1}; /* -1: never written */
static bool     output[32];

static uint32_t core_uptime(void) {
    return now;
}
static uint32_t core_conn_state(void) {
    return state;
}
static int32_t core_gpio_config(uint32_t pin, uint32_t flags) {
    /* off before output: the LED must not flash at start-up */
    if (level[pin] < 0) {
        printf("FAIL: pin %u output before written\n", (unsigned)pin);
    }
    output[pin] = flags & NRF_CORE_GPIO_OUTPUT;
    return 0;
}
static void core_gpio_write(uint32_t pin, uint32_t l) {
    level[pin] = (int)l;
}

static const struct nrf_core_api api = {
    .uptime_ms   = core_uptime,
    .conn_state  = core_conn_state,
    .gpio_config = core_gpio_config,
    .gpio_write  = core_gpio_write,
};
const struct nrf_core_api *nrf_core = &api;

static int failures;

/* What the BLE LEDs show: nothing without them */
#ifdef NO_BLE
#    define B(s) ""
#else
#    define B(s) s
#endif

/* Which LEDs are on, as a string ("1", "U", "D", "123", "" ...) */
static const char *lit(void) {
    static char s[8];
    static const struct {
        int  pin;
        char c;
    } leds[] = {{BLE1, '1'}, {BLE2, '2'}, {BLE3, '3'}, {USB, 'U'}, {DONGLE, 'D'}};
    int n = 0;
    for (unsigned i = 0; i < ARRAY_SIZE(leds); i++) {
        if (level[leds[i].pin] == ON) {
            s[n++] = leds[i].c;
        }
    }
    s[n] = 0;
    return s;
}

static void expect(int line, const char *want) {
    if (strcmp(lit(), want) != 0) {
        printf("FAIL line %d: on \"%s\", expected \"%s\"\n", line, lit(), want);
        failures++;
    }
}
#define EXPECT(want) expect(__LINE__, want)

static void run(uint32_t ms) {
    for (uint32_t end = now + ms; now < end; now += 10) {
        nrf_indicator_task();
    }
}

static uint32_t profile(uint32_t p) {
    return p << NRF_CORE_CONN_PROFILE_SHIFT;
}

int main(void) {
    nrf_indicator_init();
#ifdef NO_BLE
    for (int pin = USB; pin <= DONGLE; pin++) {
#elif defined(WITH_DONGLE)
    for (int pin = BLE1; pin <= DONGLE; pin++) {
#else
    for (int pin = BLE1; pin <= USB; pin++) {
#endif
        if (!output[pin] || level[pin] == ON) {
            printf("FAIL: pin %d not an output, off after init\n", pin);
            failures++;
        }
    }

    /* Start-up: shown for the timeout, then off */
    state = profile(0);
    run(100);
    EXPECT(B("1"));
    run(2800);
    EXPECT(B("1"));
    run(200);
    EXPECT("");

    /* Profile changed: its LED; connected (secured) restarts the timeout */
    state = profile(1);
    run(2000);
    EXPECT(B("2"));
    state |= NRF_CORE_CONN_WIRELESS_SECURED;
    run(2000);
    EXPECT(B("2"));
    run(1100);
    EXPECT("");

    /* A profile without a LED shows nothing */
    state = profile(3);
    run(100);
    EXPECT("");

    /* USB output */
    state = profile(2) | NRF_CORE_CONN_OUTPUT_USB;
    run(100);
    EXPECT("U");

    /* Dongle: its LED, else every BLE LED */
    state = NRF_CORE_CONN_DONGLE;
    run(100);
#ifdef WITH_DONGLE
    EXPECT("D");
#else
    EXPECT(B("123"));
#endif
    run(3000);
    EXPECT("");

    /* Before System OFF: everything off, Caps Lock too */
    state = profile(2);
    run(100);
    EXPECT(B("3"));
    level[CAPS] = LED_PIN_ON_STATE;
    nrf_indicator_off();
    EXPECT("");
    if (level[CAPS] != !LED_PIN_ON_STATE) {
        printf("FAIL: Caps Lock LED still on\n");
        failures++;
    }

#ifdef NO_BLE
    printf("indicator (USB and dongle LEDs only): %s\n", failures ? "FAILED" : "ok");
#else
    printf("indicator%s: %s\n", ON ? " (active high, dongle LED)" : "", failures ? "FAILED" : "ok");
#endif
    return failures != 0;
}
