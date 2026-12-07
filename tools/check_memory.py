#!/usr/bin/env python3
"""Fails when the Tab5's free internal RAM at its last boot is under the floor (20 KB by default).

The boot report (/api/tab5/boots on the Paddy server) carries free_internal and free_psram. A new screen, font size or task that takes
internal RAM shows up here after the install. Usage:

    PADDY_DATA=<data folder with the pin> python3 tools/check_memory.py [host:port] [floor_bytes]
"""
import json
import os
import sys
import urllib.request
import http.cookiejar

host = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1:8090"
floor = int(sys.argv[2]) if len(sys.argv) > 2 else 20000
pin = open(os.path.join(os.environ.get("PADDY_DATA", "paddy-data"), "pin")).read().strip()
jar = http.cookiejar.CookieJar()
op = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(jar))
req = urllib.request.Request(f"http://{host}/api/login", data=json.dumps({"pin": pin}).encode(), headers={"X-Paddy": "1", "Content-Type": "application/json"})
op.open(req).read()
boots = json.load(op.open(f"http://{host}/api/tab5/boots"))["boots"]
last = boots[-1]
free = last.get("free_internal", 0)
print(f"version {last.get('version')} boot {last.get('boots')}: free internal {free} bytes, free PSRAM {last.get('free_psram')}")
if free < floor:
    print(f"FAIL: free internal RAM is under {floor} bytes. Find what took it (a new font size, a screen built at boot, a task stack) and move it to PSRAM or shrink it.")
    sys.exit(1)
print("ok")
