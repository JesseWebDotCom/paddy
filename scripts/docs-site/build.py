#!/usr/bin/env python3
"""Build the static documentation site into docs-site/out/ (git-ignored).

Usage: python3 scripts/docs-site/build.py [--out DIR] [--base-url URL]     (or: make docs)

Standard library only. It reads docs/user/*.md (people who use Paddy) and docs/dev/*.md (people who change it), docs-site/assets (style sheet,
scripts, brand art) and docs-site/home-intro.html, and writes plain HTML, CSS and JavaScript that all load from the site itself:
no tracking, no outside fonts, scripts or CDN. The Tab5 installer files under docs/firmware are copied as they are.
It reads those files and never edits them.

Origin: copied from the StackChan docs-site builder (scripts/docs-site/build.py in that repository) and adapted: names, paths, brand colors, the
sections (Users and Developers only), links to other sites (allowed), raw HTML blocks, `> [!NOTE]` callouts, `{#id}` heading ids, optional
front matter (group, order) for the page list, and redirect pages for the old Paddy page addresses.
"""

import argparse
import html
import json
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import pitchlib   # the shared pitch: the home page hero and the description take their words from docs-site/pitch.md
SRC = ROOT / "docs-site"
DEFAULT_OUT = SRC / "out"

REPO_URL = "https://github.com/JesseWebDotCom/paddy"
SITE = "Paddy"
TAGLINE = pitchlib.parse()["tagline"]
DISCLAIMER = "Paddy is an independent project. Unofficial. Not endorsed by Bambu Lab. Bambu Lab is a trademark of its owner. MIT license."
BRAND_FILES = ("paddy-mascot.png", "paddy-og.png")
SOCIAL_IMAGE = "assets/brand/paddy-og.png"
BASE_URL = ""   # set by build(); the public address of the site, when known

NAV = [("index.html", "Home"), ("docs/index.html", "Users"), ("dev/index.html", "Developers"), ("search.html", "Search")]
SECTIONS = (("Users", "docs/user", "docs"), ("Developers", "docs/dev", "dev"))
# The old Paddy page addresses (hand-built pages at the site root). Each gets a small page that sends the visitor, and any #section, to the new place.
RENAMED = {"print-watch": "ai-watch"}  # old page address -> the page that replaced it
LEGACY = ("alerts api clients connect-printer develop faq library-and-timelapse printers printing quickstart remote-access screens security "
          "server tab5-guide tab5-install troubleshooting using-paddy web-app").split()
# Files the site carries unchanged, as (folder in the repository, folder in the site).
STATIC_DIRS = (("docs/firmware", "firmware"),)
IMG_DIR = "docs/img"


class BuildError(Exception):
    pass


# ---------------------------------------------------------------- markdown (the subset these docs use)

# ---------------------------------------------------------------- markdown (the subset these docs use)

def slug(text):
    """The anchor a heading gets: lower case, words joined by hyphens, punctuation dropped (the form the docs link to)."""
    text = re.sub(r"<[^>]+>", "", text)
    text = re.sub(r"[`*_]", "", text).strip().lower()
    text = re.sub(r"[^\w\- ]", "", text)
    return re.sub(r" ", "-", text)


ALLOWED_TAG = re.compile(r'<(/?)(span|br|kbd|sub|sup)(\s+class="[\w\- ]*")?\s*/?>')


class Renderer:
    def __init__(self, links, images, ids, here, static=None):
        self.static = static if static is not None else {}   # repo path -> site url for files copied as they are (firmware, installer)
        self.links = links          # repo path (str) -> output url relative to site root
        self.images = images        # repo path (str) -> output url relative to site root
        self.ids = ids              # output url -> set of heading ids, from the first pass
        self.here = here            # the repo path of the file being rendered
        self.out_url = links[here]
        self.headings = []          # (level, id, text)
        self.used = set()
        self.codes = []
        self.problems = []

    # -- paths
    def resolve(self, target):
        """Return (kind, value): ('site', url) when the target is a page of the site, ('image', url) for an image, ('ext', None) or ('gone', path)."""
        if re.match(r"^[a-z][a-z0-9+.\-]*:", target, re.I):
            return "ext", None
        base = Path(self.here).parent
        p = (base / target).as_posix()
        parts = []
        for seg in p.split("/"):
            if seg == "..":
                if parts:
                    parts.pop()
            elif seg and seg != ".":
                parts.append(seg)
        p = "/".join(parts)
        if p in self.images:
            return "image", self.images[p]
        if p in self.static:
            return "static", self.static[p]
        if p in self.links:
            return "site", self.links[p]
        return ("repo" if (ROOT / p).exists() else "gone"), p

    def rel(self, url):
        """Make a site-root url relative to the page being written."""
        here_dir = Path(self.out_url).parent
        up = len(here_dir.parts)
        return ("../" * up) + url

    # -- inline
    def inline(self, s):
        stash = []

        def keep(x):
            stash.append(x)
            return "\x00%d\x00" % (len(stash) - 1)

        s = re.sub(r"`([^`]+)`", lambda m: keep("<code>%s</code>" % html.escape(m.group(1), quote=False)), s)
        s = re.sub(r"<(https?://[^\s<>]+)>", lambda m: keep('<a href="%s" rel="noopener">%s</a>' % (html.escape(m.group(1), quote=True), html.escape(m.group(1)))), s)
        s = re.sub(r"<[^<>]*>", lambda m: keep(m.group(0) if ALLOWED_TAG.fullmatch(m.group(0)) else html.escape(m.group(0))), s)

        def img(m):
            alt, target = m.group(1), m.group(2).split()[0]
            # code spans inside the alt text were stashed as html: put back their plain words so the attribute stays whole
            alt = re.sub(r"\x00(\d+)\x00", lambda k: html.unescape(re.sub(r"<[^>]+>", "", stash[int(k.group(1))])), alt)
            kind, val = self.resolve(target)
            if kind != "image":
                self.problems.append("image not found: %s in %s" % (target, self.here))
                return keep('<span class="nolink">[picture: %s]</span>' % html.escape(alt))
            return keep('<img src="%s" alt="%s" loading="lazy">' % (self.rel(val), html.escape(alt, quote=True)))

        s = re.sub(r"!\[([^\]]*)\]\(([^)]+)\)", img, s)

        def link(m):
            label, target = m.group(1), m.group(2).strip()
            frag = ""
            if "#" in target:
                target, frag = target.split("#", 1)
            if not target and frag:
                return keep('<a href="#%s">%s</a>' % (html.escape(frag, quote=True), "\x01" + label + "\x01"))
            kind, val = self.resolve(target)
            if kind == "site":
                if frag and frag not in self.ids.get(val, {frag}):
                    self.problems.append("anchor #%s missing in %s (linked from %s)" % (frag, val, self.here))
                    frag = ""
                href = self.rel(val) + ("#" + frag if frag else "")
                return keep('<a href="%s">%s</a>' % (html.escape(href, quote=True), "\x01" + label + "\x01"))
            if kind in ("image", "static"):
                return keep('<a href="%s">%s</a>' % (self.rel(val), "\x01" + label + "\x01"))
            if kind == "repo":
                # a file of the repository that is not a page of the site: link to it on GitHub
                return keep('<a href="%s/blob/main/%s">%s</a>' % (REPO_URL, val + ("#" + frag if frag else ""), "\x01" + label + "\x01"))
            if kind == "ext":
                url = target + ("#" + frag if frag else "")
                return keep('<a href="%s" rel="noopener">%s</a>' % (html.escape(url, quote=True), "\x01" + label + "\x01"))
            self.problems.append("link target not found: %s in %s" % (target, self.here))
            return keep('<span class="nolink">%s</span>' % ("\x01" + label + "\x01"))

        s = re.sub(r"\[([^\]]+)\]\(([^)\s]+(?:\s+\"[^\"]*\")?)\)", link, s)
        s = html.escape(s, quote=False)
        s = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", s)
        s = re.sub(r"(?<![\w*])\*([^*\s][^*]*)\*(?![\w*])", r"<em>\1</em>", s)
        s = re.sub(r"(?<![\w])_([^_\s][^_]*)_(?![\w])", r"<em>\1</em>", s)

        def unstash(t):
            for _ in range(3):
                t = re.sub(r"\x00(\d+)\x00", lambda m: stash[int(m.group(1))], t)
            return t

        s = unstash(s)
        # link labels were fenced with \x01 so emphasis could run inside them; their text is already escaped by the pass above
        return s.replace("\x01", "")

    # -- blocks
    def render(self, text):
        lines = text.replace("\r\n", "\n").split("\n")
        out = []
        i = 0
        while i < len(lines):
            line = lines[i]
            if not line.strip():
                i += 1
                continue
            m = re.match(r"^```(\w*)", line)
            if m:
                buf = []
                i += 1
                while i < len(lines) and not lines[i].startswith("```"):
                    buf.append(lines[i])
                    i += 1
                i += 1
                out.append('<pre><code>%s</code></pre>' % html.escape("\n".join(buf)))
                continue
            m = re.match(r"^(#{1,6})\s+(.*?)\s*#*\s*$", line)
            if m:
                level, raw = len(m.group(1)), m.group(2)
                fixed = re.search(r"\s*\{#([\w\-]+)\}$", raw)
                if fixed:
                    raw = raw[:fixed.start()]
                hid = base = fixed.group(1) if fixed else (slug(raw) or "section")
                n = 1
                while hid in self.used:
                    n += 1
                    hid = "%s-%d" % (base, n)
                self.used.add(hid)
                plain = re.sub(r"<[^>]+>|[`*]", "", re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", raw))
                self.headings.append((level, hid, plain))
                out.append('<h%d id="%s">%s</h%d>' % (level, hid, self.inline(raw), level))
                i += 1
                continue
            m = re.match(r"^<(figure|picture|svg|div|details|section|esp-web-install-button|script)\b", line)
            if m:
                buf = []
                while i < len(lines) and lines[i].strip():
                    buf.append(lines[i])
                    i += 1
                out.append(self.raw_html("\n".join(buf)))
                continue
            if re.match(r"^(-{3,}|\*{3,})\s*$", line):
                out.append("<hr>")
                i += 1
                continue
            if line.startswith(">"):
                buf = []
                while i < len(lines) and lines[i].startswith(">"):
                    buf.append(re.sub(r"^>\s?", "", lines[i]))
                    i += 1
                cls = ""
                kind = re.match(r"^\[!(NOTE|WARNING)\]\s*$", buf[0]) if buf else None
                if kind:
                    cls = ' class="%s"' % ("warn" if kind.group(1) == "WARNING" else "note")
                    buf = buf[1:]
                out.append("<blockquote%s>%s</blockquote>" % (cls, self.render_inner("\n".join(buf))))
                continue
            if line.startswith("|") and i + 1 < len(lines) and re.match(r"^\|[\s:|\-]+\|?\s*$", lines[i + 1]):
                head = self.cells(line)
                i += 2
                rows = []
                while i < len(lines) and lines[i].startswith("|"):
                    rows.append(self.cells(lines[i]))
                    i += 1
                t = "<div class=\"tablewrap\"><table><thead><tr>%s</tr></thead><tbody>" % "".join("<th>%s</th>" % self.inline(c) for c in head)
                for r in rows:
                    t += "<tr>%s</tr>" % "".join("<td>%s</td>" % self.inline(c) for c in r)
                out.append(t + "</tbody></table></div>")
                continue
            if re.match(r"^\s*([-*+]|\d+[.)])\s+", line):
                block, i = self.list_block(lines, i)
                out.append(block)
                continue
            buf = [line]
            i += 1
            while i < len(lines) and lines[i].strip() and not re.match(r"^(#{1,6}\s|```|>|\||\s*([-*+]|\d+[.)])\s+|-{3,}\s*$)", lines[i]):
                buf.append(lines[i])
                i += 1
            # a picture alone in its paragraph, then a paragraph that is all italic, is a figure with its caption
            if len(buf) == 1 and re.fullmatch(r"!\[[^\]]*\]\([^)]+\)", line.strip()):
                j = i
                while j < len(lines) and not lines[j].strip():
                    j += 1
                cap = []
                while j < len(lines) and lines[j].strip() and not re.match(r"^(#{1,6}\s|```|>|\||-{3,}\s*$)", lines[j]):
                    cap.append(lines[j].strip())
                    j += 1
                fig = self.figure(line, " ".join(cap))
                if fig:
                    out.append(fig)
                    i = j
                    continue
            out.append("<p>%s</p>" % self.inline(" ".join(x.strip() for x in buf)))
        return "\n".join(out)

    def raw_html(self, text):
        """A block of HTML written by hand (a picture with a dark variant, the install button). Local file addresses are mapped to the site."""
        def fix(m):
            attr, val = m.group(1), m.group(2)
            if attr == "srcset":
                return m.group(0).replace(val, ", ".join(self.fix_url(v) for v in val.split(",")))
            return m.group(0).replace(val, self.fix_url(val))
        return re.sub(r'\b(src|srcset|manifest|href)="([^"]+)"', fix, text)

    def fix_url(self, v):
        v = v.strip()
        if v.startswith("#"):
            return v
        parts = v.split(None, 1)
        kind, val = self.resolve(parts[0])
        if kind in ("image", "static"):
            return self.rel(val) + (" " + parts[1] if len(parts) > 1 else "")
        if kind == "site":
            return self.rel(val)
        if kind == "gone":
            self.problems.append("file not found in raw HTML: %s in %s" % (parts[0], self.here))
        return v

    def figure(self, image_line, caption):
        """A figure when `image_line` is one picture and `caption` is one italic line, else None."""
        if not re.fullmatch(r"!\[[^\]]*\]\([^)]+\)", image_line.strip()):
            return None
        m = re.fullmatch(r"\*([^*].*[^*]|[^*])\*|_([^_].*[^_]|[^_])_", caption.strip())
        if not m or "![" in caption:
            return None
        return '<figure class="shot">%s<figcaption>%s</figcaption></figure>' % (self.inline(image_line.strip()), self.inline(m.group(1) or m.group(2)))

    def render_inner(self, text):
        sub = Renderer(self.links, self.images, self.ids, self.here, self.static)
        sub.used = self.used
        sub.headings = self.headings
        sub.problems = self.problems
        sub.codes = self.codes
        return sub.render(text)

    @staticmethod
    def cells(line):
        line = line.strip()
        if line.startswith("|"):
            line = line[1:]
        if line.endswith("|"):
            line = line[:-1]
        return [c.strip().replace("\\|", "|") for c in re.split(r"(?<!\\)\|", line)]

    def list_block(self, lines, i):
        """A (possibly nested) list. Items continue on following indented lines."""
        items = []   # (indent, ordered, text lines)
        while i < len(lines):
            line = lines[i]
            m = re.match(r"^(\s*)([-*+]|\d+[.)])\s+(.*)$", line)
            if m:
                items.append([len(m.group(1).expandtabs(4)), bool(re.match(r"\d", m.group(2))), [m.group(3)]])
                i += 1
            elif re.match(r"^\s+```", line) and items:
                # a fenced code block inside an item: kept as it is, after a paragraph break
                code = []
                i += 1
                while i < len(lines) and not lines[i].lstrip().startswith("```"):
                    code.append(lines[i])
                    i += 1
                i += 1
                indent = min((len(c) - len(c.lstrip()) for c in code if c.strip()), default=0)
                self.codes.append("\n".join(c[indent:] for c in code))
                items[-1][2].append("\x02")
                items[-1][2].append("\x03%d\x03" % (len(self.codes) - 1))
                items[-1][2].append("\x02")
                continue
            elif line.strip() and re.match(r"^\s+\S", line) and items:
                items[-1][2].append(line.strip())
                i += 1
            elif not line.strip() and items and i + 1 < len(lines) and re.match(r"^\s+\S", lines[i + 1]) and not re.match(r"^\s*([-*+]|\d+[.)])\s+", lines[i + 1]):
                items[-1][2].append("\x02")   # a paragraph break inside an item
                i += 1
            elif not line.strip() and i + 1 < len(lines) and re.match(r"^\s*([-*+]|\d+[.)])\s+", lines[i + 1]) and items:
                i += 1
            else:
                break
        return self.build_list(items, 0)[0], i

    def build_list(self, items, pos):
        indent = items[pos][0]
        ordered = items[pos][1]
        tag = "ol" if ordered else "ul"
        html_out = "<%s>" % tag
        while pos < len(items) and items[pos][0] >= indent:
            if items[pos][0] > indent:
                sub, pos = self.build_list(items, pos)
                html_out = html_out[:-5] + sub + "</li>" if html_out.endswith("</li>") else html_out + sub
                continue
            parts = " ".join(items[pos][2]).split("\x02")
            paras = [p.strip() for p in parts if p.strip()]
            body, k = "", 1
            while k < len(paras):
                cm = re.fullmatch(r"\x03(\d+)\x03", paras[k])
                if cm:
                    body += "<pre><code>%s</code></pre>" % html.escape(self.codes[int(cm.group(1))])
                    k += 1
                    continue
                fig = self.figure(paras[k], paras[k + 1]) if k + 1 < len(paras) else None
                body += fig if fig else "<p>%s</p>" % self.inline(paras[k])
                k += 2 if fig else 1
            html_out += "<li>%s%s</li>" % (self.inline(parts[0].strip()), body)
            pos += 1
        return html_out + "</%s>" % tag, pos




# ---------------------------------------------------------------- page chrome

def tab_label(title):
    """A short tab name: the title up to its first colon or bracket."""
    short = re.split(r"\s*[:(]", title, maxsplit=1)[0].strip()
    return short if len(short) >= 3 else title


def side_nav(label, items, out_url):
    """The left tab column of a section: items are (url, title, group); the current page is marked, a group name is shown where the group changes.
    The list sits in a details element: always open on a wide screen, folded on a phone (assets/theme-button.js sets that)."""
    up = "../" * len(Path(out_url).parent.parts)
    li, last = "", None
    for u, t, g in items:
        if g and g != last:
            li += '<li class="grp">%s</li>' % html.escape(g)
        last = g
        li += '<li><a href="%s%s"%s>%s</a></li>' % (up, u, ' aria-current="page"' if u == out_url else "", html.escape(tab_label(t)))
    return ('<nav class="tabs" aria-label="%s pages"><details class="tabsd" open><summary>%s</summary><ul>%s</ul></details></nav>'
            % (html.escape(label), html.escape(label), li))


def page(out_url, title, body, description="", extra_head="", body_class="", side=""):
    up = "../" * len(Path(out_url).parent.parts)
    section = out_url.split("/")[0] if "/" in out_url else out_url
    section_url = {"docs": "docs/index.html", "dev": "dev/index.html"}.get(section, out_url)
    if side:
        body = '<div class="split">%s<div class="pane">%s</div></div>' % (side, body)
        body_class = (body_class + " has-split").strip()

    def cur(u):
        return u == out_url or (u == section_url)
    nav = "".join('<a href="%s%s"%s>%s</a>' % (up, u, ' aria-current="page"' if cur(u) else "", html.escape(t)) for u, t in NAV)
    desc = '<meta name="description" content="%s">' % html.escape(description, quote=True) if description else ""
    # social cards need an absolute address: it is written only when the build is given the public address of the site (--base-url)
    social = (BASE_URL.rstrip("/") + "/" if BASE_URL else up) + SOCIAL_IMAGE
    head_meta = "\n".join([
        '<link rel="icon" type="image/png" href="%sassets/brand/paddy-mascot.png">' % up,
        '<meta property="og:type" content="website">',
        '<meta property="og:site_name" content="%s">' % html.escape(SITE, quote=True),
        '<meta property="og:title" content="%s">' % html.escape(title + " | " + SITE, quote=True),
        '<meta property="og:image" content="%s">' % html.escape(social, quote=True),
        '<meta property="og:image:alt" content="Paddy, a smiling touch screen with raised arms.">',
        '<meta name="twitter:card" content="summary_large_image">',
        '<meta name="twitter:image" content="%s">' % html.escape(social, quote=True)])
    if description:
        head_meta += '\n<meta property="og:description" content="%s">' % html.escape(description, quote=True)
    return """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>%(title)s</title>
%(desc)s
%(meta)s
<link rel="stylesheet" href="%(up)sassets/site.css">
<script src="%(up)sassets/theme.js"></script>
%(extra)s</head>
<body class="%(cls)s">
<a class="skip" href="#main">Skip to the page</a>
<header class="top"><div class="bar">
<a class="brand" href="%(up)sindex.html"><span class="mark" aria-hidden="true"></span><span>%(site)s</span></a>
<nav aria-label="Site">%(nav)s</nav>
<button type="button" id="theme" class="themebtn" aria-label="Switch between light and dark">Light/dark</button>
</div>
<div class="searchbar"><form id="sitesearch" class="sitesearch" role="search" action="%(up)ssearch.html" method="get" data-base="%(up)s" data-index="%(up)sassets/search-index.js">
<label class="vh" for="sitesearch-q">Search the guide</label>
<input id="sitesearch-q" name="q" type="search" placeholder="Search the guide" autocomplete="off" role="combobox" aria-autocomplete="list" aria-expanded="false" aria-controls="sitesearch-results">
<ul id="sitesearch-results" class="results" role="listbox" aria-label="Search results" hidden></ul>
</form></div></header>
<main id="main">
%(body)s
</main>
<footer class="foot"><div class="wrap"><p>%(disc)s</p>
<p class="small">This site sets no cookies and loads nothing from other sites. Paddy is pre-1.0. <a href="%(up)sdocs/support.html">Support Paddy</a></p></div></footer>
<script src="%(up)sassets/theme-button.js"></script>
<script src="%(up)sassets/search.js"></script>
</body>
</html>
""" % dict(title=html.escape(title) + " | " + SITE, desc=desc, up=up, extra=extra_head, cls=body_class, site=SITE, nav=nav, body=body, disc=DISCLAIMER, meta=head_meta)


def toc(headings):
    hs = [h for h in headings if h[0] == 2]
    if len(hs) < 4:
        return ""
    return '<nav class="toc" aria-label="On this page"><strong>On this page</strong><ul>%s</ul></nav>' % "".join(
        '<li><a href="#%s">%s</a></li>' % (i, html.escape(t)) for _, i, t in hs)


def redirect_page(old_url, new_url):
    """A small page at an old address. It sends the visitor to the new page and keeps a #section."""
    return ('<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">'
            '<title>This page moved | %s</title><meta http-equiv="refresh" content="0; url=%s">'
            '<link rel="canonical" href="%s"><script>location.replace("%s" + location.hash);</script></head>'
            '<body><p>This page moved to <a href="%s">%s</a>.</p></body></html>\n' % (SITE, new_url, new_url, new_url, new_url, new_url))


# ---------------------------------------------------------------- the build

def strip_comments(text):
    """Drop HTML comment lines (the pitch and clients markers) from Markdown, but not inside fenced code."""
    parts = re.split(r"(```.*?```)", text, flags=re.S)
    return "".join(x if x.startswith("```") else re.sub(r"<!--.*?-->[ \t]*\n?", "", x, flags=re.S) for x in parts)


def read(p):
    text = Path(p).read_text(encoding="utf-8")
    return strip_comments(text) if str(p).endswith(".md") else text


def write(out, rel, text):
    p = out / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding="utf-8")


def copy(out, rel, src):
    p = out / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, p)


def split_front(text):
    """(meta, body): an optional block of `key: value` lines between two lines of three hyphens at the top of the file."""
    m = re.match(r"^---\n(.*?)\n---\n", text, re.S)
    if not m:
        return {}, text
    meta = {}
    for line in m.group(1).split("\n"):
        k, _, v = line.partition(":")
        if k.strip():
            meta[k.strip()] = v.strip()
    return meta, text[m.end():]


def first_title(md, fallback):
    m = re.search(r"^#\s+(.+?)\s*$", md, re.M)
    return re.sub(r"[`*]", "", m.group(1)) if m else fallback


def summary(md):
    """The first plain paragraph after the title, for the page list."""
    for block in re.split(r"\n\s*\n", md):
        b = block.strip()
        if not b or b.startswith(("#", "|", "```", ">", "!", "<", "-", "*")) or re.match(r"^\d+\.", b):
            continue
        b = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", b)
        b = re.sub(r"[`*_]|<[^>]+>", "", b)
        b = " ".join(b.split())
        return b[:220] + ("..." if len(b) > 220 else "")
    return ""


def plain_text(md):
    t = re.sub(r"```.*?```", " ", md, flags=re.S)
    t = re.sub(r"!\[[^\]]*\]\([^)]*\)", " ", t)
    t = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", t)
    t = re.sub(r"<[^>]+>|[`*_#>|]", " ", t)
    return " ".join(t.split())


def build(out, base_url=""):
    global BASE_URL
    BASE_URL = base_url
    out = Path(out)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    rel = lambda p: p.relative_to(ROOT).as_posix()
    docs = {}      # section name -> [(path, meta, body)]
    links = {}
    for name, folder, outdir in SECTIONS:
        rows = []
        for d in sorted((ROOT / folder).glob("*.md")):
            meta, body = split_front(read(d))
            rows.append((d, meta, body))
            links[rel(d)] = "index.html" if (name == "Users" and d.stem == "index") else "%s/%s.html" % (outdir, d.stem)
        docs[name] = rows
    if "docs/user/index.md" not in links:
        raise BuildError("docs/user/index.md (the home page) is missing")
    if len(set(links.values())) != len(links.values()):
        raise BuildError("two source files map to one page address")

    images, static = {}, {}
    img_dir = ROOT / IMG_DIR
    if img_dir.exists():
        for f in sorted(img_dir.iterdir()):
            if f.is_file() and f.suffix.lower() in (".png", ".svg", ".gif", ".jpg", ".jpeg", ".webp"):
                images[rel(f)] = "img/" + f.name
    for folder, site_dir in STATIC_DIRS:
        for f in sorted((ROOT / folder).rglob("*")):
            if f.is_file():
                static[rel(f)] = site_dir + "/" + f.relative_to(ROOT / folder).as_posix()

    texts = [(rel(d), body) for rows in docs.values() for d, _, body in rows]
    ids, problems, rendered = {}, [], {}
    for pass_no in (1, 2):
        for key, text in texts:
            r = Renderer(links, images, ids, key, static)
            body = r.render(text)
            ids[links[key]] = {h[1] for h in r.headings}
            if pass_no == 2:
                rendered[key] = (body, r)
                problems += r.problems

    used_images = set()
    for body, _ in rendered.values():
        used_images.update(re.findall(r'(?:src|srcset)="(?:\.\./)*(img/[^"\s,]+)', body))

    # ---- assets, installer files, pictures
    for name in ("site.css", "theme.js", "theme-button.js", "search.js"):
        copy(out, "assets/" + name, SRC / "assets" / name)
    for name in BRAND_FILES:
        copy(out, "assets/brand/" + name, SRC / "assets" / "brand" / name)
    for u in sorted(used_images):
        copy(out, u, img_dir / Path(u).name)
    for repo_path, url in static.items():
        copy(out, url, ROOT / repo_path)

    # ---- one page per doc, with its section's left column
    index_rows, sections = [], {}
    for name, folder, outdir in SECTIONS:
        rows = []
        for d, meta, body in docs[name]:
            if links[rel(d)] == "index.html":
                continue
            rows.append((links[rel(d)], meta.get("title") or first_title(body, d.stem.replace("-", " ").capitalize()),
                         meta.get("summary") or summary(body), d, meta.get("group", ""), int(meta.get("order", "999") or 999)))
        rows.sort(key=lambda r: (r[5], r[1].lower()))
        sections[name] = rows
    for name, folder, outdir in SECTIONS:
        first = [("%s/index.html" % outdir, "All %s pages" % name.lower(), "")]
        items = first + [(u, t, g) for u, t, _, _, g, _ in sections[name]]
        for url, title, summ, d, group, _ in sections[name]:
            body, r = rendered[rel(d)]
            write(out, url, page(url, title, '<div class="wrap prose">%s%s</div>' % (toc(r.headings), body), summ, side=side_nav(name, items, url)))
            index_rows.append({"title": title, "url": url, "summary": summ, "text": plain_text(read(d))})

        cards, last = "", None
        for u, t, sm, _, g, _ in sections[name]:
            if g != last:
                cards += ("</ul>" if last is not None else "") + '<h2>%s</h2><ul class="pagelist">' % html.escape(g or "More")
            last = g
            cards += '<li><a href="../%s">%s</a><span class="s">%s</span></li>' % (html.escape(u), html.escape(t), html.escape(sm))
        cards += "</ul>" if cards else ""
        intro = {"Users": "<h1>Users</h1><p>Set up Paddy, use it every day, and fix what is not working. Pick a page, or use the search box at the top.</p>",
                 "Developers": "<h1>Developers</h1><p>How Paddy is put together, how to run its tests, and the API the screens use.</p>"}[name]
        sdesc = {"Users": "Every page for people who use Paddy.", "Developers": "Architecture, tests and the API."}[name]
        write(out, "%s/index.html" % outdir, page("%s/index.html" % outdir, name, '<div class="wrap prose">%s%s</div>' % (intro, cards), sdesc,
                                                  side=side_nav(name, items, "%s/index.html" % outdir)))
        index_rows.append({"title": name, "url": "%s/index.html" % outdir, "summary": sdesc, "text": ""})

    # ---- home: the hero from home-intro.html, then the body of docs/user/index.md without its title and lead paragraph
    hbody, hr = rendered["docs/user/index.md"]
    hbody = re.sub(r"<h1[^>]*>.*?</h1>", "", hbody, count=1, flags=re.S)
    hbody = re.sub(r"<p>.*?</p>", "", hbody, count=1, flags=re.S)
    home_intro = pitchlib.fill_hero((SRC / "home-intro.html").read_text(encoding="utf-8"))
    pitch = pitchlib.parse()
    write(out, "index.html", page("index.html", pitch["tagline"].rstrip("."), home_intro + '<div class="wrap prose">' + hbody + "</div>",
                                  "%s %s" % (pitch["tagline"], pitch["description"])))
    index_rows.append({"title": "Home", "url": "index.html", "summary": TAGLINE, "text": plain_text(docs["Users"][[d.stem for d, _, _ in docs["Users"]].index("index")][2])})

    # ---- searchable page list
    search_js = "window.SEARCH_INDEX=" + json.dumps(
        [{"t": r["title"], "u": r["url"], "s": r["summary"], "x": r["text"][:6000]} for r in index_rows], ensure_ascii=False) + ";\n"
    write(out, "assets/search-index.js", search_js)
    lst = "".join('<li data-t="%s"><a href="%s">%s</a><span class="s">%s</span></li>' % (
        html.escape((r["title"] + " " + r["summary"]).lower(), quote=True), html.escape(r["url"]), html.escape(r["title"]), html.escape(r["summary"]))
        for r in sorted(index_rows, key=lambda r: r["title"].lower()))
    body = ('<div class="wrap"><h1>Search</h1><p>Type in the box at the top to filter this list by title, or by the full text of every page.</p>'
            '<p id="count" class="small" aria-live="polite"></p><ul id="pages" class="pagelist">%s</ul>'
            '<noscript><p>Search needs JavaScript. The list above shows every page.</p></noscript></div>') % lst
    write(out, "search.html", page("search.html", "Search", body, "Every page of the documentation, with search."))

    # ---- the old page addresses
    for slug in LEGACY:
        target = next((u for u in links.values() if u.endswith("/%s.html" % slug)), None)
        if not target:
            problems.append("no page for the old address %s.html" % slug)
            continue
        write(out, slug + ".html", redirect_page(slug + ".html", target))

    # a page that was renamed: the old address sends the visitor to the new page (AI Watch was called Print watch)
    for old, new in RENAMED.items():
        target = next((u for u in links.values() if u.endswith("/%s.html" % new)), None)
        if not target:
            problems.append("no page %s.html for the renamed address %s.html" % (new, old))
            continue
        write(out, old + ".html", redirect_page(old + ".html", target))

    write(out, ".nojekyll", "")
    return problems


def report(out, problems):
    total, n = 0, 0
    for f in Path(out).rglob("*"):
        if f.is_file():
            total += f.stat().st_size
            n += 1
    print("docs-site built: %s" % out)
    print("files: %d, total %.2f MB" % (n, total / 1e6))
    for p in sorted(set(problems)):
        print("PROBLEM: " + p)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=str(DEFAULT_OUT))
    ap.add_argument("--base-url", default="", help="the public address of the site; when given, the social image address is absolute")
    a = ap.parse_args()
    try:
        problems = build(a.out, a.base_url)
    except (BuildError, OSError) as e:
        print("docs-site build failed: %s. Run it from a full checkout of the repository." % e, file=sys.stderr)
        return 1
    report(a.out, problems)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
