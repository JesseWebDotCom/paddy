#!/usr/bin/env bash
# The redesigned Tab5 pictures for the README and the user docs, drawn by the firmware's own LVGL code in the host simulator
# (`sim <dir> docs7` for the screens, `sim <dir> frames` for the animation), with sample data only. Called by tools/screenshots.sh.
#   tools/screenshots_v7.sh <docs/img dir> <work dir>
# Writes docs/img/tab5-v7-*.png (960 px wide), tab5-v7-hero-printing.gif (Pro dark, printing, Animations on, 14 fps, 7 s) and
# tab5-v7-hero-poster.png (its first frame). Prints the file names it wrote, one per line, last. Needs ffmpeg and sips.
set -euo pipefail
IMG=$1; WORK=$2
ROOT=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$WORK/d7" "$WORK/frames"
make -C "$ROOT/tab5/sim" BUILD=buildH buildH/sim >/dev/null
(cd "$ROOT/tab5/sim" && ./buildH/sim "$WORK/d7" docs7 >/dev/null && ./buildH/sim "$WORK/frames" frames 14 7 >/dev/null)
rm -f "$IMG"/tab5-v7-*
NAMES=""
# picture name <- the simulator's shot name (docs7_shots in tab5/sim/sim_main.c)
for pair in home-ready:home-ready home-printing:home-printing home-preparing:home-preparing home-paused:home-paused \
  home-problem:home-problem sheet-problem:sheet-problem sheet-print:sheet-print home-finished:home-finished home-failed:home-failed \
  clock-printing:clock-printing clock-problem:clock-problem display-safe-mode:display-safe-mode home-dimmed:home-dimmed controls:controls speed:speed filament:filament settings:settings display:display display-auto:display-auto \
  wifi:wifi firmware:firmware camera:camera camera-full:camera-full light-home-printing:light-home-printing light-controls:light-controls \
  playful-home-printing:playful-home-printing playful-home-ready:playful-home-ready playful-home-problem:playful-home-problem \
  playful-dark-home-printing:playful-dark-home-printing detailed-home-printing:detailed-home-printing detailed-filament:detailed-filament \
  detailed-light-home-printing:detailed-light-home-printing; do
  src=${pair%%:*}; dst=tab5-v7-${pair##*:}
  sips -s format png "$WORK/d7/$src.bmp" --out "$IMG/$dst.png" >/dev/null
  ffmpeg -loglevel error -y -i "$IMG/$dst.png" -vf "scale='min(960,iw)':-2:flags=lanczos,split[a][b];[a]palettegen=max_colors=128:stats_mode=diff[p];[b][p]paletteuse=dither=sierra2_4a" "$IMG/$dst.small.png"
  mv "$IMG/$dst.small.png" "$IMG/$dst.png"
  NAMES="$NAMES $dst.png"
done
# the three themes side by side, one picture for the README (the org README rule allows two pictures)
ffmpeg -loglevel error -y -i "$IMG/tab5-v7-home-printing.png" -i "$IMG/tab5-v7-playful-home-printing.png" -i "$IMG/tab5-v7-detailed-home-printing.png" \
  -filter_complex "[0:v]scale=480:-2[a];[1:v]scale=480:-2[b];[2:v]scale=480:-2[c];[a][b][c]hstack=inputs=3,pad=iw+40:ih:20:0:color=0x00000000,split[x][y];[x]palettegen=max_colors=160[p];[y][p]paletteuse=dither=sierra2_4a" "$IMG/tab5-v7-themes.png"
NAMES="$NAMES tab5-v7-themes.png"
# the animation: 98 frames at 14 fps, 960 px wide, one shared palette
ffmpeg -loglevel error -y -framerate 14 -i "$WORK/frames/frame-%03d.bmp" \
  -vf "scale=960:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=192:stats_mode=diff[p];[b][p]paletteuse=dither=sierra2_4a:diff_mode=rectangle" -loop 0 "$IMG/tab5-v7-hero-printing.gif"
ffmpeg -loglevel error -y -i "$WORK/frames/frame-000.bmp" -vf "scale=960:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=128[p];[b][p]paletteuse=dither=sierra2_4a" "$IMG/tab5-v7-hero-poster.png"
NAMES="$NAMES tab5-v7-hero-printing.gif tab5-v7-hero-poster.png"
echo $NAMES
