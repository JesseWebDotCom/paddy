#!/usr/bin/env python3
"""Tests for scripts/build-pitch.py: the check passes on the repository, and fails when README.md, the home page or the source drift apart.

Each drift case works on a copy of the files in a temporary folder, so the repository is never edited. Usage: python3 scripts/test_build_pitch.py
"""

import importlib.util
import shutil
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
spec = importlib.util.spec_from_file_location("build_pitch", HERE / "build-pitch.py")
bp = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bp)
P = bp.P


def run_case(name, mutate, expect_fail):
    tmp = Path(tempfile.mkdtemp(prefix="paddy-pitch-test-"))
    saved = (bp.README, bp.INDEX, bp.HERO, P.PITCH, P.CLIENTS)
    try:
        copies = {}
        for key, src in (("readme", bp.README), ("index", bp.INDEX), ("hero", bp.HERO), ("pitch", P.PITCH), ("clients", P.CLIENTS)):
            copies[key] = tmp / (key + "-" + src.name)
            shutil.copy(src, copies[key])
        mutate(copies)
        bp.README, bp.INDEX, bp.HERO, P.PITCH, P.CLIENTS = copies["readme"], copies["index"], copies["hero"], copies["pitch"], copies["clients"]
        problems = bp.check(None)
    finally:
        bp.README, bp.INDEX, bp.HERO, P.PITCH, P.CLIENTS = saved
        shutil.rmtree(tmp, ignore_errors=True)
    ok = bool(problems) == expect_fail
    print("%s %s%s" % ("ok  " if ok else "FAIL", name, "" if ok else " (problems: %s)" % problems))
    return ok


def edit(path, old, new):
    t = path.read_text(encoding="utf-8")
    assert old in t, old
    path.write_text(t.replace(old, new, 1), encoding="utf-8")


def main():
    tagline = P.parse()["tagline"]
    cases = [
        ("repository agrees with the source", lambda c: None, False),
        ("README tagline edited by hand", lambda c: edit(c["readme"], tagline, "A screen for a printer."), True),
        ("README description edited by hand", lambda c: edit(c["readme"], "Runs on your own network.", "Runs on your network, mostly."), True),
        ("source description changed, README not rebuilt", lambda c: edit(c["pitch"], "Runs on your own network.", "Runs on your network, mostly."), True),
        ("home page hero hard-codes the tagline", lambda c: edit(c["hero"], "{{tagline}}", tagline), True),
        ("home page hero loses a placeholder", lambda c: edit(c["hero"], "{{description}}", ""), True),
        ("docs home block edited by hand", lambda c: edit(c["index"], "## Why we made it", "## Why"), True),
        ("clients table edited in the docs home", lambda c: edit(c["index"], "| Untested | [Web app](", "| Tested | [Web app]("), True),
    ]
    results = [run_case(*c) for c in cases]
    if not all(results):
        print("build-pitch tests failed", file=sys.stderr)
        return 1
    print("build-pitch tests passed (%d cases)" % len(results))
    return 0


if __name__ == "__main__":
    sys.exit(main())
