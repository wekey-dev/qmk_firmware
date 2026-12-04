// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The part of QMK that nrf_indicator.c needs, for ../indicator_test.c: GPIO
// goes through the core table as on the keyboard (gpio.h).
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "nrf_core.h"

typedef uint32_t pin_t;

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define gpio_set_pin_output(pin) ((void)nrf_core->gpio_config((pin), NRF_CORE_GPIO_OUTPUT))
#define gpio_write_pin(pin, level) nrf_core->gpio_write((pin), (level) ? 1 : 0)
