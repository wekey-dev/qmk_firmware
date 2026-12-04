// Copyright 2026 WeKey
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"
#include "nrf_core.h"

/* The connection LEDs are driven by the platform (NRF_INDICATOR_* in
 * config.h, platforms/nrf/nrf_indicator.c). */

void keyboard_pre_init_kb(void) {
    /* Underglow not enabled yet: keep its power switched off */
    gpio_write_pin_low(WE67LITE_RGB_POWER_PIN);
    gpio_set_pin_output(WE67LITE_RGB_POWER_PIN);

    keyboard_pre_init_user();
}

/* System OFF keeps output levels: switch the underglow power off first (the
 * platform switches the connection and Caps Lock LEDs off). */
void nrf_power_off_kb(void) {
    gpio_write_pin_low(WE67LITE_RGB_POWER_PIN);
    nrf_power_off_user();
}
