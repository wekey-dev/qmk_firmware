# Debugging nrf keyboards over USB

nrf keyboards have a debug console: a virtual serial port that appears next to the keyboard when it is plugged in over USB. You only need the USB cable, with no debugger and no driver to install (Windows 10+, macOS and Linux support it out of the box). Through the console you can:

- read the log, including the end of the previous run after a crash or reset;
- check the state of BLE, USB, battery and charger;
- probe I2C devices and GPIO pins.

Debug firmware builds have everything below. **Release** builds keep the console with the everyday commands only: `nrf dfu`, `nrf reboot`, `nrf settings` (list, delete one, erase all) and `help`; no log, `dmesg`, `devmem` or diagnostic commands.

## Opening the console

Use any serial terminal; the baud rate does not matter.

| OS | Port | Open with |
|----|------|-----------|
| macOS | `ls /dev/tty.usbmodem*` | `screen /dev/tty.usbmodemXXXX` (quit: `Ctrl-A`, `K`, `y`) |
| Linux | `/dev/ttyACM0` | `screen /dev/ttyACM0` or `picocom /dev/ttyACM0` (you may need to be in the `dialout` group) |
| Windows | Device Manager → Ports (COM & LPT) → `COMx` | PuTTY (connection type *Serial*, `COMx`) or the Arduino IDE Serial Monitor |

Press Enter to get the `keyboard:~$` prompt. `help` lists the top-level commands (`nrf`, `dmesg`, `devmem`, `log`, `kernel`…); `nrf` on its own lists all of its subcommands with their syntax (also `nrf <command> -h`). `Tab` completes commands.

New log lines appear in the terminal as they happen while the console is open.

## Commands

| Command | What it shows / does |
|---------|----------------------|
| `dmesg` | The whole log since boot, **plus the end of the previous run** if the keyboard just restarted (crash, watchdog, reset, `QK_BOOT`). Lost when power is fully removed (USB and battery) and after System OFF. `dmesg -c` clears it |
| `nrf status` | Core version, chip, uptime, why the chip last restarted in words (reset button, software, watchdog, crash, wake from System OFF…), whether the keymap runs or is in **safe mode** (size and CRC of the QMK image), name and USB ID, where it types to (USB, a BLE profile or the dongle; automatic or forced), wireless and USB state, battery and charging |
| `nrf ble` | What the keyboard types to (a profile or the dongle) and its state (advertising `discoverable` or `waiting for its bonded host`), the host's address, connection interval (`(LLPM)` at 1 ms), peripheral latency, PHY, MTU, which profiles are paired, the dongle, connections and disconnections with the last reason explained, refused pairings, whether VIA is talking |
| `nrf radio` | Radio quality of the wireless link (BLE or dongle) since `nrf clear`, as the keyboard hears it: signal strength (read every second), connection events attended, events with nothing heard from the other side, CRC errors, NAKs, the longest silence the link survived, poor seconds, disconnections by reason, and a table of the 37 channels. A band of bad channels is interference (Wi‑Fi 1: channels 0–9, 6: 11–20, 11: 23–33); all channels bad is distance, the antenna or the other side. The log gets `poor second: ...` and `before the drop (...)` lines. Development builds only; the dongle has the same command |
| `nrf lat` | Per output (USB, BLE, dongle): scans per second, how long QMK is busy per pass (flagged when a scan was skipped); key latency split into **debounce + keymap** and **radio / USB** (until the host or dongle has the report), min / avg / max; reports not delivered or that waited an extra slot; keys pressed again less than 30 ms after their release (a bounce longer than the debounce got through; which keys); wake-ups from idle. `nrf lat watch` logs one line per press / release; `nrf clear` resets |
| `nrf usb` | Plugged in or not, set up by the computer or asleep, keyboard and VIA interfaces; count and last time of each event (plugged, unplugged, computer asleep / awake, bus reset…); reports the computer did not read within 10 s or the USB stack refused, reports merged into a newer one while the computer was not reading, key presses while the computer slept; the protocol, `report` or `BOOT` (a BIOS / UEFI selected the boot protocol) |
| `nrf hid` | Where it types to (automatic or forced) and how often that switched; the host LEDs (Caps Lock…) for USB and wireless; reports queued, waiting, the most that ever waited, dropped because the queue was full; sent / failed per output, NKRO sent as 6KRO; VIA: packets, how fast the keyboard answers and how long the computer takes for the next request (which side makes VIA slow); keyboard reports 6-key / NKRO (how many, the most keys down at once: only 6-key ones while NKRO is off in QMK) |
| `nrf battery` | How the battery is measured, the last reading (pin and battery voltage, %), whether USB is plugged in; the charger: charge state, enable and status pins with the level read. `nrf battery read` measures now |
| `nrf i2c scan` | Probe addresses 0x08–0x77: the address if a device answers, `--` if none, `TO` if the bus is stuck (timeout) |
| `nrf i2c dump` | SCL/SDA pin levels, I2C controller registers, whether the bus is marked as faulty, and the background writes: done, in how many transfers (how many were joined, see *Joined register writes* in the README), failed (with the last failing address), bytes waiting, how full the queue got |
| `nrf i2c read 0x74 0x00 4` | Read 4 bytes from register 0x00 of device 0x74 |
| `nrf i2c write 0x74 0xFD 0x0B` | Write: first byte is the register, then the data |
| `nrf i2c init P0.26 P0.06` | Set up I2C on SCL/SDA pins (`P0.26` or `26`) if the keyboard has not |
| `nrf gpio P1.04` | Level of one pin (`P1.04`, `1.04` or `36` = port × 32 + pin) |
| `nrf wdt` | Hardware watchdog: timeout, feed count, whether the last reset came from it. `nrf wdt test` hangs the chip on purpose: it must reset after about 8 s |
| `nrf clear` | Reset every counter (`nrf ble`, `lat`, `usb`, `hid`) to measure again from zero; the log stays (`dmesg -c` clears it) |
| `nrf dfu` | Restart into the UF2 bootloader (its USB drive appears), no key needed |
| `nrf reboot` | Restart normally (the QMK EEPROM is written back; bonds and settings are kept) |
| `nrf off` | Power off now (System OFF), also on USB power: the platform switches the LEDs off and goes off once every key is released; without a QMK app (safe mode), or if QMK does not within 5 s, the core powers off itself. A key (or plugging USB in) wakes the keyboard. In every build |
| `nrf settings` | List the stored settings (key, size) and the partition. Keys this firmware does not use (left by an older one: renamed, resized, an unknown subtree) are removed at boot by themselves (log `removed the unused setting ...`). `nrf settings delete <key>` removes one (e.g. a stale key an older firmware left; applies after `nrf reboot`). `nrf settings erase yes` **erases them all** and restarts: every bond (BLE hosts, dongle), the QMK EEPROM (VIA keymap, RGB...) and the chosen profile; hosts must forget the keyboard and pair again. Without `yes` it only explains |
| `devmem 0x400034C4` | Read any register (here the I2C error source) |
| `kernel thread stacks` | How much of each thread's stack was ever used (`qmk`: the keymap's, `NRF_QMK_STACK_SIZE`). Development builds only |
| `kernel uptime`, `kernel reboot cold` | Time since boot, restart |

## Printing from your keymap

Anything QMK prints goes to the same log, so it shows up live in the console and in `dmesg`:

- `rules.mk`: `CONSOLE_ENABLE = yes`, then use `uprintf("...")`. For `dprintf("...")`, also turn on `debug_enable = true` (e.g. in `keyboard_post_init_user()`).
- Without `CONSOLE_ENABLE`, write a line directly:

```c
#include "nrf_core.h"

static const char msg[] = "caps lock on\n";
nrf_core->log_write(msg, sizeof(msg) - 1);
```

QMK Toolbox / `qmk console` are not needed and do not see this log; use the serial console instead.

## Common situations

| Symptom | What to look at |
|---------|-----------------|
| Keyboard stopped typing after a crash, but the console still works | `nrf status` shows **safe mode**: the keymap crashed 3 times in a row and is no longer started. `dmesg` shows why (`QMK app fault` or `QMK app not responding`). Fix the keymap and flash it (double-tap reset). A plain reset does not clear safe mode; flashing or fully removing power (USB **and** battery) does |
| Keyboard restarted by itself | `dmesg`: the end of the previous run is still there. `nrf wdt` tells you whether the watchdog reset it |
| LEDs / OLED / other I2C device dead | `nrf i2c scan` (the device's address must answer), then `nrf i2c dump`. A device that does not answer does not slow typing down: failed I2C transfers are retried every 1–8 s |
| BLE drops or does not connect | `dmesg` around the `connected` / `disconnected (0x..)` lines, and `nrf ble`. `security failed` after forgetting a host on one side: forget the keyboard on the computer / phone too and pair again |
| A new computer / phone does not find the keyboard | The current profile already has a host: a paired profile advertises for its host only (`advertising (profile N, to its bonded host only)`) and other devices do not list it. Pick a free profile or clear this one with `BT_UNPR` |
| A phone does not reconnect when its profile is picked again | Some phones (an Android phone tried) do not wait for the keyboard after it left them for another profile: connect from the phone's Bluetooth settings. iPhone and macOS reconnect by themselves |
| LEDs stay on / go off too early | On battery the RGB / LED matrix goes off after `NRF_LED_TIMEOUT_BATTERY_MS` (2 min) unused, on USB power after the keyboard's `RGB_MATRIX_TIMEOUT`; the keyboard idles meanwhile (`nrf lat`: `Woke from idle` grows). Needs `rgb_matrix.sleep` |
| Keys typed twice | `nrf lat`: `Pressed again < 30 ms after release` above 0 means bounces longer than the debounce get through (the keys are listed by row,col): raise `debounce` in `keyboard.json` (e.g. 5 -> 7 ms) |
| Keys lag or go missing | `nrf clear`, type 20 keys, `nrf lat`: which part is slow (debounce + keymap, or radio / USB) and whether reports waited an extra slot or were not delivered; `nrf lat watch` shows it key by key. `nrf hid`: dropped reports |
| Wireless link drops, keys lag or repeat | Keyboard: `nrf radio` and `dmesg` (`poor second`, `before the drop`). Dongle console: `nrf radio`, `dmesg`. Drops with reason 0x08 in bursts and a band of bad channels: Wi‑Fi or a USB 3 port / hub next to the dongle. A rear PC port (behind the metal case) is the usual cause: use a front port or a USB extension cable on the desk. The dongle also leaves bad channels out by itself (`left out ...` in its log, `off` in its `nrf radio`) and, while the link is poor, has the keyboard answer every 20 ms instead of 100 ms (`Link guard`) |
| Dongle does not pair or is slow | Keyboard: `nrf ble` (`dongle  none yet, waiting for one to pair` while waiting; once connected `meet every 1.0 ms (LLPM, dongle only)`, `PHY 2M`). Dongle console: `nrf link`, and its log: `too far` (bring the keyboard within ~1 m), `this dongle has one` (hold its button 3 s), `this dongle is for ... only` (a dongle built with `NRF_DONGLE_LOCK` for another keyboard) |
| VIA lists the keyboard over the dongle but does not react | The keyboard is off or away: the dongle removes its VIA (raw HID) interface after 30 s without a keyboard (dongle `nrf status`), so VIA stops listing it; it comes back when the keyboard connects |
| Plugged into USB, keys do not type for a while | `dmesg`: `Remote wakeup feature not enabled or not suspended` on every key means the core believed the computer asleep; `the suspend flag said otherwise: corrected` means it noticed and fixed it (`nrf usb` counts it) |
| BLE host lost while USB is plugged in | Expected: while the keyboard types over USB the wireless link is off (`nrf ble`: `off while typing over USB`): at once with automatic output, 5 s after `OU_USB`. `nrf status` shows the output and whether it is automatic or chosen by a key (`OU_AUTO` goes back to automatic). Pick the profile or the dongle again to reconnect |
| Typing over USB stops for a moment | `nrf usb`: count and time of bus resets and suspends |
| Battery % looks wrong | `nrf battery read` (voltage at the pin and at the battery); check the divider values in `config.h` |
| Not charging | `nrf battery` (charger lines); `NRF_CHARGER_*` pins in `config.h` |

## Reporting a problem

Paste the full `dmesg` output and the output of `nrf status` together with the commands that match the problem (`nrf ble`, `nrf usb`, `nrf i2c dump`…). Say what you did just before it happened.
