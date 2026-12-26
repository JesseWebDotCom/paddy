#!/usr/bin/env python3
"""Rebuilds internal/hms/errors.json.gz from Bambu Lab's public error list.

Run only when you want newer messages: python3 tools/mkhms.py
Paddy itself never downloads anything. The file is built into the program.
Source: https://e.bambulab.com/query.php?lang=en  (English text, Bambu Lab's).

Bambu words some messages differently for each printer, and lists codes per model that the general list lacks. The file holds the general
list under "" and, under each model's serial number prefix, only the entries that differ.
"""
import gzip, json, os, urllib.request

URL = "https://e.bambulab.com/query.php?lang=en"
OUT = os.path.join(os.path.dirname(__file__), "..", "internal", "hms", "errors.json.gz")
MODELS = ["00M", "03W", "01P", "01S", "039", "030", "094"]  # X1C, X1E, P1S, P1P, A1, A1 mini, H2D


def fetch(url):
    req = urllib.request.Request(url, headers={"User-Agent": "paddy-mkhms"})
    data = json.load(urllib.request.urlopen(req, timeout=60))["data"]
    table = {}
    for group in ("device_error", "device_hms"):
        for e in data[group]["en"]:
            text = e["intro"].strip()
            if text:
                table[e["ecode"].upper()] = text
    return table


general = fetch(URL)
out = {"": general}
for m in MODELS:
    out[m] = {k: v for k, v in fetch(URL + "&d=" + m).items() if general.get(k) != v}
raw = json.dumps(out, separators=(",", ":"), sort_keys=True).encode()
with open(OUT, "wb") as f:
    f.write(gzip.compress(raw, 9, mtime=0))
print(len(general), "general messages,", {m: len(out[m]) for m in MODELS}, os.path.getsize(OUT), "bytes")
