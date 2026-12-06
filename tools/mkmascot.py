#!/usr/bin/env python3
"""Builds every raster that uses the Paddy mascot from ONE source PNG (default brand/Paddy-Touchscreen-Mascot-1024.png).

  python3 tools/mkmascot.py [--src path/to/mascot.png]

Writes: web/icons/mascot.png and favicons, docs/img/mascot.png, brand/paddy-og-1280x640.png, and the Tab5 picture
arrays tab5/components/paddy_ui/paddy_mascot.c (LV_COLOR_FORMAT_RGB565A8, const in flash). The PWA icons come from
`go run ./tools/mkicons`, which reads the same source. Needs Pillow (pip install pillow). The artwork is never redrawn,
only cropped, scaled and placed.

  python3 tools/mkmascot.py --poses

Builds the pose pictures from brand/poses/<state>.png (see brand/poses/README.md):
  web/img/poses/<state>.png, <state>@2x.png, <state>.webp, <state>@2x.webp   web app, 1x = 240 px and 2x = 480 px on the long side,
                                                                              with a thin white sticker edge (see sticker())
  docs/img/paddy-ready.png                                                    the ready pose for the README header
  internal/server/poses/<state>.png                                           embedded in the Go binary (go:embed), 384 px on the
                                                                              long side, 256 colors with alpha, about 40 KB each
The Tab5 gets its poses from the server, not from flash (the OTA slot is nearly full): GET /api/mascot/<state> turns the
embedded PNG into raw LVGL RGB565A8 data (internal/server/mascot.go documents the format), so there is no Tab5 file here.
"""
import argparse, hashlib, os
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
NAVY = (0x12, 0x21, 0x44, 255)
BIG_W, SMALL_W = 288, 128  # Tab5 picture widths in pixels


def scale(im, w):
    h = max(1, round(im.height * w / im.width))
    return im.convert('RGBa').resize((w, h), Image.LANCZOS).convert('RGBA')


def square(im, n, pad=0.06):
    c = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    s = scale(im, round(n * (1 - 2 * pad)))
    c.alpha_composite(s, ((n - s.width) // 2, (n - s.height) // 2))
    return c


def c_array(name, im):
    """RGB565 plane then A8 plane, the layout LVGL reads for RGB565A8 (stride = 2 * width)."""
    px = im.load()
    rgb, a = bytearray(), bytearray()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, al = px[x, y]
            v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
            rgb += bytes((v & 255, v >> 8))
            a.append(al)
    data = bytes(rgb + a)
    body = ',\n'.join('    ' + ', '.join('0x%02x' % b for b in data[i:i + 16]) for i in range(0, len(data), 16))
    return f"""static const uint8_t {name}_map[] = {{
{body}
}};

const lv_image_dsc_t {name} = {{
    .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565A8, .w = {im.width}, .h = {im.height}, .stride = {im.width * 2}}},
    .data_size = sizeof({name}_map),
    .data = {name}_map,
}};
"""


def fit(im, n):
    """Scale so the long side is n pixels (never enlarges)."""
    k = n / max(im.size)
    if k >= 1:
        return im.copy()
    return im.convert('RGBa').resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.LANCZOS).convert('RGBA')


def sticker(im, n):
    """The pose scaled to fit n x n pixels with a thin white edge all round, like a sticker, so the navy outline of the
    artwork stays visible on the dark theme as well as the light one. The edge is 1.6 percent of n; the artwork itself is
    not changed. Only the edge and the room for it are added."""
    r = max(2, round(n * 0.016))
    art = fit(im, n - 2 * (r + 1))
    pad = r + 1
    c = Image.new('RGBA', (art.width + 2 * pad, art.height + 2 * pad), (0, 0, 0, 0))
    c.alpha_composite(art, (pad, pad))
    mask = c.getchannel('A').point(lambda v: 255 if v > 8 else 0)
    grown = mask
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if dx * dx + dy * dy <= r * r + r // 2:
                grown = ImageChops.lighter(grown, ImageChops.offset(mask, dx, dy))
    grown = grown.filter(ImageFilter.GaussianBlur(0.6))
    edge = Image.new('RGBA', c.size, (255, 255, 255, 0))
    edge.putalpha(grown)
    edge.alpha_composite(c)
    return edge


def palette_png(im, path):
    """A 256 color PNG with per-color alpha: a third of the size of the RGBA file, no visible change at these sizes."""
    q = im.quantize(colors=256, method=Image.FASTOCTREE, dither=Image.NONE)
    q.save(path, optimize=True)


def build_poses():
    src_dir = os.path.join(ROOT, 'brand/poses')
    names = sorted(f[:-4] for f in os.listdir(src_dir) if f.endswith('.png'))
    web = os.path.join(ROOT, 'web/img/poses')
    srv = os.path.join(ROOT, 'internal/server/poses')
    for d in (web, srv):
        os.makedirs(d, exist_ok=True)
        for f in os.listdir(d):  # a pose that was removed from brand/poses goes away here too
            if f[:f.index('.')].split('@')[0] not in names:
                os.remove(os.path.join(d, f))
    for n in names:
        im = Image.open(os.path.join(src_dir, n + '.png')).convert('RGBA')
        im = im.crop(im.getchannel('A').point(lambda v: 255 if v > 8 else 0).getbbox())
        for suffix, px in (('', 240), ('@2x', 480)):
            r = sticker(im, px)
            palette_png(r, os.path.join(web, f'{n}{suffix}.png'))
            r.save(os.path.join(web, f'{n}{suffix}.webp'), 'WEBP', quality=88, method=6)
        palette_png(sticker(im, 384), os.path.join(srv, n + '.png'))
        if n == 'ready':  # the README header and the docs read this one
            palette_png(sticker(im, 480), os.path.join(ROOT, 'docs/img/paddy-ready.png'))
    total = sum(os.path.getsize(os.path.join(srv, f)) for f in os.listdir(srv))
    print(f'{len(names)} poses: web/img/poses, internal/server/poses ({total // 1024} KB embedded)')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', default=os.path.join(ROOT, 'brand/Paddy-Touchscreen-Mascot-1024.png'))
    ap.add_argument('--poses', action='store_true', help='build only the pose pictures')
    args = ap.parse_args()
    if args.poses:
        build_poses()
        return
    src = args.src
    raw = open(src, 'rb').read()
    sha = hashlib.sha256(raw).hexdigest()
    im = Image.open(src).convert('RGBA')
    crop = im.crop(im.getchannel('A').getbbox())  # drop the empty margin; nothing is redrawn

    def out(rel):
        p = os.path.join(ROOT, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        return p

    scale(crop, 480).save(out("web/icons/mascot.png"), optimize=True)
    scale(crop, 640).save(out('docs/img/mascot.png'), optimize=True)
    for n in (32, 16):
        square(im.crop(im.getchannel('A').getbbox()), n, 0.0).save(out(f'web/icons/favicon-{n}.png'), optimize=True)

    # social image: flat brand background, mascot, wordmark
    og = Image.new('RGBA', (1280, 640), NAVY)
    m = scale(crop, 520)
    og.alpha_composite(m, (90, (640 - m.height) // 2))
    d = ImageDraw.Draw(og)
    font = ImageFont.truetype(os.path.join(ROOT, 'tab5/components/paddy_ui/fonts/Montserrat-Medium.ttf'), 150)
    small = ImageFont.truetype(os.path.join(ROOT, 'tab5/components/paddy_ui/fonts/Montserrat-Medium.ttf'), 42)
    d.text((660, 205), 'Paddy', font=font, fill=(255, 255, 255, 255))
    d.text((666, 390), 'A touch screen for your', font=small, fill=(0x9d, 0xf6, 0xe1, 255))
    d.text((666, 445), 'Bambu Lab printer', font=small, fill=(0x9d, 0xf6, 0xe1, 255))
    og.convert('RGB').save(out('brand/paddy-og-1280x640.png'), optimize=True)

    big, sm = scale(crop, BIG_W), scale(crop, SMALL_W)
    open(out('tab5/components/paddy_ui/paddy_mascot.c'), 'w').write(
        f"""/* Generated by tools/mkmascot.py. Do not edit. The Paddy mascot, cropped and scaled, never redrawn.
 * source-sha256: {sha}
 * Two sizes, RGB565A8, const in flash (no PNG decoding and no RAM copy). */
#include "paddy_mascot.h"

{c_array('paddy_mascot_big', big)}
{c_array('paddy_mascot_small', sm)}""")
    build_poses()
    print('mascot assets written from', src, sha[:12])


main()
