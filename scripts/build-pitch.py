#!/usr/bin/env python3
"""Write Paddy's pitch into README.md and docs/user/index.md from one source, or check that they match it.

Usage:
  python3 scripts/build-pitch.py                   rewrite the marked blocks in README.md and docs/user/index.md
  python3 scripts/build-pitch.py --check           fail when a block, the home page hero or the headline, tagline and description differ from the source
  python3 scripts/build-pitch.py --check --site D  also read the built home page D/index.html (make docs does this)

The source is docs-site/pitch.md (the pitch) and docs-site/clients.md (the clients table). In README.md and docs/user/index.md each lives between
<!-- pitch:start --> ... <!-- pitch:end --> and <!-- clients:start --> ... <!-- clients:end --> comments. The home page hero in
docs-site/home-intro.html fills its words from the same source when the site is built. Standard library only.
"""

import argparse
import html
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pitchlib as P   # noqa: E402

ROOT = P.ROOT
README = ROOT / "README.md"
INDEX = ROOT / "docs" / "user" / "index.md"
HERO = ROOT / "docs-site" / "home-intro.html"
PLACEHOLDERS = ("{{headline}}", "{{tagline}}", "{{description}}", "{{notice}}")


def rel(path):
    try:
        return str(path.relative_to(ROOT))
    except ValueError:   # a copy in a temporary folder (the tests)
        return path.name


def wanted():
    """(file, tag, block) for each place a block lives."""
    return [(README, "pitch", P.readme_pitch()), (README, "clients", P.readme_clients()),
            (INDEX, "pitch", P.docs_pitch()), (INDEX, "clients", P.docs_clients())]


def write():
    texts = {}
    for path, tag, block in wanted():
        text = texts.get(path) or path.read_text(encoding="utf-8")
        text, found = P.replace_block(text, tag, block)
        if not found:
            sys.exit("build-pitch: %s has no <!-- %s:start --> ... <!-- %s:end --> block to fill" % (rel(path), tag, tag))
        texts[path] = text
    for path, text in texts.items():
        if path.read_text(encoding="utf-8") != text:
            path.write_text(text, encoding="utf-8")
            print("build-pitch: updated %s" % rel(path))
    print("build-pitch: README.md and docs/user/index.md match docs-site/pitch.md")


def readme_facts(text):
    """The headline, tagline and description as README.md says them, read back from the file."""
    def one(pat):
        m = re.search(pat, text)
        return html.unescape(m.group(1)).strip() if m else None
    return {"headline": one(r'<h1 align="center">(.*?)</h1>'), "tagline": one(r'<h3 align="center">(.*?)</h3>'),
            "description": one(r'<p align="center">(Open source[^<]*)</p>')}


def site_facts(page, want):
    """True/False for whether the built home page carries each of the words, in the hero."""
    return {k: (html.escape(want[k]) in page or want[k] in page) for k in ("headline", "tagline", "description")}


def check(site):
    problems = []
    src = P.parse()
    for path, tag, block in wanted():
        text = path.read_text(encoding="utf-8")
        m = re.search(r"<!-- %s:start .*?<!-- %s:end -->" % (tag, tag), text, re.S)
        if not m:
            problems.append("%s has no %s block" % (rel(path), tag))
        elif m.group(0) != block:
            problems.append("%s: the %s block differs from docs-site/%s. Run: python3 scripts/build-pitch.py" % (
                rel(path), tag, "pitch.md" if tag == "pitch" else "clients.md"))
    facts = readme_facts(README.read_text(encoding="utf-8"))
    for k in ("headline", "tagline", "description"):
        if facts[k] != src[k]:
            problems.append("README.md says the %s %r, the source says %r" % (k, facts[k], src[k]))
    hero = HERO.read_text(encoding="utf-8")
    for ph in PLACEHOLDERS:
        if ph not in hero:
            problems.append("docs-site/home-intro.html has no %s placeholder, so the home page would not follow the source" % ph)
    for k in ("tagline", "description"):
        if src[k] in hero or html.escape(src[k]) in hero:
            problems.append("docs-site/home-intro.html carries its own copy of the %s; use the placeholder" % k)
    index = INDEX.read_text(encoding="utf-8")
    m = re.search(r"<!-- pitch:start .*?-->\n# (.*?)\n\n(.*?)\n\n", index, re.S)
    if not m or m.group(1) != src["headline"] or m.group(2) != src["description"]:
        problems.append("docs/user/index.md does not open with the source's headline and description")
    if site:
        page = (Path(site) / "index.html").read_text(encoding="utf-8")
        for k, ok in site_facts(page, src).items():
            if not ok:
                problems.append("the built home page does not carry the source's %s" % k)
    return problems


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true", help="fail on any difference instead of writing")
    ap.add_argument("--site", help="with --check: a built site folder whose index.html is checked too")
    a = ap.parse_args()
    if not a.check:
        write()
        return 0
    problems = check(a.site)
    if problems:
        print("build-pitch check failed (%d problems):" % len(problems), file=sys.stderr)
        for p in problems:
            print("  " + p, file=sys.stderr)
        return 1
    print("build-pitch check passed: README, docs home and source agree on the headline, tagline and description")
    return 0


if __name__ == "__main__":
    sys.exit(main())
