#!/bin/sh
# Tests of the nrf platform on the computer (needs only a C compiler and python3).
set -e
cd "$(dirname "$0")"
root=../../..
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# The ABI header's layout checks are for 32-bit: off here, nothing uses the layout.
# nrf_power.c finds the platform's own headers next to itself; -Istubs replaces QMK's
for debounce in 5 10; do
    ${CC:-cc} -std=gnu11 -O1 -Wall -Werror -Wno-address -DDEBOUNCE=$debounce '-D_Static_assert(...)=' \
        -Istubs -I.. -I../sdk -include ../config.h \
        idle_test.c ../nrf_power.c ../nrf_wake.c ../nrf_indicator.c "$root/quantum/debounce/sym_defer_pk.c" -o "$out/idle_test"
    "$out/idle_test"
done
# Connection LEDs: as we65i / we67lite (active low, no dongle LED), active
# high with a dongle LED, and only USB + dongle LEDs (no BLE)
ind='-DNRF_INDICATOR_BLE1_PIN=2 -DNRF_INDICATOR_BLE2_PIN=3 -DNRF_INDICATOR_BLE3_PIN=4 -DNRF_INDICATOR_USB_PIN=5 -DLED_CAPS_LOCK_PIN=7'
${CC:-cc} -std=gnu11 -O1 -Wall -Werror '-D_Static_assert(...)=' $ind -DNRF_INDICATOR_ACTIVE_LOW -DON=0 -DLED_PIN_ON_STATE=1 \
    -Istubs_indicator -I.. -I../sdk indicator_test.c ../nrf_indicator.c -o "$out/indicator_test"
"$out/indicator_test"
${CC:-cc} -std=gnu11 -O1 -Wall -Werror '-D_Static_assert(...)=' $ind -DNRF_INDICATOR_DONGLE_PIN=6 -DWITH_DONGLE -DON=1 -DLED_PIN_ON_STATE=0 \
    -Istubs_indicator -I.. -I../sdk indicator_test.c ../nrf_indicator.c -o "$out/indicator_test"
"$out/indicator_test"
${CC:-cc} -std=gnu11 -O1 -Wall -Wextra -Werror '-D_Static_assert(...)=' -DNRF_INDICATOR_USB_PIN=5 -DNRF_INDICATOR_DONGLE_PIN=6 -DLED_CAPS_LOCK_PIN=7 \
    -DNO_BLE -DWITH_DONGLE -DON=1 -DLED_PIN_ON_STATE=1 \
    -Istubs_indicator -I.. -I../sdk indicator_test.c ../nrf_indicator.c -o "$out/indicator_test"
"$out/indicator_test"
# VIA names of the nrf keycodes: QMK's own keycodes.h and VIA command ids
# (cut from quantum/via.h, whose other includes need all of QMK), -Istubs_keycodes for the rest
sed -n '/^enum via_command_id {/,/^};/p' "$root/quantum/via.h" > "$out/via.h"
grep -q id_dynamic_keymap_set_buffer "$out/via.h"
${CC:-cc} -std=gnu11 -O1 -Wall -Werror -DVIA_ENABLE '-D_Static_assert(...)=' \
    -Istubs_keycodes -I"$out" -I.. -I../sdk -I"$root/quantum" \
    keycodes_test.c ../nrf_keycodes.c -o "$out/keycodes_test"
"$out/keycodes_test"
# The nrf_sdk subset in platforms/nrf/sdk: consistent, and the same as the
# nrf_sdk source when that repository is at hand (NRF_CORE_DIR, or next to
# this repository)
core=${NRF_CORE_DIR:-$root/../nrf_core}
if [ -f "$core/include/nrf_core_api.h" ]; then
    python3 sdk_check.py --core "$core"
else
    python3 sdk_check.py
fi
