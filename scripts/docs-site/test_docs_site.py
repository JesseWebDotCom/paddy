#!/usr/bin/env python3
"""Offline test of the documentation site build. Usage: python3 scripts/docs-site/test_docs_site.py

Builds the site into a temporary folder and checks:
  - the pages every reader needs exist, and every source page has a built page;
  - every internal link, image, script, stylesheet and fragment resolves to a file or heading in the output;
  - nothing loads from outside the site (no script, style sheet, picture or frame from another address);
  - every page carries the disclaimer, and the old page addresses lead to real pages;
  - the Tab5 installer page still has its button and its files;
  - a size report (printed, with a ceiling so the site stays small).
Copied from the StackChan site test and adapted for Paddy."""

import html
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote, urldefrag, urlparse

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
import build  # noqa: E402

SIZE_CEILING_MB = 12


class Scan(HTMLParser):
    def __init__(self):
        super().__init__()
        self.refs, self.ids, self.text = [], set(), []
        self.in_script = False

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        if "id" in a:
            self.ids.add(a["id"])
        for k in ("href", "src", "action", "poster", "data", "manifest"):
            if k in a and a[k] is not None:
                self.refs.append((tag, k, a[k]))
        if tag == "script":
            self.in_script = True

    def handle_endtag(self, tag):
        if tag == "script":
            self.in_script = False

    def handle_data(self, data):
        if not self.in_script:
            self.text.append(data)


def scan(path):
    s = Scan()
    s.feed(path.read_text(encoding="utf-8"))
    return s


class DocsSite(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix="docs-site-")).resolve()
        cls.out = cls.tmp / "out"
        cls.problems = build.build(cls.out)
        cls.pages = sorted(cls.out.rglob("*.html"))
        cls.scans = {p: scan(p) for p in cls.pages}

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_build_has_no_problems(self):
        self.assertEqual(self.problems, [], "the build reported problems:\n" + "\n".join(self.problems))

    def test_expected_pages_exist(self):
        for name in ("index.html", "docs/index.html", "dev/index.html", "search.html", "docs/server.html", "docs/quickstart.html",
                     "docs/tab5-install.html", "docs/troubleshooting.html", "dev/develop.html", "dev/api.html"):
            self.assertTrue((self.out / name).is_file(), "page missing: %s. Run scripts/docs-site/build.py and read its output." % name)
        users = [p for p in (ROOT / "docs" / "user").glob("*.md") if p.stem != "index"]
        self.assertEqual(len(users), len(list((self.out / "docs").glob("*.html"))) - 1, "every docs/user page must have a page in the site")
        self.assertEqual(len(list((ROOT / "docs" / "dev").glob("*.md"))), len(list((self.out / "dev").glob("*.html"))) - 1)

    def test_sections_have_tab_columns(self):
        for name in ("docs/index.html", "docs/server.html", "dev/index.html", "dev/develop.html"):
            t = (self.out / name).read_text(encoding="utf-8")
            self.assertIn('class="tabs"', t, "%s has no left tab column" % name)
            self.assertIn('class="pane"', t, "%s has no right pane" % name)

    def test_old_addresses_lead_to_pages(self):
        for slug in list(build.LEGACY) + list(build.RENAMED):
            stub = self.out / (slug + ".html")
            self.assertTrue(stub.is_file(), "the old address %s.html has no page" % slug)
            m = re.search(r'url=([^"]+)"', stub.read_text(encoding="utf-8"))
            self.assertTrue(m and (self.out / m.group(1)).is_file(), "%s.html points at a page that is not there" % slug)

    def test_support_page_is_linked_from_the_footer_and_about(self):
        self.assertTrue((self.out / "docs" / "support.html").is_file(), "the Support Paddy page is missing")
        for name in ("docs/index.html", "docs/about.html", "docs/server.html"):
            t = (self.out / name).read_text(encoding="utf-8")
            self.assertIn("support.html", t, "%s has no link to Support Paddy" % name)
        t = (self.out / "docs" / "support.html").read_text(encoding="utf-8")
        self.assertIn("https://github.com/sponsors/JesseWebDotCom", t)
        self.assertIn("Paddy is free and open source. If you find it useful, you can sponsor its development on GitHub", html.unescape(re.sub(r"<[^>]+>", "", t)))

    def test_installer_page_keeps_its_button_and_files(self):
        t = (self.out / "docs" / "tab5-install.html").read_text(encoding="utf-8")
        self.assertIn("<esp-web-install-button", t)
        self.assertIn('manifest="../firmware/manifest.json"', t)
        self.assertIn('src="../firmware/ewt/install-button.js"', t)
        for f in ("manifest.json", "paddy-tab5.bin", "paddy-tab5.sha256", "ewt/install-button.js"):
            self.assertTrue((self.out / "firmware" / f).is_file(), "firmware/%s is missing from the site" % f)

    def test_check_site_passes(self):
        res = subprocess.run([sys.executable, str(HERE / "check-site.py"), "--out", str(self.out)], capture_output=True, text=True, timeout=60)
        self.assertEqual(res.returncode, 0, "check-site.py failed:\n" + res.stdout[-1500:] + res.stderr[-500:])

    def test_internal_links_resolve(self):
        bad = []
        for page, s in self.scans.items():
            for tag, attr, val in s.refs:
                if re.match(r"^(mailto:|javascript:|data:|blob:|#$)", val):
                    continue
                target, frag = urldefrag(val)
                if urlparse(val).scheme or val.startswith("//"):
                    continue
                dest = page if not target else (page.parent / unquote(target)).resolve()
                if dest.is_dir():
                    dest = dest / "index.html"
                if not dest.is_file() or (self.out.resolve() not in dest.parents and dest != self.out.resolve()):
                    bad.append("%s: %s=%s does not exist" % (page.relative_to(self.out), attr, val))
                    continue
                if frag and dest.suffix == ".html" and dest in [p.resolve() for p in self.scans]:
                    ids = next(v.ids for k, v in self.scans.items() if k.resolve() == dest)
                    if frag not in ids:
                        bad.append("%s: #%s missing in %s" % (page.relative_to(self.out), frag, dest.relative_to(self.out.resolve())))
        self.assertEqual(bad, [], "broken links:\n" + "\n".join(bad[:40]))

    def test_nothing_loads_from_outside(self):
        bad = []
        for page, s in self.scans.items():
            for tag, attr, val in s.refs:
                v = val.strip()
                if tag == "a":
                    continue   # a plain link to another site is fine
                if re.match(r"^(https?:)?//", v, re.I):
                    bad.append("%s: <%s %s=%s>" % (page.relative_to(self.out), tag, attr, val))
        code_pat = re.compile(r"(url\(\s*['\"]?(https?:)?//|@import\s+['\"]?(https?:)?//|\bfetch\(\s*['\"]https?://|new\s+WebSocket\(\s*['\"]wss?://|sendBeacon)")
        for f in self.out.rglob("*"):
            if f.suffix in (".css", ".html") and f.is_file():
                m = code_pat.search(f.read_text(encoding="utf-8", errors="replace"))
                if m:
                    bad.append("%s: %s" % (f.relative_to(self.out), m.group(0)))
        self.assertEqual(bad, [], "something loads from an outside address:\n" + "\n".join(bad[:40]))

    def test_every_page_has_the_disclaimer(self):
        missing = []
        for page in self.pages:
            if page.parent == self.out and (page.stem in build.LEGACY or page.stem in build.RENAMED):
                continue   # the small redirect pages
            text = html.unescape(" ".join(" ".join(self.scans[page].text).split()))
            if build.DISCLAIMER not in text:
                missing.append(str(page.relative_to(self.out)))
        self.assertEqual(missing, [], "pages without the disclaimer sentence")

    def test_no_em_dash_and_no_tracking(self):
        for f in self.out.rglob("*.html"):
            t = f.read_text(encoding="utf-8")
            self.assertNotIn("—", t, "%s has an em dash" % f.relative_to(self.out))
            for word in ("google-analytics", "gtag(", "plausible", "matomo", "fbq("):
                self.assertNotIn(word, t.lower())

    def test_size_report(self):
        total, rows = 0, []
        for f in self.out.rglob("*"):
            if f.is_file():
                total += f.stat().st_size
                rows.append((f.stat().st_size, f.relative_to(self.out).as_posix()))
        rows.sort(reverse=True)
        print("\nsize report: %d files, %.2f MB (ceiling %d MB)" % (len(rows), total / 1e6, SIZE_CEILING_MB))
        for n, name in rows[:5]:
            print("  %8.1f KB  %s" % (n / 1000, name))
        self.assertLess(total, SIZE_CEILING_MB * 1_000_000, "the site grew past %d MB: look at the report above" % SIZE_CEILING_MB)


if __name__ == "__main__":
    unittest.main(verbosity=2)
