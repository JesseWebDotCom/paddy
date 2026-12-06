#!/usr/bin/env bash
# Regenerates every image in docs/img that shows a screen: nine web screenshots from the demo server
# (headless Chrome) and twelve Tab5 screens drawn by the firmware's own code in the host simulator.
# Usage: tools/screenshots.sh        Needs: Go, Node 22+, Google Chrome, a C compiler, sips (macOS).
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
node tools/screenshots.mjs "$CHROME" "http://127.0.0.1:$PORT" "$IMG" "$WORK/chrome-profile"
kill "$SRV_PID" 2>/dev/null || true
SRV_PID=""

# 4. Tab5 screenshots from the simulator
echo "Building the Tab5 simulator"
make -C tab5/sim BUILD=buildH buildH/sim >/dev/null
mkdir -p "$WORK/sim-main" "$WORK/sim-docs"
(cd tab5/sim && ./buildH/sim "$WORK/sim-main" | tail -3 && ./buildH/sim "$WORK/sim-docs" docs | tail -1)
png() { sips -s format png "$1" --out "$IMG/$2.png" >/dev/null; echo "wrote $2.png"; }
png "$WORK/sim-main/ref-light-idle.bmp"       tab5-idle
png "$WORK/sim-main/ref-light-printing.bmp"   tab5-printing
png "$WORK/sim-main/moment-done-cool.bmp"     tab5-finished
png "$WORK/sim-main/ref-light-paused.bmp"     tab5-paused
png "$WORK/sim-main/moment-failed.bmp"        tab5-error
png "$WORK/sim-main/filaments-ams.bmp"        tab5-filaments
png "$WORK/sim-docs/docs-find-qr.bmp"         tab5-find-qr
png "$WORK/sim-main/ref-light-menu.bmp"       tab5-settings
png "$WORK/sim-main/saver-dim-first-spot.bmp" tab5-saver
png "$WORK/sim-main/ref-light-wake-near.bmp"  tab5-wake-near
png "$WORK/sim-main/tip-chip-about.bmp"       tab5-print-tips
png "$WORK/sim-main/tip-details-sheet.bmp"    tab5-print-tips-sheet

# 5. keep files small
for f in "$IMG"/web-*.png "$IMG"/tab5-*.png; do
  size=$(stat -f%z "$f" 2>/dev/null || stat -c%s "$f")
  if [ "$size" -gt 400000 ]; then sips -Z 1600 "$f" >/dev/null; fi
done
rm -rf "$WORK"
echo "Done. Open each image in docs/img and check it before committing."
