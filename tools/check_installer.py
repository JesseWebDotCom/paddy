#!/usr/bin/env python3
"""Checks the browser-installer image in docs/firmware before it is published.

  python3 tools/check_installer.py            checks the image, the checksum file and the manifest; exit 1 on any problem
  python3 tools/check_installer.py --source   also checks, with git, that no firmware source changed since the image was built
  python3 tools/check_installer.py --advisory prints the problems but exits 0 (used by `make test`, so a stale image is
                                              reported without blocking the other tests; scripts/release.sh runs it strict)

What it proves, using only Python 3 (no ESP-IDF needed):
  - paddy-tab5.sha256 and the size/sha256 fields of manifest.json (when present) match the .bin
  - the manifest points at paddy-tab5.bin at offset 0 (a merged image of the whole flash)
  - the partition table inside the image has otadata, ota_0 and ota_1 (so the Tab5 can update itself), matches
    tab5/partitions.csv, and has no factory slot
  - an app with a version string sits at ota_0; the string is the short git commit of the build, with no "-dirty"
  - the manifest version equals the version inside the image
  - with --source: that commit is in this repository and no file the firmware is built from has changed since
The firmware itself is built with tab5/build.sh (needs ESP-IDF). This script never builds or fakes an image.
"""
import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PT_OFFSET = 0x8000          # where the partition table sits in a merged ESP32-P4 image
PT_MAGIC = b"\xaa\x50"
APP_DESC_MAGIC = 0xABCD5432
# Everything the firmware is compiled from. A change here after the image was built means the image is stale.
SOURCE_PATHS = ["tab5/main", "tab5/components", "tab5/bsp_override", "tab5/partitions.csv", "tab5/sdkconfig.defaults",
                "tab5/CMakeLists.txt"]
SUBTYPES_APP = {0x00: "factory", 0x10: "ota_0", 0x11: "ota_1"}
SUBTYPES_DATA = {0x00: "ota", 0x01: "phy", 0x02: "nvs"}


def parse_table(img):
    """Returns [(name, type, subtype, offset, size)] read from the partition table in a merged image."""
    out = []
    for i in range(0, 0x1000, 32):
        e = img[PT_OFFSET + i:PT_OFFSET + i + 32]
        if len(e) < 32 or e[:2] != PT_MAGIC:
            break
        typ, sub, off, size = e[2], e[3], *struct.unpack("<II", e[4:12])
        out.append((e[12:28].split(b"\0")[0].decode("ascii", "replace"), typ, sub, off, size))
    return out


def parse_csv(path):
    """Reads tab5/partitions.csv. Entries with no offset get the next free one (aligned like ESP-IDF does)."""
    rows, nxt = [], 0x9000
    with open(path) as f:
        lines = f.readlines()
    for line in lines:
        line = line.split("#")[0].strip()
        if not line:
            continue
        f = [x.strip() for x in line.split(",")]
        name, typ, sub, off, size = f[:5]
        typ = {"app": 0, "data": 1}[typ]
        sub = {"nvs": 2, "phy": 1, "ota": 0, "factory": 0, "ota_0": 0x10, "ota_1": 0x11}[sub]
        mult = {"K": 1024, "M": 1024 * 1024}.get(size[-1:].upper(), 1)
        size = int(size.rstrip("KkMm") or 0, 0) * mult
        if off:
            off = int(off, 0)
        else:
            align = 0x10000 if typ == 0 else 0x1000
            off = (nxt + align - 1) // align * align
        rows.append((name, typ, sub, off, size))
        nxt = off + size
    return rows


def app_version(img, offset):
    """Returns the version string of the app image at offset, or None."""
    if len(img) < offset + 0x50 or img[offset] != 0xE9:
        return None
    if struct.unpack_from("<I", img, offset + 0x20)[0] != APP_DESC_MAGIC:
        return None
    return img[offset + 0x30:offset + 0x50].split(b"\0")[0].decode("ascii", "replace")


def git(*args):
    return subprocess.run(["git", "-C", ROOT, *args], capture_output=True, text=True)


def check(fw_dir, csv_path, source=False):
    """Returns a list of plain-language problems; an empty list means the installer image is fit to publish."""
    bad = []
    mpath = os.path.join(fw_dir, "manifest.json")
    try:
        with open(mpath) as f:
            man = json.load(f)
    except (OSError, ValueError) as e:
        return ["manifest.json cannot be read: %s" % e]
    parts = [p for b in man.get("builds", []) for p in b.get("parts", [])]
    if len(parts) != 1 or parts[0].get("path") != "paddy-tab5.bin" or parts[0].get("offset") != 0:
        bad.append("manifest.json must list one part, paddy-tab5.bin at offset 0 (the merged whole-flash image)")
    binp = os.path.join(fw_dir, "paddy-tab5.bin")
    try:
        with open(binp, "rb") as f:
            img = f.read()
    except OSError as e:
        return bad + ["paddy-tab5.bin cannot be read: %s" % e]
    sha = hashlib.sha256(img).hexdigest()

    shap = os.path.join(fw_dir, "paddy-tab5.sha256")
    try:
        with open(shap) as f:
            want = f.read().split()[0].lower()
        if want != sha:
            bad.append("paddy-tab5.sha256 says %s... but the image is %s..." % (want[:12], sha[:12]))
    except (OSError, IndexError):
        bad.append("paddy-tab5.sha256 is missing or empty")
    if "size" in man and man["size"] != len(img):
        bad.append("manifest.json says the image is %s bytes but it is %d" % (man["size"], len(img)))
    if "sha256" in man and str(man["sha256"]).lower() != sha:
        bad.append("manifest.json sha256 does not match the image")

    table = parse_table(img)
    names = {t[0]: t for t in table}
    if not table:
        bad.append("the image has no partition table at 0x8000, so it is not a merged full-flash image (build it with tab5/build.sh)")
    else:
        for need in ("otadata", "ota_0", "ota_1"):
            if need not in names:
                bad.append("the image has no %s partition: a Tab5 flashed from it cannot update itself over Wi-Fi" % need)
        if "factory" in names:
            bad.append("the image has a factory partition (an old layout); the partition table must match tab5/partitions.csv")
        try:
            src = {t[0]: t for t in parse_csv(csv_path)}
            if names != src:
                bad.append("the partition table in the image differs from tab5/partitions.csv: the image was built from an older layout")
        except (OSError, KeyError, ValueError) as e:
            bad.append("tab5/partitions.csv cannot be compared: %s" % e)

    ver = None
    slot = names.get("ota_0") or names.get("factory")
    if slot:
        ver = app_version(img, slot[3])
        if not ver:
            bad.append("no app (with a version string) was found at the %s slot" % slot[0])
    if ver:
        if ver.endswith("-dirty") or ver in ("dev", "") or not re.fullmatch(r"[0-9a-f]{7,40}|\d+\.\d+\.\d+.*", ver):
            bad.append("the image version is %r: build from a clean checkout so it is a git commit or a release number" % ver)
        if man.get("version") != ver:
            bad.append("manifest.json version %r does not match the version inside the image %r" % (man.get("version"), ver))
        if source:
            if re.fullmatch(r"[0-9a-f]{7,40}", ver):
                if git("cat-file", "-e", ver + "^{commit}").returncode != 0:
                    bad.append("the commit %s the image was built from is not in this repository" % ver)
                else:
                    d = git("diff", "--name-only", ver, "--", *SOURCE_PATHS)
                    files = [x for x in d.stdout.split() if x]
                    if files:
                        shown = ", ".join(files[:4]) + (" and %d more" % (len(files) - 4) if len(files) > 4 else "")
                        bad.append("firmware source changed after the image was built (%s): rebuild with tab5/build.sh" % shown)
            else:
                bad.append("the image version %r is not a git commit, so it cannot be compared with the source" % ver)
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--source", action="store_true", help="also compare the image with the firmware source in git")
    ap.add_argument("--advisory", action="store_true", help="print problems but exit 0")
    ap.add_argument("--dir", default=os.path.join(ROOT, "docs", "firmware"))
    ap.add_argument("--partitions", default=os.path.join(ROOT, "tab5", "partitions.csv"))
    a = ap.parse_args()
    bad = check(a.dir, a.partitions, a.source)
    if not bad:
        print("installer image OK")
        return 0
    head = "Installer image NOT ready to publish" if not a.advisory else "NOTE, installer image is not ready to publish (a release will refuse it)"
    print(head + ":")
    for b in bad:
        print("  - " + b)
    print("Rebuild and commit it: IDF_PATH=<ESP-IDF 5.5.4> bash tab5/build.sh (see TAB5.md, Release image).")
    return 0 if a.advisory else 1


if __name__ == "__main__":
    sys.exit(main())
