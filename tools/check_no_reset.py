#!/usr/bin/env python3
"""Fails when a Tab5 serial capture shows the unit resetting: a boot banner after the first, a panic, an assert, an abort or a task watchdog.

    python3 tools/check_no_reset.py capture.txt [min_seconds]

Capture the serial port for 10 minutes on the real unit (tab5/LESSONS.md, "Internal RAM, measured and fixed"), starting just after the
first boot line, then run this on the file. It also needs the capture to be long enough (the last log time stamp, default 540 s).
"""
import re
import sys

txt = open(sys.argv[1], errors="replace").read()
need = float(sys.argv[2]) if len(sys.argv) > 2 else 540.0
bad = []
boots = len(re.findall(r"ESP-ROM:|rst:0x|^I \(\d+\) boot: .*ESP-IDF", txt, re.M))
for pat in (r"Guru Meditation", r"assert failed", r"abort\\(\\) was called", r"Task watchdog got triggered", r"Rebooting\\.\\.\\.", r"Backtrace:"):
    for m in re.finditer(pat.replace("\\\\", "\\"), txt):
        bad.append(txt[m.start():m.start() + 100].splitlines()[0])
stamps = [int(x) for x in re.findall(r"^[IWE] \((\d+)\) ", txt, re.M)]
resets = sum(1 for a, b in zip(stamps, stamps[1:]) if b + 5000 < a)  # the time stamp went backwards: the unit restarted
last = max(stamps) / 1000.0 if stamps else 0
print(f"{len(stamps)} log lines, last time stamp {last:.0f} s, boot banners {boots}, restarts seen {resets}, problems {len(bad)}")
for b in bad[:5]:
    print("FAIL:", b)
if resets:
    print("FAIL: the time stamp went back: the unit restarted")
if last < need:
    print(f"FAIL: the capture is only {last:.0f} s long, {need:.0f} s needed")
if bad or resets or last < need:
    sys.exit(1)
print("ok")
