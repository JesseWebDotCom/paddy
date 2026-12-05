#!/usr/bin/env python3
"""Rebuilds internal/hms/errors.json.gz from Bambu Lab's public error list.

Run only when you want newer messages: python3 tools/mkhms.py
Paddy itself never downloads anything. The file is built into the program.
Source: https://e.bambulab.com/query.php?lang=en  (English text, Bambu Lab's).
"""
import gzip, json, os, urllib.request

URL = "https://e.bambulab.com/query.php?lang=en"
OUT = os.path.join(os.path.dirname(__file__), "..", "internal", "hms", "errors.json.gz")

data = json.load(urllib.request.urlopen(URL, timeout=60))["data"]
table = {}
for group in ("device_error", "device_hms"):
    for e in data[group]["en"]:
        text = e["intro"].strip()
        if text:
            table[e["ecode"].upper()] = text
raw = json.dumps(table, separators=(",", ":"), sort_keys=True).encode()
with open(OUT, "wb") as f:
    f.write(gzip.compress(raw, 9, mtime=0))
print(len(table), "messages,", os.path.getsize(OUT), "bytes")
