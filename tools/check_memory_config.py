#!/usr/bin/env python3
"""Keeps the Tab5's internal RAM from sliding back (the sim cannot measure the real heap, so this checks what decides it).

1. tab5/sdkconfig.defaults must keep CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL small. At the old 16384 every LVGL object, label and font
   cache landed in the 300 KB of internal RAM and the unit had 6 KB free, too little for the camera (Wake when someone is near, Auto theme).
2. With a serial capture of a PADDY_MEM_SOAK firmware (the memsoak: lines), every screen must show at least FLOOR bytes of free internal
   RAM and the 50 theme and screen cycles must end within 1 KB of where they started.

    python3 tools/check_memory_config.py                   # the config check, as in make test
    python3 tools/check_memory_config.py soak.txt [floor]  # plus a real capture
"""
import re
import sys

FLOOR = 25000
cfg = open("tab5/sdkconfig.defaults").read()
m = re.findall(r"^CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=(\d+)", cfg, re.M)
bad = []
if not m or int(m[-1]) > 2048:
    bad.append(f"CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL is {m[-1] if m else 'unset (16384)'}; it must be 2048 or less so LVGL's small allocations go to PSRAM")
if len(sys.argv) > 1:
    floor = int(sys.argv[2]) if len(sys.argv) > 2 else FLOOR
    rows = re.findall(r"memsoak: (.+?)\s+internal (\d+) largest (\d+)", open(sys.argv[1], errors="replace").read())
    rows = [(n.strip(), int(i)) for n, i, _ in rows if not n.startswith("boot+3s")]
    if not rows:
        bad.append("no memsoak lines in the capture")
    for n, i in rows:
        if i < floor:
            bad.append(f"{n}: {i} bytes free internal, under {floor}")
    cyc = [i for n, i in rows if n.startswith("cycle ")]
    if len(cyc) >= 2 and abs(cyc[-1] - cyc[0]) > 1024:
        bad.append(f"leak: free internal went from {cyc[0]} to {cyc[-1]} over the cycles")
    if rows:
        print(f"{len(rows)} readings, lowest {min(i for _, i in rows)} bytes free internal")
for b in bad:
    print("FAIL:", b)
if bad:
    sys.exit(1)
print("ok")
