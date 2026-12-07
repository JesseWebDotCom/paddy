#!/usr/bin/env python3
"""Draw the device-framed pictures: the two for the README and the docs front page, and the frame-* ones the docs pages use.

  docs/img/hero-tab5.svg          the Tab5 home screen (from the Tab5 simulator) in a landscape Tab5 frame
  docs/img/hero-iphone-light.svg  the web app (from the demo server) in an iPhone frame held sideways, light theme
  docs/img/hero-iphone-dark.svg   the same in the dark theme

Only our own demo and simulator pictures go in, never a photo of a real unit. The screenshot is embedded in the SVG as a data
URI, because GitHub does not load a file that an SVG points at. Standard library only. Run: python3 tools/mkframes.py
"""
import base64
import struct
from pathlib import Path

IMG = Path(__file__).resolve().parents[1] / "docs" / "img"


def png_size(p):
    d = p.read_bytes()[:24]
    return struct.unpack(">II", d[16:24])


def data_uri(p):
    return "data:image/png;base64," + base64.b64encode(p.read_bytes()).decode()


def device(shot, name, bezel, radius, inner, body, edge, extra=""):
    """A rounded body around the screenshot with a soft shadow; the screen's corners are rounded too."""
    sw, sh = png_size(shot)
    w, h = sw + 2 * bezel, sh + 2 * bezel
    pad = 40  # room for the shadow
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 {w + 2 * pad} {h + 2 * pad}" width="{(w + 2 * pad) // 2}" role="img" aria-label="{name}">
<defs>
<filter id="sh" x="-10%" y="-10%" width="120%" height="125%"><feDropShadow dx="0" dy="14" stdDeviation="16" flood-color="#000" flood-opacity="0.35"/></filter>
<clipPath id="scr"><rect x="{pad + bezel}" y="{pad + bezel}" width="{sw}" height="{sh}" rx="{inner}"/></clipPath>
</defs>
<rect x="{pad}" y="{pad}" width="{w}" height="{h}" rx="{radius}" fill="{body}" stroke="{edge}" stroke-width="4" filter="url(#sh)"/>
<image x="{pad + bezel}" y="{pad + bezel}" width="{sw}" height="{sh}" clip-path="url(#scr)" href="{data_uri(shot)}" xlink:href="{data_uri(shot)}"/>
{extra.format(pad=pad, w=w, h=h, bezel=bezel, sw=sw, sh=sh)}
</svg>
'''
    return svg


def tab5(shot_name="tab5-printing.png", out="hero-tab5.svg", label="the front page during a print"):
    # the front camera sits in the top bezel; a small lens dot is enough
    shot = IMG / shot_name
    sw, sh = png_size(shot)
    pad, bezel = 40, 44
    extra = '<circle cx="%d" cy="%d" r="8" fill="#0b0c0e" stroke="#33363c" stroke-width="2"/>' % (pad + bezel + sw // 2, pad + bezel // 2)
    (IMG / out).write_text(device(shot, "Paddy on an M5Stack Tab5: " + label, bezel, 56, 18, "#1b1d21", "#33363c", extra), encoding="utf-8")


def iphone(shot_name, out, label):
    """An iPhone held sideways: the home page is drawn for a wide screen. No island over the screen, it would hide the app's own top bar."""
    shot = IMG / shot_name
    sw, sh = png_size(shot)
    pad, bezel = 40, 22
    extra = '<rect x="%d" y="%d" width="90" height="6" rx="3" fill="#2a2c30"/>' % (pad + 220, pad - 2)
    (IMG / out).write_text(device(shot, "Paddy's web app on an iPhone: " + label, bezel, 62, 44, "#0e0f11", "#3a3d43", extra), encoding="utf-8")


def main():
    tab5()
    for th in ("light", "dark"):
        iphone("web-phone-printing-%s.png" % th, "hero-iphone-%s.svg" % th, "the front page during a print")
    # framed pictures for the docs pages that show a device
    tab5("tab5-warning.png", "frame-tab5-warning.svg", "AI Watch asks you to check the print")
    iphone("web-phone-ai-warning-light.png", "frame-iphone-ai-warning.svg", "AI Watch asks you to check the print")
    iphone("web-phone-ready-hot-light.png", "frame-iphone-ready-hot.svg", "ready, with the plate still hot")
    print("wrote the hero and frame-* pictures in docs/img")


if __name__ == "__main__":
    main()
