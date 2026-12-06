#!/usr/bin/env python3
"""Tests for tools/check_installer.py, on small made-up images (no ESP-IDF and no real firmware needed)."""
import hashlib
import json
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_installer as ci  # noqa: E402

CSV = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tab5", "partitions.csv")


def entry(name, typ, sub, off, size):
    return ci.PT_MAGIC + bytes([typ, sub]) + struct.pack("<II", off, size) + name.encode().ljust(16, b"\0") + b"\0" * 4


def app(version):
    h = b"\xe9" + b"\0" * 0x1f  # image header 24 bytes, first segment header 8 bytes
    d = struct.pack("<I", ci.APP_DESC_MAGIC) + b"\0" * 12 + version.encode().ljust(32, b"\0")
    return h + d


def image(table, version="abc1234", ota0=0x20000):
    img = bytearray(0x20000 + 0x400)
    for i, e in enumerate(table):
        img[ci.PT_OFFSET + 32 * i:ci.PT_OFFSET + 32 * i + 32] = entry(*e)
    a = app(version)
    img[ota0:ota0 + len(a)] = a
    return bytes(img)


GOOD = [("nvs", 1, 2, 0x9000, 0x6000), ("otadata", 1, 0, 0xf000, 0x2000), ("phy_init", 1, 1, 0x11000, 0x1000),
        ("ota_0", 0, 0x10, 0x20000, 6 << 20), ("ota_1", 0, 0x11, 0x620000, 6 << 20)]
OLD = [("nvs", 1, 2, 0x9000, 0x6000), ("phy_init", 1, 1, 0xf000, 0x1000), ("factory", 0, 0, 0x10000, 6 << 20)]


class Installer(unittest.TestCase):
    def make(self, img, manifest=None, sha=None, size=None):
        d = tempfile.mkdtemp()
        with open(os.path.join(d, "paddy-tab5.bin"), "wb") as f:
            f.write(img)
        m = {"name": "x", "version": "abc1234", "builds": [{"chipFamily": "ESP32-P4", "parts": [{"path": "paddy-tab5.bin", "offset": 0}]}]}
        m.update(manifest or {})
        with open(os.path.join(d, "manifest.json"), "w") as f:
            json.dump(m, f)
        with open(os.path.join(d, "paddy-tab5.sha256"), "w") as f:
            f.write((sha or hashlib.sha256(img).hexdigest()) + "  paddy-tab5.bin\n")
        return d

    def test_good_image_passes(self):
        self.assertEqual(ci.check(self.make(image(GOOD)), CSV), [])

    def test_the_csv_in_the_repo_matches_the_good_table(self):
        self.assertEqual({t[0]: t for t in ci.parse_csv(CSV)}, {t[0]: t for t in GOOD})

    def test_old_image_without_update_slots_is_refused(self):
        bad = ci.check(self.make(image(OLD, ota0=0x10000)), CSV)
        self.assertTrue(any("otadata" in b for b in bad) and any("ota_1" in b for b in bad), bad)
        self.assertTrue(any("factory" in b for b in bad), bad)

    def test_checksum_mismatch_is_refused(self):
        bad = ci.check(self.make(image(GOOD), sha="0" * 64), CSV)
        self.assertTrue(any("sha256" in b for b in bad), bad)

    def test_manifest_size_and_hash_are_checked_when_present(self):
        img = image(GOOD)
        self.assertTrue(any("bytes" in b for b in ci.check(self.make(img, {"size": len(img) + 1}), CSV)))
        self.assertTrue(any("sha256" in b for b in ci.check(self.make(img, {"sha256": "1" * 64}), CSV)))
        self.assertEqual(ci.check(self.make(img, {"size": len(img), "sha256": hashlib.sha256(img).hexdigest()}), CSV), [])

    def test_not_a_merged_image_is_refused(self):
        bad = ci.check(self.make(b"\xe9" + b"\0" * 0x30000), CSV)
        self.assertTrue(any("merged" in b for b in bad), bad)

    def test_dirty_or_unversioned_build_is_refused(self):
        self.assertTrue(ci.check(self.make(image(GOOD, "abc1234-dirty"), {"version": "abc1234-dirty"}), CSV))
        self.assertTrue(ci.check(self.make(image(GOOD, "dev"), {"version": "dev"}), CSV))

    def test_manifest_version_must_match_the_image(self):
        bad = ci.check(self.make(image(GOOD, "abc1234"), {"version": "0.3.1"}), CSV)
        self.assertTrue(any("does not match the version" in b for b in bad), bad)

    def test_layout_that_differs_from_the_csv_is_refused(self):
        t = list(GOOD)
        t[3] = ("ota_0", 0, 0x10, 0x20000, 4 << 20)
        self.assertTrue(any("differs" in b for b in ci.check(self.make(image(t)), CSV)))

    def test_source_check_wants_a_commit_that_exists(self):
        bad = ci.check(self.make(image(GOOD, "0123456"), {"version": "0123456"}), CSV, source=True)
        self.assertTrue(any("not in this repository" in b for b in bad), bad)

    def test_missing_files_are_reported_not_raised(self):
        d = tempfile.mkdtemp()
        self.assertTrue(ci.check(d, CSV))


if __name__ == "__main__":
    unittest.main()
