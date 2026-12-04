// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Internals of the nrf platform, between its own files (nrf_power.c,
// nrf_wake.c, nrf_protocol.c, drivers/). Not for keyboards or keymaps: they use
// nrf_core.h.
#pragma once

#include <stdbool.h>
#include "nrf_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* nrf_power.c: from the main loop (protocol_post_task), paces scanning and
 * handles idle / System OFF */
void nrf_power_task(void);
/* nrf_power.c: from nrf_protocol.c, every ~17 ms while the host sleeps */
void nrf_power_host_asleep_task(void);

/* nrf_indicator.c: connection indicator LEDs (NRF_INDICATOR_*). init from
 * protocol_pre_init (before keyboard_pre_init_kb), task from the main loop,
 * off before System OFF (also the Caps Lock LED of keyboard.json). Nothing
 * at all on a keyboard without them. On with any of the LED pins: a keyboard
 * may have only USB, only the dongle, BLE profiles, or any mix. */
#if defined(NRF_INDICATOR_BLE1_PIN) || defined(NRF_INDICATOR_BLE2_PIN) || defined(NRF_INDICATOR_BLE3_PIN) || defined(NRF_INDICATOR_BLE4_PIN) || defined(NRF_INDICATOR_BLE5_PIN) || defined(NRF_INDICATOR_USB_PIN) || defined(NRF_INDICATOR_DONGLE_PIN)
#    define NRF_INDICATOR_ENABLED
#endif
#if defined(NRF_INDICATOR_ENABLED)
void nrf_indicator_init(void);
void nrf_indicator_task(void);
#else
static inline void nrf_indicator_init(void) {}
static inline void nrf_indicator_task(void) {}
#endif
#if defined(NRF_INDICATOR_ENABLED) || defined(LED_CAPS_LOCK_PIN)
void nrf_indicator_off(void);
#else
static inline void nrf_indicator_off(void) {}
#endif

/* nrf_wake.c: a matrix line was low (a key is down) when the default
 * nrf_matrix_wake_prepare() armed the wake pins: such a line only wakes on
 * release. Always false with a keyboard's own nrf_matrix_wake_prepare(). */
extern bool nrf_matrix_wake_key_down;

#if defined(AUDIO_ENABLE)
/* drivers/audio_pwm_hardware.c: advance the notes being played (main loop
 * and wait_ms()); true while a note or melody plays. */
void nrf_audio_task(void);
bool nrf_audio_playing(void);
#endif

#ifdef __cplusplus
}
#endif
