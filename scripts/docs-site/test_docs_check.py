#!/usr/bin/env python3
"""Proves that scripts/docs-check.py fails on bad input. Usage: python3 scripts/docs-site/test_docs_check.py

It copies the docs, the generator and the check into a temporary folder, confirms the clean copy passes, then injects one fault at a time
(an em dash, a banned word, a British spelling, a broken link, a missing heading, a picture with no alt text, a missing picture file,
a real-looking address, an instruction about LAN Only mode, a page with no front matter, a page with no closing section) and confirms the
check fails and names the fault. Part of `make test`.
"""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
COPY = ("docs", "docs-site", "scripts/docs-site", "scripts/docs-check.py", "scripts/pitchlib.py", "ROADMAP.md", "README.md", "CONTRIBUTING.md", "SECURITY.md", "LICENSE", "tab5/README.md")


def run(root):
    r = subprocess.run([sys.executable, str(root / "scripts" / "docs-check.py")], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr


class DocsCheck(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix="docs-check-test-")).resolve()
        cls.base = cls.tmp / "base"
        for name in COPY:
            src, dst = ROOT / name, cls.base / name
            dst.parent.mkdir(parents=True, exist_ok=True)
            if src.is_dir():
                shutil.copytree(src, dst, ignore=shutil.ignore_patterns("out", "__pycache__", "design"))
            elif src.exists():
                shutil.copyfile(src, dst)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def faulty(self, page, change):
        """A fresh copy of the tree with `change(text)` applied to docs/user/<page>.md; returns the check's (code, output)."""
        root = self.tmp / "case"
        if root.exists():
            shutil.rmtree(root)
        shutil.copytree(self.base, root)
        p = root / "docs" / "user" / (page + ".md")
        p.write_text(change(p.read_text(encoding="utf-8")), encoding="utf-8")
        return run(root)

    def expect_fail(self, change, needle, page="faq"):
        code, out = self.faulty(page, change)
        self.assertEqual(code, 1, "the check passed on bad input (%s):\n%s" % (needle, out))
        self.assertIn(needle, out)

    def test_clean_copy_passes(self):
        code, out = run(self.base)
        self.assertEqual(code, 0, out)

    def test_em_dash(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "Wait — what.\n\n## Still need help?"), "em dash")

    def test_banned_word(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "This is a seamless way.\n\n## Still need help?"), "banned word")

    def test_filler_word(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "Just press it.\n\n## Still need help?"), "banned word: Just")

    def test_british_spelling(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "The colour is blue.\n\n## Still need help?"), "British spelling")

    def test_broken_link(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "See [x](no-such-page.md).\n\n## Still need help?"), "broken link")

    def test_missing_heading(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "See [x](server.md#no-such-heading).\n\n## Still need help?"), "no heading #no-such-heading")

    def test_image_without_alt(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "![](../img/mascot.png)\n\n*A caption.*\n\n## Still need help?"), "image without alt text")

    def test_missing_image_file(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "![Alt](../img/nope.png)\n\n*A caption.*\n\n## Still need help?"), "image: ../img/nope.png does not exist")

    def test_lan_address(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "Open 192.168.1.20 now.\n\n## Still need help?"), "192.168.1.20")

    def test_lan_only_instruction(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "First turn on LAN Only mode.\n\n## Still need help?"), "LAN Only")

    def test_no_front_matter(self):
        import re
        self.expect_fail(lambda t: re.sub(r"^---\n.*?\n---\n", "", t, flags=re.S), "no front matter")

    def test_no_closing_section(self):
        self.expect_fail(lambda t: t.replace("## Still need help?", "## Something else"), "Still need help?")

    def test_bad_input_in_the_readme_is_caught(self):
        root = self.tmp / "case"
        if root.exists():
            shutil.rmtree(root)
        shutil.copytree(self.base, root)
        r = root / "README.md"
        r.write_text(r.read_text(encoding="utf-8") + "\nA robust thing.\n", encoding="utf-8")
        code, out = run(root)
        self.assertEqual(code, 1)
        self.assertIn("README.md", out)


if __name__ == "__main__":
    unittest.main(verbosity=2)
