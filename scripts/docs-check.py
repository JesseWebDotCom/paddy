#!/usr/bin/env python3
"""The docs hygiene check. It runs on the Markdown sources and on the pages the generator builds from them.

    python3 scripts/docs-check.py            (part of `make test` and `make docs`)

Markdown (docs/user, docs/dev, README.md, CONTRIBUTING.md, SECURITY.md, and docs/STYLE.md for the dash and spelling rules) fails on:
  * an em dash (U+2014);
  * a banned word: delve, seamless, robust, leverage, empower, streamline, and the filler words simply, just, easy, easily
    (docs/STYLE.md names them on purpose, so it is exempt from this one);
  * a British spelling from the spot list (use American: color, behavior, center, license, canceled);
  * a local link to a file or a #heading that does not exist, an image file that does not exist;
  * an image with no alt text, alt text of 155 characters or more, or alt text that starts "image of";
  * an IPv4 address that is not a documentation address (192.0.2.x, 198.51.100.x, 203.0.113.x) or 127.0.0.1;
  * an instruction to enable or turn on LAN Only mode;
  * a page under docs/user or docs/dev with no `# title`, a page other than index.md without front matter (group and order), or a
    user page that does not end with a "Still need help?" section.
The built site (made into a temporary folder by scripts/docs-site/build.py) fails on the same dash, word, spelling, address and LAN Only
rules in its page text, and scripts/docs-site/check-site.py checks its links, pictures, captions and styles.

Standard library only. Exit 0 and one line when everything passes; otherwise one line per problem on stderr and exit 1.
"""
import html
import re
import shutil
import subprocess
import sys
import tempfile
from html.parser import HTMLParser
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts" / "docs-site"))

BANNED = re.compile(r"\b(delv(e|es|ed|ing)|seamless(ly)?|robust(ly|ness)?|leverag(e|es|ed|ing)|empower(s|ed|ing|ment)?|"
                    r"streamlin(e|es|ed|ing)|simply|just|easy|easily)\b", re.I)
BRITISH = re.compile(r"\b(colours?|coloured|colouring|behaviours?|centres?|centred|licen[c]e[sd]?|favourites?|cancelled|cancelling|catalogue|"
                     r"greys?|greyed|organis(e|es|ed|ing|ation)|recognis(e|es|ed|ing)|customis(e|es|ed|ing)|optimis(e|es|ed|ing)|"
                     r"initialis(e|es|ed|ing)|neighbours?|metres?|litres?|programmes?|travell(ing|ed|er)|labell(ed|ing)|modell(ed|ing)|"
                     r"honours?|analyse[sd]?|analysing|practis(e|es|ed|ing)|defence|fibre|tyres?|aluminium|whilst|learnt|spelt)\b", re.I)
IPV4 = re.compile(r"(?<![\d.])(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?!\d|\.\d)")
LAN_ONLY = re.compile(r"(enable|turn on|switch on|activate)\s+(the\s+|your\s+|printer.s\s+)?lan\b|lan[- ]only[^.\n]{0,30}\bmust be (on|enabled)", re.I)
EM_DASH = "—"

problems = []


def fail(path, line, msg):
    try:
        shown = str(Path(path).resolve().relative_to(ROOT))
    except ValueError:
        shown = str(path)
    problems.append("%s:%s: %s" % (shown, line, msg))


def read(p):
    return Path(p).read_text(encoding="utf-8")


def slug(text):
    text = re.sub(r"<[^>]+>", "", text)
    text = re.sub(r"[`*_]", "", text).strip().lower()
    text = re.sub(r"[^\w\- ]", "", text)
    return text.replace(" ", "-")


def ip_ok(m):
    o = [int(x) for x in m.groups()]
    if any(x > 255 for x in o):
        return True   # a version number, not an address
    return tuple(o[:3]) in ((192, 0, 2), (198, 51, 100), (203, 0, 113)) or o == [127, 0, 0, 1]


def text_rules(path, lines, words=True, spelling=True, addresses=True):
    """The dash, word, spelling, address and LAN Only rules for one file's lines (fenced code counts: a command can hold a bad address)."""
    for i, line in enumerate(lines, 1):
        if EM_DASH in line:
            fail(path, i, "em dash (U+2014)")
        if words:
            m = BANNED.search(line)
            if m:
                fail(path, i, "banned word: %s" % m.group(0))
        if spelling:
            for m in BRITISH.finditer(line):
                fail(path, i, "British spelling (use American): %s" % m.group(0))
        if addresses:
            for m in IPV4.finditer(line):
                if not ip_ok(m):
                    fail(path, i, "IP address %s is not a documentation address (use 192.0.2.x)" % m.group(0))
        m = LAN_ONLY.search(line)
        if m:
            fail(path, i, "do not tell people to turn on LAN Only mode: %s" % m.group(0))


def split_front(text):
    m = re.match(r"^---\n(.*?)\n---\n", text, re.S)
    if not m:
        return None, text, 0
    meta = {}
    for line in m.group(1).split("\n"):
        k, _, v = line.partition(":")
        if k.strip():
            meta[k.strip()] = v.strip()
    return meta, text[m.end():], text[:m.end()].count("\n")


def headings_of(body):
    """Heading ids of a Markdown body, the way the generator makes them (explicit {#id} wins; repeats get -2, -3)."""
    ids, used, fenced = set(), set(), False
    for line in body.split("\n"):
        if line.startswith("```"):
            fenced = not fenced
        if fenced:
            continue
        m = re.match(r"^(#{1,6})\s+(.*?)\s*#*\s*$", line)
        if not m:
            continue
        raw = m.group(2)
        fixed = re.search(r"\s*\{#([\w\-]+)\}$", raw)
        if fixed:
            raw = raw[:fixed.start()]
        hid = base = fixed.group(1) if fixed else (slug(raw) or "section")
        n = 1
        while hid in used:
            n += 1
            hid = "%s-%d" % (base, n)
        used.add(hid)
        ids.add(hid)
    # raw HTML ids
    ids.update(re.findall(r'\bid="([^"]+)"', body))
    return ids


class Tags(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.refs, self.imgs = [], []

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        line = self.getpos()[0]
        for k in ("href", "src", "manifest"):
            if a.get(k):
                self.refs.append((line, a[k]))
        if a.get("srcset"):
            for part in a["srcset"].split(","):
                if part.strip():
                    self.refs.append((line, part.strip().split()[0]))
        if tag == "img":
            self.imgs.append((line, a.get("src", ""), a.get("alt")))


def check_alt(path, line, src, alt):
    if alt is None or not alt.strip():
        fail(path, line, "image without alt text: %s" % src)
        return
    if len(alt) >= 155:
        fail(path, line, "alt text is %d characters (limit 154): %s" % (len(alt), src))
    if re.match(r"^\s*(image|picture|photo|screenshot) of\b", alt, re.I):
        fail(path, line, "alt text should say what matters, not start with 'image of': %s" % src)


def is_external(u):
    return re.match(r"^([a-z][a-z0-9+.\-]*:|//)", u, re.I) is not None


def check_target(path, line, url, anchors, kind="link"):
    """A local link or file reference from a Markdown file."""
    if not url or is_external(url):
        return
    target, _, frag = url.partition("#")
    target = target.split("?", 1)[0]
    base = Path(path) if target == "" else (Path(path).parent / target).resolve()
    if not base.exists():
        fail(path, line, "broken %s: %s does not exist" % (kind, url))
        return
    if frag and base.suffix == ".md":
        ids = anchors.get(base)
        if ids is None:
            ids = anchors[base] = headings_of(split_front(read(base))[1])
        if frag not in ids:
            fail(path, line, "broken link: %s has no heading #%s" % (target or base.name, frag))


def check_markdown(path, anchors, page_rules):
    text = read(path)
    meta, body, offset = split_front(text)
    rel = Path(path).resolve().relative_to(ROOT).as_posix()
    is_style = rel == "docs/STYLE.md"
    lines = text.split("\n")
    text_rules(path, lines, words=not is_style, spelling=not is_style)
    # links and images, outside code
    plain = re.sub(r"```.*?```", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    plain = re.sub(r"`[^`\n]*`", "", plain)
    for m in re.finditer(r"(!?)\[([^\]]*)\]\(([^)\s]+)[^)]*\)", plain):
        line = plain.count("\n", 0, m.start()) + 1
        if m.group(1):
            check_alt(path, line, m.group(3), m.group(2))
            check_target(path, line, m.group(3), anchors, "image")
        else:
            check_target(path, line, m.group(3), anchors)
    tp = Tags()
    tp.feed(plain)
    for line, url in tp.refs:
        check_target(path, line, url, anchors)
    for line, src, alt in tp.imgs:
        check_alt(path, line, src, alt)
    if page_rules:
        if not re.search(r"^#\s+\S", body, re.M):
            fail(path, 1, "no # title")
        if Path(path).name != "index.md":
            if meta is None:
                fail(path, 1, "no front matter (group and order)")
            else:
                for k in ("group", "order"):
                    if not meta.get(k):
                        fail(path, 1, "front matter has no %s" % k)
                if meta.get("order") and not meta["order"].isdigit():
                    fail(path, 1, "front matter order must be a number")
        if rel.startswith("docs/user/"):
            h2 = [l for l in body.split("\n") if l.startswith("## ")]
            if not h2 or h2[-1].strip() != "## Still need help?":
                fail(path, len(lines), 'the page does not end with a "Still need help?" section')


class PageText(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.text = []
        self.skip = 0

    def handle_starttag(self, tag, attrs):
        if tag in ("script", "style"):
            self.skip += 1

    def handle_endtag(self, tag):
        if tag in ("script", "style"):
            self.skip -= 1

    def handle_data(self, data):
        if not self.skip:
            self.text.append(data)


def check_built(out):
    for f in sorted(out.rglob("*.html")):
        parser = PageText()
        raw = f.read_text(encoding="utf-8")
        parser.feed(raw)
        shown = "site/" + f.relative_to(out).as_posix()
        text_rules(shown, "".join(parser.text).split("\n"))
        if EM_DASH in raw:
            fail(shown, 1, "em dash (U+2014) in the page source")
    res = subprocess.run([sys.executable, str(ROOT / "scripts" / "docs-site" / "check-site.py"), "--out", str(out)], capture_output=True, text=True)
    if res.returncode != 0:
        for line in (res.stdout + res.stderr).strip().split("\n"):
            if line.strip() and not line.startswith("check-site: FAIL"):
                problems.append("site: " + line.strip())
        if not any(p.startswith("site:") for p in problems):
            problems.append("site: check-site.py failed")


def main():
    anchors = {}
    md_pages = sorted((ROOT / "docs" / "user").glob("*.md")) + sorted((ROOT / "docs" / "dev").glob("*.md"))
    if not md_pages:
        print("docs check failed: no pages in docs/user or docs/dev", file=sys.stderr)
        return 1
    for p in md_pages:
        check_markdown(p, anchors, page_rules=True)
    for name in ("docs/STYLE.md", "README.md", "CONTRIBUTING.md", "SECURITY.md", "docs-site/pitch.md", "docs-site/clients.md"):
        if (ROOT / name).exists():
            check_markdown(ROOT / name, anchors, page_rules=False)
    tmp = Path(tempfile.mkdtemp(prefix="paddy-docs-check-"))
    try:
        import build
        out = tmp / "out"
        for p in build.build(out):
            problems.append("build: " + p)
        check_built(out)
    except Exception as e:   # a build failure is a docs failure
        problems.append("build: %s" % e)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if problems:
        print("docs check failed (%d problems):" % len(problems), file=sys.stderr)
        for line in problems:
            print("  " + line, file=sys.stderr)
        return 1
    print("docs check passed: %d pages, STYLE.md, README.md, CONTRIBUTING.md, SECURITY.md, and the built site" % len(md_pages))
    return 0


if __name__ == "__main__":
    sys.exit(main())
