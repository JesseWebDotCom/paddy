#!/usr/bin/env python3
"""Checks the public docs: README.md, SECURITY.md, CONTRIBUTING.md and docs/*.html.

It fails (exit 1, one line per problem) on:

  * an em dash (U+2014) in any of those files;
  * a banned word (delve, seamless, robust, leverage, empower, streamline and their forms);
  * a local link or image that points at a file (or a #section) that does not exist;
  * an image with no alt text, or alt text of 155 characters or more, or one that starts "image of";
  * an IPv4 address in README.md or docs/*.html that is not a documentation address
    (192.0.2.x, 198.51.100.x, 203.0.113.x) or 127.0.0.1;
  * a line that tells people to enable or turn on LAN Only mode;
  * a docs page that does not end with "Still need help?", or a header menu that differs between pages.

The screenshots listed in SCREENSHOTS may be missing only when DOCS_ALLOW_MISSING_IMG=1 is set, for the time
between writing the pages and making the pictures.

    python3 tools/docs_check.py
"""
import glob
import os
import re
import sys
from html.parser import HTMLParser

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

SCREENSHOTS = {
    "web-printing-light.png", "web-printing-dark.png", "web-printing-phone-light.png", "web-printing-phone-dark.png",
    "web-idle-light.png", "web-filaments-light.png", "web-library-light.png", "web-timelapse-light.png",
    "web-settings-light.png", "tab5-idle.png", "tab5-printing.png", "tab5-finished.png", "tab5-paused.png",
    "tab5-error.png", "tab5-filaments.png", "tab5-find-qr.png", "tab5-settings.png", "tab5-saver.png",
}
ALLOW_MISSING_IMG = os.environ.get("DOCS_ALLOW_MISSING_IMG") == "1"

EM_DASH_FILES = ["README.md", "SECURITY.md", "CONTRIBUTING.md"] + sorted(glob.glob(os.path.join(ROOT, "docs", "*.html")))
PAGES = sorted(glob.glob(os.path.join(ROOT, "docs", "*.html")))
IP_FILES = [os.path.join(ROOT, "README.md")] + PAGES

BANNED = re.compile(
    r"\b(delv(e|es|ed|ing)|seamless(ly)?|robust(ly|ness)?|leverag(e|es|ed|ing)|empower(s|ed|ing|ment)?|"
    r"streamlin(e|es|ed|ing))\b", re.I)
IPV4 = re.compile(r"(?<![\d.])(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?!\d|\.\d)")
LAN_ONLY = re.compile(
    r"(enable|turn on|switch on|activate)\s+(the\s+|your\s+|printer.s\s+)?lan\b|lan[- ]only[^.\n]{0,30}\bmust be (on|enabled)", re.I)

problems = []


def fail(path, line, msg):
    problems.append("%s:%s: %s" % (os.path.relpath(path, ROOT), line, msg))


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def rel(p):
    return p if os.path.isabs(p) else os.path.join(ROOT, p)


def ip_allowed(m):
    o = [int(x) for x in m.groups()]
    if any(x > 255 for x in o):
        return True  # not an address (a version number, say)
    a = tuple(o[:3])
    return a in ((192, 0, 2), (198, 51, 100), (203, 0, 113)) or o == [127, 0, 0, 1]


class Page(HTMLParser):
    """Collects what the checks need from an HTML page."""

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.links = []   # (line, url, kind)
        self.imgs = []    # (line, src, alt or None)
        self.ids = set()
        self.nav = []
        self._in_nav = False
        self._in_pre = 0

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        line = self.getpos()[0]
        if "id" in a:
            self.ids.add(a["id"])
        if tag == "nav":
            self._in_nav = True
        if tag == "a" and a.get("href"):
            self.links.append((line, a["href"], "href"))
            if self._in_nav:
                self.nav.append(a["href"])
        if tag == "link" and a.get("href"):
            self.links.append((line, a["href"], "href"))
        if tag in ("img", "source", "script") and a.get("src"):
            self.links.append((line, a["src"], "src"))
        if tag == "source" and a.get("srcset"):
            for part in a["srcset"].split(","):
                if part.strip():
                    self.links.append((line, part.strip().split()[0], "src"))
        if tag == "esp-web-install-button" and a.get("manifest"):
            self.links.append((line, a["manifest"], "src"))
        if tag == "img":
            self.imgs.append((line, a.get("src", ""), a.get("alt")))

    def handle_endtag(self, tag):
        if tag == "nav":
            self._in_nav = False


def split_url(url):
    url = url.strip()
    frag = ""
    if "#" in url:
        url, frag = url.split("#", 1)
    if "?" in url:
        url = url.split("?", 1)[0]
    return url, frag


def is_external(url):
    return re.match(r"^([a-z][a-z0-9+.-]*:|//)", url, re.I) is not None


def check_link(path, line, url, kind, pages):
    if not url or is_external(url):
        return
    target, frag = split_url(url)
    if target == "":
        base = path
    else:
        base = os.path.normpath(os.path.join(os.path.dirname(path), target))
    if not os.path.exists(base):
        if ALLOW_MISSING_IMG and os.path.basename(base) in SCREENSHOTS and os.path.dirname(base) == os.path.join(ROOT, "docs", "img"):
            return
        fail(path, line, "broken %s: %s does not exist" % (kind, url))
        return
    if frag and base.endswith(".html"):
        ids = pages.get(base)
        if ids is None:
            p = Page()
            p.feed(read(base))
            ids = pages[base] = p.ids
        if frag not in ids:
            fail(path, line, "broken link: %s has no section #%s" % (target or os.path.basename(path), frag))


def check_alt(path, line, src, alt):
    if alt is None:
        fail(path, line, "image without alt text: %s" % src)
        return
    if alt.strip() == "":
        if path.endswith(".html") and src.endswith("mascot.png"):
            return  # the header logo sits next to the word Paddy, so it is decorative
        fail(path, line, "image with empty alt text: %s" % src)
    if len(alt) >= 155:
        fail(path, line, "alt text is %d characters (limit 154): %s" % (len(alt), src))
    if re.match(r"^\s*(image|picture|photo|screenshot) of\b", alt, re.I):
        fail(path, line, "alt text should say what matters, not start with 'image of': %s" % src)


def main():
    # em dashes
    for p in EM_DASH_FILES:
        p = rel(p)
        if not os.path.exists(p):
            continue
        for i, text in enumerate(read(p).splitlines(), 1):
            if "—" in text:
                fail(p, i, "em dash (U+2014)")

    # banned words, LAN Only instructions
    for p in [rel(f) for f in ["README.md", "SECURITY.md", "CONTRIBUTING.md"]] + PAGES:
        if not os.path.exists(p):
            continue
        for i, text in enumerate(read(p).splitlines(), 1):
            m = BANNED.search(text)
            if m:
                fail(p, i, "banned word: %s" % m.group(0))
            m = LAN_ONLY.search(text)
            if m:
                fail(p, i, "do not tell people to turn on LAN Only mode: %s" % m.group(0))

    # addresses
    for p in IP_FILES:
        for i, text in enumerate(read(p).splitlines(), 1):
            for m in IPV4.finditer(text):
                if not ip_allowed(m):
                    fail(p, i, "IP address %s is not a documentation address (use 192.0.2.x)" % m.group(0))

    # html pages: links, images, ending, nav
    pages = {}
    navs = {}
    for p in PAGES:
        text = read(p)
        parser = Page()
        parser.feed(text)
        pages[p] = parser.ids
        for line, url, kind in parser.links:
            check_link(p, line, url, kind, pages)
        for line, src, alt in parser.imgs:
            check_alt(p, line, src, alt)
        navs[p] = parser.nav
        tail = text[text.rfind("<main>"):]
        if "Still need help?" not in tail:
            fail(p, 1, 'the page does not end with "Still need help?"')
    first = None
    for p, nav in navs.items():
        if first is None:
            first = (p, nav)
        elif nav != first[1]:
            fail(p, 1, "header menu differs from %s" % os.path.basename(first[0]))
    names = {os.path.basename(p) for p in PAGES}
    for p, nav in navs.items():
        for n in names:
            if n not in nav:
                fail(p, 1, "header menu has no link to %s" % n)
                break

    # markdown files: links and images
    for name in ["README.md", "SECURITY.md", "CONTRIBUTING.md", os.path.join("tab5", "README.md")]:
        p = rel(name)
        if not os.path.exists(p):
            continue
        text = read(p)
        # drop fenced code and inline code so a command is not read as a link
        plain = re.sub(r"```.*?```", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
        plain = re.sub(r"`[^`\n]*`", "", plain)
        for m in re.finditer(r"(!?)\[([^\]]*)\]\(([^)\s]+)[^)]*\)", plain):
            line = plain.count("\n", 0, m.start()) + 1
            if m.group(1):
                check_alt(p, line, m.group(3), m.group(2))
            check_link(p, line, m.group(3), "link", pages)
        # raw HTML inside markdown (the logo and hero picture)
        hp = Page()
        hp.feed(plain)
        for line, url, kind in hp.links:
            check_link(p, line, url, kind, pages)
        for line, src, alt in hp.imgs:
            check_alt(p, line, src, alt)

    if problems:
        print("docs check failed (%d problems):" % len(problems), file=sys.stderr)
        for line in problems:
            print("  " + line, file=sys.stderr)
        return 1
    print("docs check passed: %d pages, README.md, SECURITY.md, CONTRIBUTING.md" % len(PAGES))
    return 0


if __name__ == "__main__":
    sys.exit(main())
