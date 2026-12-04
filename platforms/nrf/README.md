# Platform `nrf` (nRF52840 / nRF52833)

QMK keyboards on nRF52 chips get BLE, USB and a 2.4 GHz USB dongle. Over BLE they can pair with several hosts, one per profile. Keystrokes go to USB while the cable is plugged in and to the wireless link (a BLE profile or the dongle) otherwise.

This page is for people writing keymaps and for people bringing up a new keyboard:

1. [Connection keycodes](#1-connection-keycodes) (BLE / USB), with their codes for VIA
2. [nrf API](#2-nrf-api-nrf_coreh) (`nrf_core.h`)
3. [Platform hooks](#3-platform-hooks)
4. [Settings in `config.h`](#4-settings-in-configh)
5. [Building](#5-building): full nrf_sdk, dongle image

Debugging over USB (log, BLE / USB / battery state, I2C probing): [DEBUGGING.md](DEBUGGING.md).

---

## 1. Connection keycodes

These are **standard QMK keycodes** from `quantum/keycodes.h`. Upstream QMK defines them but does not implement the Bluetooth ones yet. On nrf, the platform handles all of them for every keyboard, so a keymap only has to place them: no code needed.

| Keycode   | Code (VIA "Any") | Action |
|-----------|------------------|--------|
| `BT_PRF1` | `0x7793` | Type to the BLE host of profile 1, even with USB plugged in |
| `BT_PRF2` | `0x7794` | … profile 2 |
| `BT_PRF3` | `0x7795` | … profile 3 |
| `BT_PRF4` | `0x7796` | … profile 4 (only if the firmware has at least 4 profiles) |
| `BT_PRF5` | `0x7797` | … profile 5 (only if the firmware has at least 5 profiles) |
| `BT_NEXT` | `0x7790` | Next BLE profile (wraps around to the first) |
| `BT_PREV` | `0x7791` | Previous BLE profile |
| `BT_UNPR` | `0x7792` | Forget the host paired on the current profile (or the dongle, after `OU_2P4G`) and advertise again, ready to pair a new one |
| `OU_AUTO` | `0x7780` | **Automatic mode** (the default): pick USB (plugged into a computer) > the dongle (paired and connecting within 3 s) > BLE (current profile) now, then follow the cable: a computer on USB switches to USB, unplugging goes back to the wireless link used last, a charger changes nothing. The dongle lost for 3 s: BLE (press `OU_AUTO` or `OU_2P4G` when it is back) |
| `OU_USB`  | `0x7784` | USB. After 5 s (core `CONFIG_NRF_CORE_USB_WIRELESS_OFF_MS`) the keyboard also leaves the BLE host or the dongle and stops advertising, so a phone shows its on-screen keyboard again; a wireless key (`BT_PRFn`, `OU_BT`, `OU_2P4G`) brings the link back (Android has to be reconnected from its Bluetooth settings). Without a cable the keyboard types nowhere until one is plugged in (or `OU_AUTO`) |
| `OU_BT`   | `0x7786` | BLE (current profile; leaves the dongle), also with USB plugged in |
| `OU_2P4G` | `0x7785` | Type to the 2.4 GHz USB dongle, even with USB plugged in. Without a paired dongle the keyboard waits for one to pair (hold the dongle within ~50 cm) |
| `OU_NEXT` | `0x7781` | Next output: USB → dongle → BLE → USB |
| `OU_PREV` | `0x7782` | Previous output: USB → BLE → dongle → USB |
| `OU_NONE` | `0x7783` | Does nothing (not supported) |

Notes:

- **Profiles:** there are 3 BLE profiles by default. Selecting a profile beyond that does nothing.
- **Connection keys switch at once and leave automatic mode** (until `OU_AUTO`; the choice is kept across restarts and sleep): `BT_PRFn` sends keystrokes over BLE to that host even with USB still plugged in (USB keeps charging), also for the profile already in use; plugging or unplugging USB then changes nothing.
- **While typing over USB the wireless link is off:** no BLE host or dongle connected, no advertising (a phone shows its on-screen keyboard again). Picking a wireless output reconnects in a second or two.
- **NKRO:** with `"nkro": true` in `keyboard.json` the keyboard can send NKRO reports over USB, the dongle and BLE (an ATT MTU below 34 folds them into 6 keys; `nrf hid` says so). QMK keeps NKRO off until `NK_TOGG` / `NK_ON` (stored in EEPROM), or by default with `"host": {"default": {"nkro": true}}`. `nrf hid` counts 6-key and NKRO reports and the most keys down at once.
- **BIOS / UEFI:** over USB and through the dongle the keyboard is a USB boot keyboard: a BIOS that selects the boot protocol gets plain 6-key reports (NKRO folded into 6 keys; no mouse or media keys there). BLE is not available before the operating system runs.
- **When the computer sleeps** (USB suspend, also through the dongle, which tells the keyboard), the platform runs QMK's `suspend_power_down()` as other platforms do over USB: RGB / LED matrix, OLED and backlight go off (`RGB_MATRIX_SLEEP`...), a key press wakes the computer. On battery the keyboard still powers off after `NRF_POWER_OFF_TIMEOUT_MS`. BLE hosts usually do not say when they sleep.
- **Profiles and pairing:** a profile without a paired host is discoverable: any computer or phone can pair with it. Once paired, the profile advertises for its host only: the host reconnects as before, other devices do not list the keyboard. To pair a different host on a paired profile, clear it first with `BT_UNPR` (or pick a free profile).
- **The dongle** is one more wireless target next to the profiles: `OU_2P4G` switches to it, `BT_PRFn` (or `OU_BT`) back to the BLE hosts. Only one wireless link at a time. The link is BLE with a 1 ms connection interval, so the keyboard scans every 1 ms (`NRF_SCAN_INTERVAL_DONGLE_MS`) and typing feels like USB. To pair another dongle: `OU_2P4G`, then `BT_UNPR`; to make the dongle forget its keyboard, hold its button for 3 s (or `nrf forget` on its console). With `NRF_DONGLE = yes` in the keyboard's `rules.mk`, the build also writes a dongle image made for this keyboard; see [Dongle image](#dongle-image-nrf_dongle).
- **What is remembered** across restarts and sleep: automatic mode or the key-chosen output, the current BLE profile and the wireless link used last (a keyboard used with a BLE host does not call the dongle first).
- **Status in a keymap:** `nrf_core_output_is_auto()`, `nrf_core_output_is_usb()`, `nrf_core_wireless_is_dongle()`, `nrf_core_ble_profile()` (e.g. for indicator LEDs).
- **Overriding:** the platform handles these keycodes *after* `process_record_kb()` and `process_record_user()`. Return `false` there and the platform leaves the key alone.
- **Don't enable QMK's connection features:** the platform does not use `CONNECTION_ENABLE` or `BLUETOOTH_ENABLE`, because the firmware chooses the output itself. Leave both off in `rules.mk`.

### Platform keycodes

Keys of the nrf platform itself (`nrf_keycodes.h`), handled for every keyboard like the connection keys. They sit at the top of QMK's keyboard range (`QK_KB`, `0x7E00`…`0x7E3F`) and count down from `0x7E3F`, away from the codes QMK and keyboards add upwards.

| Keycode   | Code | Action |
|-----------|------|--------|
| `NRF_OFF` | `0x7E3F` | Power off now (System OFF, as after `NRF_POWER_OFF_TIMEOUT_MS`), also on USB power: LEDs off, then off once every key is released. Any key, or plugging USB in, wakes the keyboard; it reconnects as before |

### Using them in VIA

VIA names a key only in the keyboard's own range: entry *i* of `customKeycodes` in the VIA definition is `QK_KB_0 + i`. So the platform gives the first 8 of those codes to these keys and translates the keymap commands on the raw HID link (`tmk_core/protocol/nrf/nrf_protocol.c`; QMK's `quantum/via.c` is unchanged): VIA shows and sends `QK_KB_n`, the keymap and EEPROM keep the real keycode (`BT_PRF1` stays `0x7793`, a keymap writes `BT_PRF1` as usual). The translation follows each request and its reply (`nrf_keycodes.h`): a set command's reply, which `via.c` echoes back, returns to VIA exactly as sent, and a real keycode typed in VIA's "Any" key is stored as is.

| VIA code | Button | Keycode |
|---|---|---|
| `QK_KB_0` | Auto | `OU_AUTO` |
| `QK_KB_1` | USB | `OU_USB` |
| `QK_KB_2` | 2.4G | `OU_2P4G` |
| `QK_KB_3` | BT 1 | `BT_PRF1` |
| `QK_KB_4` | BT 2 | `BT_PRF2` |
| `QK_KB_5` | BT 3 | `BT_PRF3` |
| `QK_KB_6` | BT Clear | `BT_UNPR` |
| `QK_KB_7` | Power Off | `NRF_OFF` |

In a keyboard's VIA definition, `customKeycodes` starts with the 8 entries of [`via/custom_keycodes.json`](via/custom_keycodes.json), unchanged and in that order, then the keyboard's own keycodes. Those (`keyboard.json` `keycodes`) start at `QK_KB_8` on nrf instead of `QK_KB_0` (QMK's generator, `lib/python/qmk/cli/generate/keyboard_h.py`), so their entries follow in the same order (example: a keyboard keycode such as `USBH_TG` comes right after the 8 platform entries).

The other connection keys (`OU_BT`, `OU_NEXT`, `BT_NEXT`, ...) have no VIA name: in VIA pick **Special** → **Any** and enter the code from the table above (e.g. `0x7786` for `OU_BT`).

### Keys QMK has no keycode for

For anything QMK has no standard keycode for, such as forgetting the hosts of **all** profiles, define your own key and call the API from section 2:

```c
#include "nrf_core.h"

enum custom_keycodes { BT_CLR_ALL = SAFE_RANGE };

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    switch (keycode) {
        case BT_CLR_ALL:
            if (record->event.pressed) nrf_core_unpair_profiles();
            return false;
    }
    return true;
}
```

To give such a key a name in VIA, declare it in the keyboard's `keyboard.json` `keycodes` (from `QK_KB_8`, see above) and list it under `customKeycodes` after the platform's entries, in the same order.

---

## 2. nrf API (`nrf_core.h`)

Add `#include "nrf_core.h"` to your keymap or keyboard `.c` file. You can call these functions from any keymap or keyboard code: `process_record_*`, housekeeping, indicators and so on. (The platform's own internals are in `nrf_platform.h`, not for keyboards.) `nrf_core->...` is the raw API table (`sdk/nrf_core_api.h`): `NRF_CORE_*` constants belong to it, `NRF_APP_*` ones to the image header the platform fills in from `keyboard.json` / `config.h`.

**Naming** (keep it when adding something):

| Kind | Form | Examples |
|---|---|---|
| Asks or tells the core (wraps `nrf_core->...`) | `nrf_core_<area>_<what>()` | `nrf_core_output_usb()`, `nrf_core_ble_profile()`, `nrf_core_unpair_current()`, `nrf_core_charge_state()` |
| A feature of the platform itself | `nrf_<area>_<what>()` | `nrf_power_off_request()`, `nrf_i2c_wait()` |
| Hook a keyboard / keymap overrides (weak) | `nrf_<what>_kb()` / `_user()` | `nrf_idle_allowed_kb()`, `nrf_power_off_kb()` |
| Setting in `config.h` | `NRF_<subsystem>_<what>[_<unit>]` | `NRF_BATTERY_PIN`, `NRF_CHARGER_EN_PIN`, `NRF_POWER_OFF_TIMEOUT_MS`, `NRF_IDLE_HELD_TIMEOUT_MS`, `NRF_SCAN_INTERVAL_USB_MS`, `NRF_SCAN_SYNC_ENABLE`, `NRF_I2C_SYNC_WRITES`, `NRF_LED_TIMEOUT_BATTERY_MS`, `NRF_INDICATOR_USB_PIN`, `NRF_QMK_STACK_SIZE` |
| Setting in `rules.mk` | `NRF_<WHAT> = yes` (or a value) | `NRF_DONGLE`, `NRF_DONGLE_LOCK`, `NRF_DONGLE_BOARD` |
| Constants of the core | `NRF_CORE_*` (API), `NRF_APP_*` (image header, filled in by the platform) | `NRF_CORE_CONN_AUTO`, `NRF_APP_BATTERY_DIVIDER` |
| A keycode of the platform | `NRF_<WHAT>` in `nrf_keycodes.h`, from `0x7E3F` down | `NRF_OFF` |
| A keyboard's own keycode | `<KEYBOARD>_<WHAT>` (or a short name) in its `keyboard.json` `keycodes`, from `QK_KB_8` | `USBH_TG` |

Functions returning `int32_t` give `NRF_CORE_OK` (0) or a negative `NRF_CORE_E*` error: `EINVAL`, `EBUSY`, `ENOTCONN`, `ETIMEDOUT`, `ENOTSUP` or `EIO`.

### BLE profiles and the wireless link

| Function | Action |
|----------|--------|
| `nrf_core_ble_profile_select(n)` | Select profile `n` (counted from **0**) and send over BLE. Keycode `BT_PRF1` is profile 0 |
| `nrf_core_ble_profile_next()` / `_prev()` | Next / previous profile |
| `nrf_core_ble_profile()` | Current profile (0…) |
| `nrf_core_unpair_current()` | Forget the host of the current profile (or the dongle, while it is the wireless target), advertise again |
| `nrf_core_unpair_profiles()` | Forget the hosts of all BLE profiles (the dongle stays) |
| `nrf_core_wireless_connected()` | `true` once the wireless link (BLE host or dongle) is connected **and** encrypted, i.e. keystrokes reach it |

### Output (USB, dongle, BLE)

| Function | Action |
|----------|--------|
| `nrf_core_output_auto()` | Automatic mode: USB > dongle > BLE now, then follow the cable (kept across restarts; boots start with the wireless link used last) |
| `nrf_core_output_is_auto()` | `true` while in automatic mode (`false` after a connection key) |
| `nrf_core_output_usb()` / `nrf_core_output_wireless()` | USB / wireless (the BLE profile or the dongle, whichever is selected); leave automatic mode |
| `nrf_core_output_dongle()` | Type to the 2.4 GHz dongle (pairs if no dongle is bonded) |
| `nrf_core_output_next()` / `nrf_core_output_prev()` | USB → dongle → BLE → USB / the other way |
| `nrf_core_output_is_usb()` | `true` if keystrokes currently go to USB |
| `nrf_core_wireless_is_dongle()` | `true` if the wireless link is the dongle, not a BLE profile |

### Battery and charging

| Function | Action |
|----------|--------|
| `nrf_core_battery_level()` | Battery level 0…100 %, `0xFF` if not measured (see `NRF_BATTERY_*` in section 4) |
| `nrf_core_charge_state()` | `NRF_CORE_CHARGE_UNKNOWN` (no charger declared), `_DISCHARGING` (on battery), `_CHARGING`, `_FULL`, `_DISABLED` |
| `nrf_core_charging()` | `true` while charging |
| `nrf_core_charge_enable(on)` | Stop / resume charging (on by default) |

### Raw state and commands

| Function | Action |
|----------|--------|
| `nrf_core_conn_state()` | Bit mask of `NRF_CORE_CONN_*` flags: `WIRELESS_ADVERTISING`, `WIRELESS_CONNECTED`, `WIRELESS_SECURED` (the wireless link: the BLE host of the active profile, or the dongle), `USB_POWERED`, `USB_READY`, `USB_SUSPENDED`, `OUTPUT_USB`, `DONGLE` (wireless link is the dongle), `AUTO` (automatic output), `HOST_ASLEEP` (the computer typed to is asleep: USB suspended, or the dongle's computer). Bits 24…27 hold the profile. What the core asks the keyboard to do is `nrf_core->requests()` (`NRF_CORE_REQ_POWER_OFF` after the console's `nrf off`), handled by the platform |
| `nrf_core_command(cmd, arg)` | Send an `NRF_CORE_CMD_*` command directly (e.g. `NRF_CORE_CMD_WIRELESS_DISCONNECT`) |
| `nrf_power_off_request()` | Power off now (System OFF, as after `NRF_POWER_OFF_TIMEOUT_MS`), also on USB power: LEDs off, then off as soon as every key is released (a key still held would wake it when let go). Any key, or plugging USB in, wakes it. The keycode `NRF_OFF` ([platform keycodes](#platform-keycodes)) calls it; call it yourself from a combo or tap dance. The console command `nrf off` does the same |

Example: turn all LEDs blue while waiting for a BLE host.

```c
bool rgb_matrix_indicators_user(void) {
    if (!nrf_core_output_is_usb() && !nrf_core_wireless_connected()) {
        rgb_matrix_set_color_all(RGB_BLUE); // waiting for BLE
    }
    return false;
}
```

### Other functions (`nrf_core->...`)

A few more functions are reachable through the `nrf_core` pointer. QMK features already cover most of them, so keymaps rarely need them:

| Function | Notes |
|----------|-------|
| `nrf_core->log_write(str, len)` | Write a line to the debug log (USB serial console of debug builds, `dmesg`) |
| `nrf_core->reboot(NRF_CORE_REBOOT_NORMAL / _BOOTLOADER)` | Restart / enter the UF2 bootloader (what `QK_BOOT` does) |
| `nrf_core->device_id(id)` | 128-bit chip ID |
| `nrf_core->uptime_ms()` | Milliseconds since boot (QMK's `timer_read32()` is based on it) |
| `nrf_core->chip` | `NRF_CORE_CHIP_NRF52840` / `_NRF52833` |
| `nrf_i2c_wait(timeout_ms)` | Wait until every queued I2C write is on the bus (`true`), e.g. before timing a delay from a reset command |
| `nrf_core->key_trace(event, key)` | Called by the platform after each scan for the debug console's `nrf lat`; keyboards do not call it |

Peripherals (GPIO, I2C, SPI, WS2812, ADC, PWM, EEPROM) use the standard QMK drivers, as on any other platform: `gpio_*`, `i2c_master.h`, `spi_master.h`, `analogReadPin()`, `ws2812`, `backlight`, `audio`, VIA / dynamic keymap. Pins are named `P0_xx` / `P1_xx`.

**WS2812 RAM:** the 800 kHz signal is a PWM sequence of 16 bytes per LED byte (48 per RGB LED) plus 480 bytes of reset gap. The `ws2812` driver keeps it in QMK RAM, sized for `WS2812_LED_COUNT`; keyboards without WS2812 spend nothing. QMK RAM is 48 KB on the nRF52840 and 24 KB on the nRF52833; it also holds the QMK thread's stack (`NRF_QMK_STACK_SIZE`, 4 KB by default).

**I2C writes run in the background:** `i2c_transmit()` and `i2c_write_register*()` copy the data into the core's queue and return at once, so an LED driver or OLED frame (an IS31FL3731 frame takes ~6 ms) does not hold up scanning. The core writes the queue in call order, for every device on the bus; reads wait for the queued writes first. A queued write returns `I2C_STATUS_SUCCESS` (its result is not known yet): failures are counted in `nrf i2c dump`. To wait for the queue, call `nrf_i2c_wait(timeout_ms)`. A keyboard whose code checks write results, or times a delay from a write, defines `NRF_I2C_SYNC_WRITES` in `config.h`: every write then waits as on other platforms.

**Joined register writes:** `i2c_write_register()` writes still waiting in the queue that continue one another (same device, the next one starts at the register where the previous one ends) can go out as one transfer, without touching the QMK driver: an IS31FL3731 frame, 9 writes of 16 PWM bytes, becomes one or two transfers. This is only right when every device on the bus steps to the next register after each byte, so the build decides:

- **on by themselves** when the RGB or LED matrix driver is an IS31FL3218 / 3236 / 37xx or SNLED27351 and nothing known to break is on the bus;
- **off** with a PCA9505 (steps only with its AI bit, which QMK does not set), PCA9555 (steps within register pairs), MCP23018, an EEPROM over I2C (pages wrap), a Cirque Pinnacle or Pimoroni trackball over I2C, or no such LED driver.

`config.h` overrides the choice: `NRF_I2C_MERGE_WRITES_ON` forces them on (other devices you know step through their registers), `NRF_I2C_MERGE_WRITES_OFF` forces them off (an I2C device of your own code the build cannot see, or one that needs a pause between writes). `nrf i2c dump` shows how many writes were joined.

---

## 3. Platform hooks

These are weak functions declared in `nrf_core.h`; your keyboard or keymap can override them:

| Hook | Use |
|------|-----|
| `bool nrf_idle_allowed_kb(void)` / `_user` | Return `false` to keep scanning instead of going idle (e.g. while an RGB animation runs). Default: `true` |
| `void nrf_power_off_kb(void)` / `_user` | Called right before System OFF (after `NRF_POWER_OFF_TIMEOUT_MS`, `nrf_power_off_request()` or `nrf off`). Switch off external hardware here, e.g. the shutdown pin of an LED driver. A `_kb` version must call `nrf_power_off_user()` |
| `bool nrf_matrix_wake_prepare(void)` | Set up the matrix so a key press can wake the chip, then arm the wake pins (`nrf_core->gpio_wake_config`). The default handles COL2ROW / ROW2COL / DIRECT_PINS matrices and encoders. A custom matrix that cannot wake the chip should return `false`: the keyboard then keeps scanning and never goes idle or into System OFF |
| `void nrf_matrix_wake_finish(void)` | Put the matrix back into its normal scanning state |

Example (we6k): shut the IS31FL3731 down before System OFF.

```c
void nrf_power_off_kb(void) {
    gpio_write_pin_low(IS31FL3731_SDB_PIN);
    nrf_power_off_user();
}
```

---

## 4. Settings in `config.h`

### Hardware

| Define | Meaning |
|--------|---------|
| `NRF_LFCLK_CRYSTAL` | 32.768 kHz crystal fitted on P0.00/P0.01 (without it, the internal RC oscillator is used) |
| `NRF_USB_HOST_MAX3421E`, `NRF_USB_HOST_*_PIN` | MAX3421E USB host for another keyboard (pins: `nrf_app_header.c`); needs the core `nrf/nrf52840/xtal_usbhost`, so also `NRF_LFCLK_CRYSTAL` |
| `NRF_USB_HOST_MATRIX` | The keys of that keyboard are the last 20 rows of the matrix (`nrf_usb_host.h`) |
| `NRF_POWER_DCDC_REG1` | Inductor on DCC: enable the REG1 DC/DC converter. Only declare it if the inductor is really there |
| `NRF_POWER_DCDC_REG0` | Inductor on DCCH: enable the REG0 DC/DC converter |
| `NRF_BATTERY_METHOD` | `NRF_BATTERY_NONE` (default), `_DIVIDER`, `_VDDH`, `_VDD` |
| `NRF_BATTERY_PIN`, `NRF_BATTERY_R_TOP`, `NRF_BATTERY_R_BOTTOM` | Voltage divider (required with `_DIVIDER`); the pin must be an analog (AIN) pin |
| `NRF_BATTERY_EN_PIN`, `NRF_BATTERY_EN_ACTIVE_LOW`, `NRF_BATTERY_SETTLE_US` | Optional pin that powers the divider only while measuring |
| `NRF_BATTERY_EMPTY_MV`, `NRF_BATTERY_FULL_MV` | Linear 0…100 % between these; default: LiPo curve 3.3–4.2 V |
| `NRF_CHARGER_EN_PIN`, `NRF_CHARGER_EN_ACTIVE_LOW` | Charger enable pin |
| `NRF_CHARGER_STAT_PIN`, `NRF_CHARGER_STAT_PULLUP` / `_PULLDOWN`, `NRF_CHARGER_STAT_CHARGING_LEVEL` | Charger status pin |

See `nrf_app_header.c` in this folder for examples and details.

### Connection LEDs (`nrf_indicator.c`)

After the output, the BLE profile or the connection changes (and at start-up), the platform
lights the LED of what is in use for `NRF_INDICATOR_TIMEOUT_MS`, then switches it off to save
the battery. Before System OFF it switches these LEDs off, and the Caps Lock LED of
`keyboard.json` (`indicators.caps_lock`) too. Any one of the LED pins below turns this on, so a
keyboard may have only a USB LED, only a dongle LED, BLE profile LEDs, or any mix; without them
none of it is built in. The keyboard needs no code of its own.

| Define | Meaning |
|--------|---------|
| `NRF_INDICATOR_BLE1_PIN` … `NRF_INDICATOR_BLE5_PIN` | LED of BLE profile 1…5; no gaps (`BLE2` needs `BLE1`, `BLE3` needs `BLE2`). A profile without a LED shows nothing |
| `NRF_INDICATOR_USB_PIN` | LED for the USB output |
| `NRF_INDICATOR_DONGLE_PIN` | LED for the 2.4 GHz dongle (without it every BLE LED lights together) |
| `NRF_INDICATOR_ACTIVE_LOW` | Low = on (common anode); without it high = on |
| `NRF_INDICATOR_TIMEOUT_MS` | How long the LEDs stay on (default 3000; 0 = always on). While the keyboard idles they may stay on up to a second longer |

```c
#define NRF_INDICATOR_BLE1_PIN   P0_08
#define NRF_INDICATOR_BLE2_PIN   P0_06
#define NRF_INDICATOR_BLE3_PIN   P0_10
#define NRF_INDICATOR_USB_PIN    P0_04
#define NRF_INDICATOR_ACTIVE_LOW
```

### Scanning and power saving (defaults in `platforms/nrf/config.h`, override in your keyboard's `config.h`)

How the matrix is scanned depends on where the keyboard types (`nrf_power.c`; measured on we6k with `nrf lat`, debounce `sym_defer_pk` 5 ms):

| | USB | BLE | 2.4 GHz dongle | Idle |
|---|---|---|---|---|
| Scans | every 1 ms, fixed grid (`NRF_SCAN_INTERVAL_USB_MS`) | right before each connection event (`NRF_SCAN_SYNC_ENABLE`; every 15 ms with an iPhone / Mac) and every 3 ms in between (`NRF_SCAN_FAST_BLE_MS`) | every 1 ms, fixed grid (`NRF_SCAN_INTERVAL_DONGLE_MS`), no sync | none: waits for a key line (GPIO wake), wakes every 1 s for QMK housekeeping |
| Report leaves | at the host's next 1 ms poll | at the first connection event after it is queued | at the next 1 ms connection event | — |
| Key latency, avg / max | 5.7 / 6.7 ms | 13.0 / 21.1 ms | 5.7 / 9.5 ms | first key: plus the CPU wake-up |
| Mostly | the 5 ms debounce | waiting for the connection event (half an interval on average) + the 5 ms debounce | the 5 ms debounce | — |
| Radio while nothing is sent | — | the host's peripheral latency | peripheral latency 99: listens every 100 ms | link kept |

Idle starts after `NRF_IDLE_TIMEOUT_MS` without matrix changes, unless something needs the loop (lit RGB / LED matrix, rgblight, a pointing device, audio, breathing backlight: `nrf_idle_allowed_kb()`); a key held unchanged for `NRF_IDLE_HELD_TIMEOUT_MS` counts as stuck. On battery the RGB / LED matrix goes off after `NRF_LED_TIMEOUT_BATTERY_MS` unused (on USB power after the keyboard's `RGB_MATRIX_TIMEOUT`), through the suspend state so that the keyboard can idle meanwhile (needs `rgb_matrix.sleep`); after `NRF_POWER_OFF_TIMEOUT_MS` unused on battery the keyboard enters System OFF. Flash writes in the core (switching the connection, saving the QMK EEPROM) can hold a scan back by a few ms. The core's documentation (`docs/SCANNING.md`) describes the mechanisms in detail.

| Define | Default | Meaning |
|--------|---------|---------|
| `MATRIX_IO_DELAY` | 5 | Wait after each matrix line, for the others to rise back (µs; QMK's default is 30). Raise it if keys show up that were not pressed (ghost keys) |
| `NRF_SCAN_INTERVAL_USB_MS` | 1 | Scan period while sending over USB (ms) |
| `NRF_SCAN_INTERVAL_BLE_MS` | 3 | Scan period while sending over BLE (ms) |
| `NRF_SCAN_INTERVAL_DONGLE_MS` | 1 | Scan period while sending to the 2.4 GHz dongle (ms) |
| `NRF_SCAN_SYNC_ENABLE` | 1 | Over BLE, scan right before each connection event (low latency, fewer wake-ups) |
| `NRF_SCAN_SYNC_TIMEOUT_MS` | 16 | Scan anyway if no connection event was signalled for this long (ms) |
| `NRF_SCAN_FAST_BLE_MS` | 3 (`NRF_SCAN_INTERVAL_BLE_MS`) | Over BLE, also scan this often between connection events while not idle (ms; 0 = only right before each event). Reports still leave at the next event, but keys are seen within this long, short taps are not lost and close keys keep their order; costs wake-ups while typing |
| `NRF_IDLE_TIMEOUT_MS` | 500 | Stop scanning and wait for a key interrupt after this long without matrix activity (ms; 0 = never) |
| `NRF_IDLE_HELD_TIMEOUT_MS` | 10000 | Go idle even with keys held if nothing changed for this long (ms) |
| `NRF_IDLE_WAKE_INTERVAL_MS` | 1000 | While idle, wake at least this often for QMK housekeeping (ms) |
| `NRF_LED_TIMEOUT_BATTERY_MS` | 2 min | RGB / LED matrix off after this long unused on battery; on USB power `RGB_MATRIX_TIMEOUT` / `LED_MATRIX_TIMEOUT` applies, on battery the shorter of the two (0 = the keyboard's timeout on battery too). Needs `rgb_matrix.sleep` / `led_matrix.sleep` |
| `NRF_POWER_OFF_TIMEOUT_MS` | 10 min | Enter System OFF after this long unused on battery (never while on USB power); a key press turns the keyboard back on (0 = never) |
| `NRF_QMK_STACK_SIZE` | 4096 | Stack of the QMK thread (bytes, multiple of 8, at least 1024), in QMK RAM; a 128-byte overflow guard comes on top. we6k (RGB Matrix, VIA, encoder) uses ~0.6 KB; raise it for deep call chains (Quantum Painter, large OLED renders). An overflow faults and counts as a QMK crash; the use shows in `kernel thread stacks` (`qmk`, debug core) |
| `EEPROM_SIZE` | 4096 | Emulated EEPROM size (VIA keymap, settings); must not exceed 4096 |
| `NRF_I2C_MERGE_WRITES_ON` | not defined | Force joined register writes on (by default on with an IS31FL37xx / SNLED27351 LED matrix and nothing known to break); see *Joined register writes* |
| `NRF_I2C_MERGE_WRITES_OFF` | not defined | Force joined register writes off |
| `NRF_I2C_SYNC_WRITES` | not defined | Define it to make every I2C write wait until it is on the bus (as on other platforms). By default writes are queued in the core and return at once; see *I2C writes run in the background* |

---

## 5. Building

### Building against the full nrf_sdk (`NRF_CORE_SDK`)

`platforms/nrf/sdk` is the part of nrf_sdk that holds only what the app image is compiled against (ABI headers, memory map): this repository carries no prebuilt binaries, so a plain build gives `<target>.uf2` only, flashed after a core. The core is distributed as the **full nrf_sdk** (prebuilt cores, the dongle, and the `tools/` that merge them). Unpack it anywhere and point the build at it:

```sh
make <keyboard>:<keymap> NRF_CORE_SDK=/path/to/sdk
qmk compile -kb <keyboard> -km <keymap> -e NRF_CORE_SDK=/path/to/sdk
export NRF_CORE_SDK=/path/to/sdk     # or for every build
```

The build then uses that SDK instead of `platforms/nrf/sdk` and, next to `<target>.uf2`, also writes `<target>_full.uf2` (the core this keyboard needs + its image, for a first install; only if the SDK's ABI hash matches) and, with `NRF_DONGLE = yes`, `<target>_dongle.uf2`. Without `NRF_CORE_SDK` those two files are removed again. `util/docker_build.sh` only mounts this repository: put the SDK inside it to use it there.

### Dongle image (`NRF_DONGLE`)

The dongle firmware is the same for every keyboard (`.uf2` / `.hex`, distributed with the core, one per dongle model): once paired, it takes over the keyboard's VID/PID and name. A keyboard can also get its own dongle image:

```make
# rules.mk of the keyboard
NRF_DONGLE = yes          # the core's build writes dongle/<target>.uf2
NRF_DONGLE_LOCK = yes     # optional: that dongle pairs no other keyboard
NRF_DONGLE_BOARD = nordic # optional: the dongle model (default nordic)
```

| `NRF_DONGLE_BOARD` | Dongle |
|---|---|
| `nordic` | Nordic nRF52840 Dongle (PCA10059), EBYTE E104-BT5040U, RF-star RF-DG-40A |
| `mdk` | nRF52840 MDK USB Dongle (makerdiary, Seeed) |
| `raytac` | Raytac MDBT50Q-CX-40 (USB-C) |

Each model runs on the UF2 bootloader built for that model, installed once over SWD; then every model takes the `.uf2` the same way, on the bootloader's USB drive.

This repository carries no prebuilt dongle (nor cores), so a plain QMK build only records these settings (`.build/<target>.nrf.json`). A build against the full nrf_sdk (`NRF_CORE_SDK`, above) writes `<target>_dongle.uf2`; the core's own build saves `dongle/<keyboard>_<keymap>.uf2`. Either way the prebuilt dongle gets this keyboard's VID/PID, version, manufacturer and name in its preset block. Copy it onto the dongle's bootloader drive (`<target>_dongle.hex` next to it is for a debugger). Nothing is rebuilt, and the dongle works with nRF52833 keyboards too.

- **Identity from the first plug-in:** the computer and VIA see the keyboard before it is paired. Without the preset, the dongle shows up under its own generic name until then.
- **`NRF_DONGLE_LOCK`:** the dongle ignores keyboards that advertise another VID/PID while waiting to pair. If it only finds out after connecting (a keyboard still bonded to it), it reads the VID/PID from the Device Information Service. On a mismatch it disconnects that keyboard, forgets it, and ignores it until the dongle restarts.
- **Forgetting the keyboard:** hold the dongle's button for 3 s (on the MDK its only button, kept a user button), `nrf forget` on its USB console, or let the keyboard forget it (`OU_2P4G`, then `BT_UNPR`).
- **The generic image** of each model has an empty preset. Flashing it turns a dongle made for one keyboard back into one that pairs with any keyboard. Bonds and the stored identity are kept; flashing never touches them.
