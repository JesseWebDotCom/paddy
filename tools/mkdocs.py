#!/usr/bin/env python3
"""Builds the docs site (plain HTML, no dependencies) into docs/. Run: python3 tools/mkdocs.py

Each page is a file in tools/docs-src/<slug>.html. Its first line is <!-- title: The page title -->, the rest is the body.
The page list and the order of the header links are NAV below. Edit the source files, then run this script.
"""
import os, html, re, filecmp

OUT = os.path.join(os.path.dirname(__file__), '..', 'docs')
SITE = 'Paddy'
NAV = [('index', 'Home'), ('quickstart', 'Quickstart'), ('connect-printer', 'Connect your printer'), ('server', 'Set up the server'),
       ('clients', 'Set up a screen'), ('web-app', 'Web app'), ('tab5-guide', 'Tab5'), ('tab5-install', 'Tab5 installer'),
       ('printing', 'Print'), ('library-and-timelapse', 'Library and timelapse'), ('using-paddy', 'Using Paddy'), ('alerts', 'Alerts'),
       ('remote-access', 'Away from home'), ('security', 'Security'), ('api', 'API'), ('printers', 'Printers'), ('screens', 'Screens'),
       ('troubleshooting', 'Troubleshooting'), ('faq', 'FAQ'), ('develop', 'Develop')]

CSS = """
:root{--bg:#f4f6f9;--fg:#0f1218;--dim:#566070;--card:#e8ecf1;--card2:#dce1e8;--line:#cfd5de;--acc:#1a6dff;--code:#e8ecf1;--glow:#1a6dff;--gm:12%}
@media (prefers-color-scheme:dark){:root{--bg:#101114;--fg:#f5f6f8;--dim:#a6adb8;--card:#1c1e23;--card2:#282b31;--line:#33363e;--acc:#4d8dff;--code:#1c1e23;--glow:#1f74ff;--gm:22%}}
*{box-sizing:border-box}
html{background:var(--bg)}
body{margin:0;color:var(--fg);font:18px/1.6 ui-sans-serif,system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;min-height:100vh;
 background:radial-gradient(ellipse 80% 520px at 50% 0,color-mix(in srgb,var(--glow) var(--gm),var(--bg)),var(--bg) 78%) no-repeat,var(--bg)}
a{color:var(--acc)}
header{padding:16px 20px;display:flex;flex-wrap:wrap;gap:12px 28px;align-items:center;max-width:1000px;margin:0 auto}
.brand{display:flex;align-items:center;gap:12px;font-size:26px;font-weight:800;letter-spacing:-.5px;color:var(--fg);text-decoration:none}
.brand img{width:auto;height:40px;border:0;border-radius:0}
nav{display:flex;flex-wrap:wrap;gap:6px;font-size:15px}
nav a{text-decoration:none;color:var(--dim);padding:7px 14px;border-radius:999px}
nav a:hover{background:var(--card)}nav a[aria-current]{background:var(--acc);color:#fff;font-weight:600}
main{max-width:760px;margin:0 auto;padding:20px 20px 80px}
h1{font-size:40px;line-height:1.15;margin:.3em 0 .4em;letter-spacing:-1px}
h2{font-size:25px;margin:1.9em 0 .4em;letter-spacing:-.3px}h3{font-size:19px;margin:1.4em 0 .3em}
.lead{font-size:21px;color:var(--dim)}
code,pre{font:15px/1.5 ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;background:var(--code);border-radius:12px}
code{padding:2px 7px}pre{padding:16px 18px;overflow:auto;border:1px solid var(--line)}pre code{padding:0;background:none}
table{border-collapse:separate;border-spacing:0;width:100%;margin:1.2em 0;font-size:16px;background:var(--card);border-radius:18px;overflow:hidden}
th,td{border-bottom:1px solid var(--line);padding:11px 16px;text-align:left;vertical-align:top}tr:last-child td{border-bottom:0}th{color:var(--dim);font-weight:600;font-size:14px;text-transform:none}
img{max-width:100%;height:auto;border-radius:18px;border:1px solid var(--line)}
figure{margin:1.4em 0}figcaption{font-size:15px;color:var(--dim);margin-top:8px}
.note{background:var(--card);border-radius:18px;border-left:6px solid var(--acc);padding:14px 20px;margin:1.4em 0}
.warn{border-left-color:#f6b73c}
footer{max-width:1000px;margin:0 auto;padding:28px 20px;font-size:14px;color:var(--dim);text-align:center}
.row{display:flex;gap:18px;flex-wrap:wrap;align-items:flex-start}.row figure{flex:1 1 220px;margin:0}
ol li,ul li{margin:.35em 0}
.hero{text-align:center;padding:30px 0 10px}.hero img{width:auto;height:110px;border:0;border-radius:0}
.hero h1{font-size:46px}.hero .lead{max-width:620px;margin:0 auto}
@media (prefers-reduced-motion:no-preference){.hero img{animation:spin 1.2s cubic-bezier(.3,.7,.2,1) both}}
@keyframes spin{from{transform:rotate(-120deg);opacity:0}to{transform:none;opacity:1}}
picture{display:block}
code{overflow-wrap:anywhere}
@media (max-width:640px){table{display:block;overflow-x:auto;-webkit-overflow-scrolling:touch}th,td{padding:9px 12px}}
.shot{max-width:100%}.shot.phone{max-width:260px}
details{margin:1.2em 0}summary{cursor:pointer;font-weight:600}
.next{background:var(--card);border-radius:18px;padding:16px 22px;margin:2.2em 0 0}.next h2{margin:0 0 .3em;font-size:22px}
"""

def page(slug, title, body):
    nav = ''.join(f'<a href="{s}.html"{" aria-current=page" if s==slug else ""}>{t}</a>' for s, t in NAV)
    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{html.escape(title)} | Paddy</title><link rel="icon" type="image/png" sizes="32x32" href="img/favicon-32.png"><link rel="icon" type="image/png" sizes="16x16" href="img/favicon-16.png"><link rel="apple-touch-icon" href="img/icon.png"><meta property="og:image" content="img/og.png"><meta property="og:title" content="{html.escape(title)} | Paddy"><link rel="stylesheet" href="style.css"></head>
<body><header><a class="brand" href="index.html"><img src="img/mascot.png" alt="">Paddy</a><nav>{nav}</nav></header>
<main>{body}</main>
<footer>Paddy for Bambu Lab printers. Unofficial. Not endorsed by Bambu Lab. MIT license.</footer>
</body></html>"""

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'docs-src')
P = {}
for slug, _ in NAV:
    path = os.path.join(SRC, slug + '.html')
    if not os.path.exists(path):
        raise SystemExit('Missing page source: ' + path)
    text = open(path, encoding='utf-8').read()
    first, _, rest = text.partition('\n')
    m = re.match(r'<!-- title: (.+) -->$', first.strip())
    if not m:
        raise SystemExit(path + ': the first line must be <!-- title: The page title -->')
    P[slug] = (m.group(1), rest)
extra = sorted(f[:-5] for f in os.listdir(SRC) if f.endswith('.html')and f[:-5] not in P)
if extra:
    raise SystemExit('Page source not in NAV: ' + ', '.join(extra))

os.makedirs(os.path.join(OUT, 'img'), exist_ok=True)
import shutil
ROOT = os.path.join(os.path.dirname(__file__), '..')
for src, dst in (('web/icons/mascot.png', 'img/mascot.png'), ('web/icons/favicon-32.png', 'img/favicon-32.png'), ('web/icons/favicon-16.png', 'img/favicon-16.png'), ('brand/paddy-og-1280x640.png', 'img/og.png')):
    if not os.path.exists(os.path.join(OUT, dst)) or not filecmp.cmp(os.path.join(ROOT, src), os.path.join(OUT, dst), shallow=False):
        shutil.copy(os.path.join(ROOT, src), os.path.join(OUT, dst))
if not os.path.exists(os.path.join(OUT, 'img/icon.png')) or not filecmp.cmp(os.path.join(ROOT, 'web/icons/icon-192.png'), os.path.join(OUT, 'img/icon.png'), shallow=False):
    shutil.copy(os.path.join(ROOT, 'web/icons/icon-192.png'), os.path.join(OUT, 'img/icon.png'))
open(os.path.join(OUT, 'style.css'), 'w').write(CSS.strip() + '\n')
open(os.path.join(OUT, '.nojekyll'), 'w').write('')
for slug, (title, body) in P.items():
    open(os.path.join(OUT, slug + '.html'), 'w').write(page(slug, title, body.strip()) + '\n')
print('wrote', len(P), 'pages')
