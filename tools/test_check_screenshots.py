#!/usr/bin/env python3
"""Tests for tools/check_screenshots.py: it must fail for each way a screenshot can be wrong and pass for a good tree."""
import hashlib
import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("check_screenshots", Path(__file__).with_name("check_screenshots.py"))
cs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cs)


def tree(root, sim=("tab5-idle.png",), web=("web-idle.png",), md="", extra_sources=None, alts=None, caps=None):
    img = Path(root) / "docs" / "img"
    img.mkdir(parents=True)
    (Path(root) / "docs" / "user").mkdir(parents=True)
    src = {cs.SIM: {}, cs.WEB: {}}
    for names, key in ((sim, cs.SIM), (web, cs.WEB)):
        for n in names:
            b = ("picture " + n).encode()
            (img / n).write_bytes(b)
            src[key][n] = hashlib.sha256(b).hexdigest()
    if extra_sources:
        extra_sources(src, img)
    (img / "sources.json").write_text(json.dumps(src))
    a = alts if alts is not None else {n: ("Tab5: x" if n.startswith("tab5") else "Web app: x") for n in list(sim) + list(web)}
    (img / "alt.json").write_text(json.dumps(a))
    (img / "captions.json").write_text(json.dumps(caps if caps is not None else {n: "A caption." for n in list(sim) + list(web)}))
    (Path(root) / "README.md").write_text(md)
    (Path(root) / "docs" / "user" / "tab5-guide.md").write_text("")


GOOD = "![Tab5: home](docs/img/tab5-idle.png)\n![Web app: home](docs/img/web-idle.png)\n"


class Check(unittest.TestCase):
    def run_tree(self, **kw):
        with tempfile.TemporaryDirectory() as d:
            tree(d, **kw)
            return cs.check(d)

    def test_good_tree_passes(self):
        self.assertEqual(self.run_tree(md=GOOD), [])

    def test_missing_or_long_caption_fails(self):
        p = self.run_tree(md=GOOD, caps={"tab5-idle.png": "A caption.", "web-idle.png": ""})
        self.assertTrue(any("no caption for web-idle.png" in x for x in p), p)
        p = self.run_tree(md=GOOD, caps={"tab5-idle.png": "One. Two.", "web-idle.png": "A caption."})
        self.assertTrue(any("one sentence" in x for x in p), p)

    def test_tab5_file_not_from_simulator_fails(self):
        def reg(src, img):
            src[cs.SIM].pop("tab5-idle.png")
        p = self.run_tree(md=GOOD, extra_sources=reg)
        self.assertTrue(any("tab5-idle.png is not in sources.json" in x for x in p), p)

    def test_tab5_file_listed_as_web_fails(self):
        def reg(src, img):
            src[cs.WEB]["tab5-idle.png"] = src[cs.SIM]["tab5-idle.png"]
        p = self.run_tree(md=GOOD, extra_sources=reg)
        self.assertTrue(any("listed as a web screenshot" in x for x in p), p)

    def test_changed_bytes_fail(self):
        def reg(src, img):
            (img / "tab5-idle.png").write_bytes(b"edited")
        p = self.run_tree(md=GOOD, extra_sources=reg)
        self.assertTrue(any("sha256 differs" in x for x in p), p)

    def test_tab5_alt_on_web_file_fails(self):
        p = self.run_tree(md="![Tab5: home](docs/img/web-idle.png)\n")
        self.assertTrue(any("says Tab5" in x or "must start 'Web app:'" in x for x in p), p)

    def test_web_alt_on_tab5_file_fails(self):
        p = self.run_tree(md="![Web app: home](docs/img/tab5-idle.png)\n")
        self.assertTrue(any("says Web app" in x or "must start 'Tab5:'" in x for x in p), p)

    def test_missing_alt_fails(self):
        p = self.run_tree(md="![](docs/img/tab5-idle.png)\n")
        self.assertTrue(any("no alt text" in x for x in p), p)

    def test_missing_file_fails(self):
        p = self.run_tree(md="![Tab5: home](docs/img/tab5-gone.png)\n")
        self.assertTrue(any("does not exist" in x for x in p), p)

    def test_alt_without_prefix_fails(self):
        p = self.run_tree(md="![The front page](docs/img/tab5-idle.png)\n")
        self.assertTrue(any("must start 'Tab5:'" in x for x in p), p)

    def test_unknown_source_picture_fails(self):
        def reg(src, img):
            (img / "home.jpg").write_bytes(b"old")
        p = self.run_tree(md=GOOD + "![A screen](docs/img/home.jpg)\n", extra_sources=reg)
        self.assertTrue(any("nothing says which renderer" in x for x in p), p)

    def test_alt_json_entry_must_have_the_prefix(self):
        p = self.run_tree(md=GOOD, alts={"tab5-idle.png": "Front page", "web-idle.png": "Web app: x"})
        self.assertTrue(any("alt.json" in x for x in p), p)

    def test_html_picture_tags_are_checked(self):
        md = '<picture><source srcset="docs/img/web-idle.png"><img src="docs/img/tab5-idle.png" alt="Web app: x"></picture>\n'
        p = self.run_tree(md=md)
        self.assertTrue(any("says Web app" in x or "must start 'Tab5:'" in x for x in p), p)


if __name__ == "__main__":
    unittest.main()
