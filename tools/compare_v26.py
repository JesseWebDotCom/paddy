#!/usr/bin/env python3
"""Side-by-side of the Tab5 simulator's screens and design/mockups/home-v26.html, each at 1280x720, with a pixel difference.

  make -C tab5/sim            # writes the sim shots (tab5/sim/shots/*.png)
  python3 tools/compare_v26.py [OUT_DIR]

Needs Google Chrome (headless, for the mock) and sips (macOS). Output: OUT_DIR/<state>.png with ours on the left and the mock on the right,
and a line per state with the mean absolute difference (0 to 255, over the red channel, every fourth pixel). The mock uses a bold system
font and icon outlines the firmware does not have (it has Montserrat Medium only), so a difference of a few tens is expected on text-heavy
screens; layout, sizes and colors are what to read in the pictures."""
import os, struct, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
POLISHED = len(sys.argv) > 2 and sys.argv[2] == "v27" # python3 tools/compare_v26.py OUT_DIR v27: against home-v27-polished.html (dark pro and light)
MOCK = os.path.join(ROOT, "design/mockups/home-v27-polished.html" if POLISHED else "design/mockups/home-v26.html")
SHOTS = os.path.join(ROOT, "tab5/sim/shots")
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
PAIRS = [("1-printing", "v21-printing", 0), ("2-warming", "v21-warming", 1), ("3-ready", "cmp-3-ready", 2), ("4-done-hot", "cmp-4-done-hot", 3),
         ("5-done-cool", "cmp-5-done-cool", 4), ("6-warning", "v21-ai-warning", 5), ("7-error", "v21-ai-error", 6),
         ("8-page-printer", "cmp-8-printer", 7), ("9-page-print", "cmp-9-print", 8), ("10-saver-1", "saver-dim-first-spot", 9),
         ("11-saver-2", "saver-dim-second-spot", 10)]


if POLISHED:
    PAIRS = [("1-print-dark", "cmp27-1-print-dark", 0), ("2-warning-dark", "cmp27-2-warning-dark", 1), ("3-done-dark", "cmp27-3-done-dark", 2),
             ("4-print-light", "v21-printing", 3)]


def bmp(png, out):
    subprocess.run(["sips", "-s", "format", "bmp", png, "--out", out], capture_output=True, check=True)


def read(path):
    b = open(path, "rb").read()
    off = struct.unpack("<I", b[10:14])[0]
    w, h = struct.unpack("<ii", b[18:26])
    bpp = struct.unpack("<H", b[28:30])[0] // 8
    rs = (w * bpp + 3) // 4 * 4
    top = h < 0
    h = abs(h)
    rows = []
    for y in range(h):
        sy = y if top else h - 1 - y
        r = b[off + sy * rs: off + sy * rs + w * bpp]
        o = bytearray()
        for x in range(w):
            o += r[x * bpp: x * bpp + 3]
        rows.append(bytes(o))
    return w, h, rows


def write(path, w, h, rows):
    rs = (w * 3 + 3) // 4 * 4
    data = b"".join(r + b"\0" * (rs - len(r)) for r in reversed(rows))
    hd = b"BM" + struct.pack("<IHHI", 54 + len(data), 0, 0, 54) + struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, len(data), 2835, 2835, 0, 0)
    open(path, "wb").write(hd + data)


def mock_shot(n, tmp):
    src = open(MOCK).read()
    inj = ('<script>(function(){var vs=document.querySelectorAll(".vp"),cs=document.querySelectorAll(".cap");document.body.style.background="#000";'
           'var lg=document.querySelector(".leg");if(lg)lg.style.display="none";var g=document.getElementById("g");g.style.display="block";g.style.padding="0";'
           'g.style.maxWidth="none";document.querySelectorAll("#g > div").forEach(function(d,i){d.style.display=(i==%d)?"block":"none";});'
           'cs[%d].style.display="none";var v=vs[%d];v.style.width="1280px";v.style.height="720px";v.style.borderRadius="0";'
           'v.firstChild.style.transform="scale("+(1280/680)+")";document.body.style.margin="0";})();</script>') % (n, n, n)
    html = os.path.join(tmp, "f%02d.html" % n)
    open(html, "w").write(src.replace("</body>", inj + "</body>"))
    png = os.path.join(tmp, "f%02d.png" % n)
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--window-size=1280,720", "--virtual-time-budget=4000",
                    "--screenshot=" + png, "file://" + html], capture_output=True)
    return png


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser("~/scratch/paddy-v26-compare")
    os.makedirs(out, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix="v26cmp")
    for name, shot, n in PAIRS:
        ours = os.path.join(SHOTS, shot + ".png")
        if not os.path.exists(ours):
            print(name, "no sim shot", shot)
            continue
        mp = mock_shot(n, tmp)
        bmp(ours, os.path.join(tmp, "a.bmp"))
        bmp(mp, os.path.join(tmp, "m.bmp"))
        wa, ha, A = read(os.path.join(tmp, "a.bmp"))
        wm, hm, M = read(os.path.join(tmp, "m.bmp"))
        w, h = min(wa, wm), min(ha, hm)
        tot = sum(abs(A[y][i] - M[y][i]) for y in range(h) for i in range(0, w * 3, 12))
        side = [A[y][: w * 3] + b"\x80\x80\x80" * 8 + M[y][: w * 3] for y in range(h)]
        write(os.path.join(tmp, "s.bmp"), w * 2 + 8, h, side)
        subprocess.run(["sips", "-s", "format", "png", os.path.join(tmp, "s.bmp"), "--out", os.path.join(out, name + ".png")], capture_output=True)
        print("%-16s mean difference %.1f   %s" % (name, tot / (h * (w // 4)), os.path.join(out, name + ".png")))


main()
