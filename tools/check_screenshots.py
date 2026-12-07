#!/usr/bin/env python3
"""Checks that every screenshot in the docs comes from the renderer its name and its words say.

    python3 tools/check_screenshots.py            (part of `make test`)

The pictures of screens in docs/img come from two renderers, and tools/screenshots.sh writes docs/img/sources.json to say which made what:
  tab5-*  the Tab5 host simulator (tab5/sim): the same LVGL code that runs on the device
  web-*   the web app in headless Chrome
A Tab5 picture must never be a web screenshot (the web app has an Online word, a green ? and other things the Tab5 does not).

It fails when:
  * a tab5-* or web-* file in docs/img is not listed under its renderer in sources.json, or its sha256 differs, or a listed file is gone;
  * README.md or a page in docs/ shows a picture of a screen that is not tab5-* or web-* (unknown source), or a picture file that is missing;
  * a picture has no alt text, or its alt text does not start "Tab5:" (for a tab5-* file) or "Web app:" (for a web-* file), or it says
    "Tab5" and shows a web-* file, or says "Web app" and shows a tab5-* file;
  * the Tab5 guide (docs/user/tab5-guide.md) shows a web-* picture;
  * docs/img/alt.json lacks an entry for a screen picture or the entry starts with the wrong word, or is 155 characters or longer;
  * docs/img/captions.json lacks a one-sentence caption for a screen picture.

Standard library only. Exit 0 and one line when everything passes; otherwise one line per problem on stderr and exit 1.
"""
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IMAGE_EXT = (".png", ".jpg", ".jpeg", ".webp", ".gif")
# art that is not a screenshot: the mascot, the logo, the icons and the social card (and every .svg: drawn diagrams, never screens)
BRAND = {"paddy-ready.png", "mascot.png", "og.png", "icon.png", "logo.svg", "favicon-16.png", "favicon-32.png"}
SIM, WEB = "tab5-simulator", "web-headless-chrome"
SIM_ALT, WEB_ALT = "Tab5:", "Web app:"


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def pages(root):
    out = [root / "README.md"]
    for d in ("docs/user", "docs/dev"):
        out += sorted((root / d).glob("*.md"))
    return [p for p in out if p.exists()]


def refs(text):
    """(line, src, alt) for each picture in a Markdown page: ![alt](src), <img src alt>, <source srcset>."""
    found = []
    for n, line in enumerate(text.split("\n"), 1):
        for m in re.finditer(r"!\[([^\]]*)\]\(([^)\s]+)", line):
            found.append((n, m.group(2), m.group(1)))
        for m in re.finditer(r"<img\b[^>]*>", line):
            tag = m.group(0)
            src = re.search(r'\bsrc="([^"]*)"', tag)
            alt = re.search(r'\balt="([^"]*)"', tag)
            if src:
                found.append((n, src.group(1), alt.group(1) if alt else ""))
        for m in re.finditer(r'<source\b[^>]*\bsrcset="([^"]*)"', line):
            found.append((n, m.group(1).split()[0], None))  # a <source> has no alt; its <img> carries it
    return found


def check(root):
    root = Path(root)
    img = root / "docs" / "img"
    problems = []

    def fail(msg):
        problems.append(msg)

    try:
        src = json.loads((img / "sources.json").read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        return ["docs/img/sources.json: %s (run tools/screenshots.sh)" % e]
    sim, web = src.get(SIM, {}), src.get(WEB, {})
    for table, what in ((sim, SIM), (web, WEB)):
        for n, h in table.items():
            if not (img / n).exists():
                fail("docs/img/sources.json lists %s under %s but the file is gone" % (n, what))
            elif sha(img / n) != h:
                fail("docs/img/%s changed after tools/screenshots.sh made it (sha256 differs); run the script again" % n)
    for f in sorted(img.iterdir()):
        if f.name.startswith("tab5-") and f.suffix in IMAGE_EXT:
            if f.name in web:
                fail("docs/img/%s is listed as a web screenshot; a tab5-* picture must come from the simulator" % f.name)
            elif f.name not in sim:
                fail("docs/img/%s is not in sources.json as made by the Tab5 simulator (regenerate it with tools/screenshots.sh, or delete it)" % f.name)
        if f.name.startswith("web-") and f.suffix in IMAGE_EXT and f.name not in web:
            fail("docs/img/%s is not in sources.json as a web screenshot (run tools/screenshots.sh)" % f.name)
    alts = {}
    try:
        alts = json.loads((img / "alt.json").read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        fail("docs/img/alt.json: %s" % e)
    caps = {}
    try:
        caps = json.loads((img / "captions.json").read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        fail("docs/img/captions.json: %s" % e)
    for f in sorted(img.iterdir()):
        want = SIM_ALT if f.name.startswith("tab5-") else WEB_ALT if f.name.startswith("web-") else None
        if want and f.suffix in IMAGE_EXT:
            a = alts.get(f.name)
            if not a:
                fail("docs/img/alt.json has no entry for %s" % f.name)
            elif not a.startswith(want):
                fail("docs/img/alt.json: the alt text of %s must start %r" % (f.name, want))
            elif len(a) >= 155:
                fail("docs/img/alt.json: the alt text of %s is %d characters (limit 154)" % (f.name, len(a)))
            c = caps.get(f.name, "")
            if not c.strip():
                fail("docs/img/captions.json has no caption for %s" % f.name)
            elif len(re.findall(r"[.!?](?:\s|$)", c.strip())) != 1 or not c.strip().endswith((".", "!", "?")):
                fail("docs/img/captions.json: the caption of %s must be one sentence ending in a period" % f.name)
    for page in pages(root):
        shown = str(page.relative_to(root))
        tab5_page = page.name == "tab5-guide.md"
        for n, s, alt in refs(page.read_text(encoding="utf-8")):
            if re.match(r"[a-z]+:", s):
                continue  # a web address, not a file in the repo
            p = (page.parent / s.split("#")[0]).resolve()
            name = p.name
            if not p.exists():
                fail("%s:%d: the picture %s does not exist" % (shown, n, s))
                continue
            if alt is not None and not alt.strip():
                fail("%s:%d: the picture %s has no alt text" % (shown, n, name))
            is_tab5, is_web = name.startswith("tab5-"), name.startswith("web-")
            if p.parent == img.resolve() and not (is_tab5 or is_web) and name not in BRAND and p.suffix != ".svg":
                fail("%s:%d: %s is not tab5-*, web-* or brand art, so nothing says which renderer made it" % (shown, n, name))
            if tab5_page and is_web:
                fail("%s:%d: the Tab5 guide shows %s, a web screenshot" % (shown, n, name))
            if alt:
                if is_tab5 and not alt.startswith(SIM_ALT):
                    fail("%s:%d: the alt text of %s must start %r" % (shown, n, name, SIM_ALT))
                if is_web and not alt.startswith(WEB_ALT):
                    fail("%s:%d: the alt text of %s must start %r" % (shown, n, name, WEB_ALT))
                if alt.startswith("Tab5") and not is_tab5:
                    fail("%s:%d: the alt text says Tab5 but %s is not a tab5-* picture" % (shown, n, name))
                if alt.startswith("Web app") and not is_web:
                    fail("%s:%d: the alt text says Web app but %s is not a web-* picture" % (shown, n, name))
    return problems


def main():
    problems = check(ROOT)
    if problems:
        for p in problems:
            print(p, file=sys.stderr)
        return 1
    img = ROOT / "docs" / "img"
    n_sim = sum(1 for f in img.iterdir() if f.name.startswith("tab5-"))
    n_web = sum(1 for f in img.iterdir() if f.name.startswith("web-"))
    print("screenshots check passed: %d Tab5 pictures from the simulator, %d web pictures, every reference has alt text" % (n_sim, n_web))
    return 0


if __name__ == "__main__":
    sys.exit(main())
