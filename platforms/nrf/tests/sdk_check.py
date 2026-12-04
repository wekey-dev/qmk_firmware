#!/usr/bin/env python3
# Copyright 2026 Uy Bui
# SPDX-License-Identifier: GPL-2.0-or-later
"""The nrf_sdk subset in platforms/nrf/sdk fits together and, given the
nrf_sdk source repository, matches it.

Always:  NRF_CORE_ABI_HASH (nrf_core_abi_hash.h, <soc>/sdk.mk) is the hash of
         the nrf_core_api.h next to it (an edit by hand, or half an update,
         gives images the core refuses), and <soc>/memory.ld holds the regions
         <soc>/sdk.mk names.
--core:  nrf_core_api.h is the core's include/nrf_core_api.h, and the QMK
         regions are those of its devicetree (apps/keyboard/boards/
         <soc>_layout.dtsi: qmk_partition, qmk_sram).

Usage: sdk_check.py [--core <nrf_sdk source repository>]
"""
import argparse
import hashlib
import re
import sys
from pathlib import Path

SDK = Path(__file__).resolve().parent.parent / "sdk"
SOCS = ("nrf52840", "nrf52833")
FIX = "update nrf_sdk (in its source repository: docker/run.sh sdk) and commit it"

errors = []


def fail(msg):
    errors.append(msg)


def read(path):
    try:
        return path.read_text()
    except OSError as e:
        fail(f"{path}: {e.strerror}")
        return ""


def one(pattern, text, where):
    m = re.search(pattern, text, re.M)
    if not m:
        fail(f"{where}: no match for {pattern!r}")
    return m


def memory_ld(soc):
    """{'APP_FLASH': (origin, length), 'APP_RAM': ...} of <soc>/memory.ld"""
    text = read(SDK / soc / "memory.ld")
    regions = {}
    for name in ("APP_FLASH", "APP_RAM"):
        m = one(rf"^\s*{name}\s*\([a-z]+\)\s*:\s*ORIGIN\s*=\s*(\w+),\s*LENGTH\s*=\s*(\w+)", text,
                f"{soc}/memory.ld")
        if m:
            regions[name] = (int(m[1], 0), int(m[2], 0))
    return regions


def check_sdk():
    api = (SDK / "nrf_core_api.h").read_bytes()
    want = "0x" + hashlib.sha256(api).hexdigest()[:8]

    m = one(r"^#define NRF_CORE_ABI_HASH (0x[0-9a-f]{8})u$", read(SDK / "nrf_core_abi_hash.h"),
            "nrf_core_abi_hash.h")
    if m and m[1] != want:
        fail(f"nrf_core_abi_hash.h: {m[1]}, but nrf_core_api.h hashes to {want}")

    for soc in SOCS:
        mk = read(SDK / soc / "sdk.mk")
        m = one(r"^NRF_CORE_SDK_ABI_HASH := (\S+)$", mk, f"{soc}/sdk.mk")
        if m and m[1] != want:
            fail(f"{soc}/sdk.mk: ABI hash {m[1]}, but nrf_core_api.h hashes to {want}")
        ld = memory_ld(soc)
        for var, region in (("QMK_FLASH", "APP_FLASH"), ("QMK_RAM", "APP_RAM")):
            m = one(rf"^NRF_CORE_SDK_{var} := (\w+) (\w+)$", mk, f"{soc}/sdk.mk")
            if m and region in ld and (int(m[1], 0), int(m[2], 0)) != ld[region]:
                fail(f"{soc}: sdk.mk {var} {m[1]} {m[2]}, memory.ld {region} "
                     f"{ld[region][0]:#x} {ld[region][1]:#x}")


def dt_number(s):
    m = re.fullmatch(r"DT_SIZE_K\((\d+)\)", s)
    return int(m[1]) * 1024 if m else int(s, 0)


def check_core(core):
    if (core / "include" / "nrf_core_api.h").read_bytes() != (SDK / "nrf_core_api.h").read_bytes():
        fail(f"nrf_core_api.h differs from {core}/include/nrf_core_api.h")

    for soc in SOCS:
        where = f"{core}/apps/keyboard/boards/{soc}_layout.dtsi"
        dts = read(Path(where))
        ld = memory_ld(soc)
        for label, region in (("qmk_partition", "APP_FLASH"), ("qmk_sram", "APP_RAM")):
            m = one(rf"^\s*{label}:[^{{]*\{{[^}}]*?\breg = <(\S+) (\S+)>;", dts, where)
            if m and region in ld:
                core_region = (dt_number(m[1]), dt_number(m[2]))
                if core_region != ld[region]:
                    fail(f"{soc}: core {label} {core_region[0]:#x} {core_region[1]:#x}, "
                         f"memory.ld {region} {ld[region][0]:#x} {ld[region][1]:#x}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--core", type=Path, help="the nrf_sdk source repository")
    args = ap.parse_args()

    check_sdk()
    if args.core:
        check_core(args.core)
    if errors:
        for e in errors:
            print(f"sdk_check: {e}", file=sys.stderr)
        print(f"sdk_check: {FIX}", file=sys.stderr)
        return 1
    print("sdk_check: ok" + (f" (matches {args.core})" if args.core else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
