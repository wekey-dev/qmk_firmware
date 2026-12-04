# nrf platform changes to upstream QMK files

Upstream QMK files that the nrf platform changes, compared with `qmk/master` (`keyboards/` left out). These are the files that can conflict when the nrf platform is rebased onto a newer `qmk/master`. All changes only add lines; nothing upstream is removed.

Compared against merge base `261e936c14` (qmk/master, 2026-11-26).

| File | Lines | What changes |
|---|---|---|
| `builddefs/common_features.mk` | +4 | `PLATFORM=NRF`: EEPROM is a custom driver (`platforms/nrf/eeprom_nrf_core.c`, emulated by the core) |
| `data/schemas/definitions.jsonschema` | +4 | Pin names `P0_xx` / `P1_xx` accepted |
| `data/schemas/keyboard.jsonschema` | +3 | Processors `nrf52833`, `nrf52840`; bootloader `nrf-core` |
| `lib/python/qmk/constants.py` | +3 | `NRF_PROCESSORS`; both chips map to bootloader `nrf-core` |
| `lib/python/qmk/info.py` | +15 −1 | `nrf_processor_rules()`: platform `NRF52`, platform key `nrf`, protocol `nrf_core` |
| `lib/python/qmk/cli/generate/keyboard_h.py` | +4 −1 | On `nrf`, keyboard keycodes start at `QK_KB_8` (`QK_KB_0..7` are the platform's VIA names) |
| `quantum/quantum.c` | +8 | `process_record_nrf()` called after `process_record_kb()`, under `PROTOCOL_NRF` |

Check the list after a rebase with:

```sh
git diff --diff-filter=M --stat $(git merge-base qmk/master HEAD) HEAD -- . ':!keyboards'
```
