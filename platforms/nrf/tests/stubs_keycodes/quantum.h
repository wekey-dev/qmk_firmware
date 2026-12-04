// Copyright 2026 Uy Bui
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The part of QMK that nrf_keycodes.c needs, for ../keycodes_test.c: QMK's own
// keycodes.h, a stub keyrecord_t (run.sh cuts via.h's command ids).
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "keycodes.h"
#include "nrf_keycodes.h"

typedef struct {
    struct {
        bool pressed;
    } event;
} keyrecord_t;
