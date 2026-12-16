#!/usr/bin/env bash
# `make screenshots`: regenerates every image in docs/img that shows a screen, the same way every time: web pages from the demo server
# (headless Chrome, clock frozen, tools/docs_shots.mjs), Tab5 screens drawn by the firmware's own code in the host simulator, and the
# device frames (tools/mkframes.py). Re-run it after any screen changes, then open the pictures and update docs/img/alt.json and captions.json.
# It also writes docs/img/sources.json: for every picture, which renderer made it and its sha256. tools/check_screenshots.py (part of
# `make test`) fails when a tab5-* picture is not listed as made by the simulator or its bytes changed, so a Tab5 picture can never
# be a web screenshot by mistake.
# Usage: tools/screenshots.sh          Needs: Go, Node 22+, Google Chrome, a C compiler, sips (macOS) and ffmpeg.
#        tools/screenshots.sh --post   Only shrinks, frames and lists the pictures that are already in docs/img.
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$PWD
IMG=$ROOT/docs/img
CHROME=${CHROME:-"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"}
WORK=$(mktemp -d -t paddy-shots.XXXXXX)
SRV_PID=""
cleanup() { if [ -n "$SRV_PID" ]; then kill "$SRV_PID" 2>/dev/null || true; fi; }
trap cleanup EXIT
mkdir -p "$IMG"

if [ "${1:-}" != "--post" ]; then
# start clean so a picture whose shot was removed disappears
rm -f "$IMG"/web-*.png "$IMG"/tab5-*.png "$IMG"/tab5-*.gif "$IMG"/hero-*.svg "$IMG"/frame-*.svg

# 1. a free port from 8191 up
PORT=8191
while lsof -nP -iTCP:"$PORT" -sTCP:LISTEN >/dev/null 2>&1; do PORT=$((PORT + 1)); done

# 2. the demo server: simulated printer, fresh data folder, no sign-in, not advertised on the network
echo "Building and starting the demo server on port $PORT"
go build -o "$WORK/paddy" .
"$WORK/paddy" --demo --no-auth --no-mdns --listen "127.0.0.1:$PORT" --data "$WORK/data" >"$WORK/server.log" 2>&1 &
SRV_PID=$!
curl -fs -o /dev/null --retry 30 --retry-connrefused --retry-delay 1 "http://127.0.0.1:$PORT/"

# 3. web screenshots
node tools/docs_shots.mjs "$CHROME" "http://127.0.0.1:$PORT" "$IMG" "$WORK/chrome-profile"
kill "$SRV_PID" 2>/dev/null || true
SRV_PID=""

# 4. Tab5 screenshots from the simulator
echo "Building the Tab5 simulator"
make -C tab5/sim BUILD=buildH buildH/sim >/dev/null
mkdir -p "$WORK/sim-main" "$WORK/sim-docs"
(cd tab5/sim && ./buildH/sim "$WORK/sim-main" | tail -3 && ./buildH/sim "$WORK/sim-docs" docs | tail -1)
SIM_FILES=""
png() { sips -s format png "$1" --out "$IMG/$2.png" >/dev/null; SIM_FILES="$SIM_FILES $2.png"; echo "wrote $2.png"; }
# picture name <- the simulator's own shot name (tab5/sim/sim_main.c)
png "$WORK/sim-main/ref-light-printing.bmp"   tab5-printing
png "$WORK/sim-main/cmp27-1-print-dark.bmp"   tab5-printing-dark
png "$WORK/sim-main/grid-printing-abs.bmp"    tab5-printing-abs
png "$WORK/sim-main/grid-warming.bmp"         tab5-warming
png "$WORK/sim-main/grid-ready-warm.bmp"      tab5-ready-warm
png "$WORK/sim-main/ready-hot-nozzle80.bmp"   tab5-ready-hot
png "$WORK/sim-main/ref-light-paused.bmp"     tab5-paused
png "$WORK/sim-main/moment-done-cool.bmp"     tab5-finished
png "$WORK/sim-main/moment-done-hot.bmp"      tab5-finished-hot
png "$WORK/sim-main/v21-ai-warning.bmp"       tab5-warning
png "$WORK/sim-main/cmp27-2-warning-dark.bmp" tab5-warning-dark
png "$WORK/sim-main/v21-ai-error.bmp"         tab5-ai-error
png "$WORK/sim-main/v21-ai-smoke.bmp"         tab5-ai-smoke
png "$WORK/sim-main/moment-failed.bmp"        tab5-error
png "$WORK/sim-main/cmp27-5-error-dark.bmp"   tab5-error-dark
png "$WORK/sim-main/v21-ai-sheet.bmp"         tab5-ai-sheet-down
png "$WORK/sim-main/cmp-8-printer.bmp"        tab5-page-printer
png "$WORK/sim-main/cmp-9-print.bmp"          tab5-page-print
png "$WORK/sim-main/b-heat-sheet-nozzle.bmp"  tab5-temperature-sheet
png "$WORK/sim-main/v21-health.bmp"           tab5-health
png "$WORK/sim-main/b-home-printing-F-24h.bmp" tab5-units-f-24h
png "$WORK/sim-main/saver-dim-first-spot.bmp" tab5-saver
png "$WORK/sim-main/saver-dim-second-spot.bmp" tab5-saver-moved
png "$WORK/sim-main/v21-saver-printing.bmp"   tab5-saver-printing
png "$WORK/sim-main/v21-saver-warning.bmp"    tab5-saver-warning
png "$WORK/sim-main/filaments-ams.bmp"        tab5-filaments
png "$WORK/sim-docs/docs-find-qr.bmp"         tab5-find-qr
png "$WORK/sim-main/ref-light-menu.bmp"       tab5-settings
png "$WORK/sim-main/ref-light-wake-near.bmp"  tab5-wake-near
png "$WORK/sim-main/about.bmp"               tab5-about
png "$WORK/sim-main/tip-chip-about.bmp"       tab5-print-tips
png "$WORK/sim-main/tip-details-sheet.bmp"    tab5-print-tips-sheet
# the redesigned screens and the README animation (tools/screenshots_v7.sh prints the names it wrote on its last line)
SIM_FILES="$SIM_FILES $(bash tools/screenshots_v7.sh "$IMG" "$WORK" | tail -1)"
else
  SIM_FILES=$(cd "$IMG" && ls tab5-*.png tab5-*.gif | tr '\n' ' ')   # --post: only shrink, frame and list the pictures that are already there
fi

# 5. keep files small
# every picture is at most 960 px wide (the site shows them at 860) and has at most 96 colors: the docs site stays small. Needs ffmpeg.
for f in "$IMG"/web-*.png "$IMG"/tab5-*.png; do
  ffmpeg -loglevel error -y -i "$f" -vf "scale='min(960,iw)':-2:flags=lanczos,split[a][b];[a]palettegen=max_colors=96:stats_mode=diff[p];[b][p]paletteuse=dither=sierra2_4a" "$f.small.png"
  mv "$f.small.png" "$f"
done
# 6. device frames (SVG) around the key pictures; they embed the pictures above, so they come after the resize
python3 tools/mkframes.py

# 7. which renderer made which picture (checked by tools/check_screenshots.py)
SIM_FILES="$SIM_FILES" python3 - "$IMG" <<'PY'
import hashlib, json, os, sys
img = sys.argv[1]
def sha(n):
    return hashlib.sha256(open(os.path.join(img, n), "rb").read()).hexdigest()
sim = sorted(os.environ["SIM_FILES"].split())
web = sorted(f for f in os.listdir(img) if f.startswith("web-") and f.endswith(".png"))
out = {"note": "Written by tools/screenshots.sh. tab5-simulator: drawn by the firmware's own LVGL code in tab5/sim. web-headless-chrome: the web app in headless Chrome.",
       "tab5-simulator": {n: sha(n) for n in sim}, "web-headless-chrome": {n: sha(n) for n in web}}
with open(os.path.join(img, "sources.json"), "w") as f:
    json.dump(out, f, indent=2)
    f.write("\n")
print("wrote sources.json")
PY
rm -rf "$WORK"
echo "Done. Open each image in docs/img and check it before committing."
