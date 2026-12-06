#!/usr/bin/env bash
# Save one picture of the Tab5's screen to a file, with no camera and no walk to the printer.
#
#   tools/tab5-screenshot.sh [--screen NAME] [out.jpg] [server]      server: host:port, default 127.0.0.1:8090
#   --screen NAME  first asks the Tab5 to show that screen (home, details, camera, filaments, settings, network, find, wifi, printers,
#                  printer, library, queue, history, ...; the test hook POST /api/tab5/nav) and waits for it to be on screen
#
# It signs in with the PIN from the server's data folder ($PADDY_DATA/pin, default ./paddy-data/pin; or set PADDY_PIN) the
# first time and keeps the sign-in in ~/.cache/paddy-screenshot.cookie (mode 600). The picture is the Tab5's own display, sent
# only while someone is looking: this script's request is what tells the Tab5 to start, so it waits up to 20 s.
set -euo pipefail
screen=""
if [ "${1:-}" = "--screen" ]; then screen=${2:?--screen needs a screen name}; shift 2; fi
out=${1:-tab5-screen.jpg}
srv=${2:-${PADDY_SERVER:-127.0.0.1:8090}}
jar=${XDG_CACHE_HOME:-$HOME/.cache}/paddy-screenshot.cookie
mkdir -p "$(dirname "$jar")"
(umask 077; touch "$jar")

fetch() { curl -s -m 6 -b "$jar" -c "$jar" -o "$out.part" -w '%{http_code}' "http://$srv/api/tab5/screen" || true; }

code=$(fetch)
if [ "$code" = 401 ]; then
  pin=${PADDY_PIN:-}
  [ -n "$pin" ] || pin=$(cat "${PADDY_DATA:-paddy-data}/pin" 2>/dev/null || true)
  [ -n "$pin" ] || { echo "Signed out, and no PIN found. Set PADDY_PIN or PADDY_DATA." >&2; exit 1; }
  curl -s -m 6 -b "$jar" -c "$jar" -H 'X-Paddy: 1' -H 'Content-Type: application/json' \
    -d "{\"pin\":\"$pin\",\"name\":\"Screenshot tool\"}" -o /dev/null "http://$srv/api/login"
  code=$(fetch)
fi
end=$(( $(date +%s) + 20 ))
while [ "$code" = 404 ] && [ "$(date +%s)" -lt "$end" ]; do
  /bin/sleep 2
  code=$(fetch)
done
if [ "$code" != 200 ]; then
  rm -f "$out.part"
  echo "No picture (the server answered $code). Is the Tab5 on, connected and running this firmware?" >&2
  exit 1
fi
if [ -n "$screen" ]; then
  /bin/sleep 1
  nav=$(curl -s -m 6 -b "$jar" -c "$jar" -X POST -H 'X-Paddy: 1' -H 'Content-Type: application/json' -d "{\"screen\":\"$screen\"}" -o /dev/null -w '%{http_code}' "http://$srv/api/tab5/nav" || true)
  [ "$nav" = 204 ] || { rm -f "$out.part"; echo "The server did not take the screen name (HTTP $nav). Names: home details camera controls filaments settings display network find wifi printers printer library queue history ..." >&2; exit 1; }
  /bin/sleep 11 # the Tab5 asks every 3 s, draws (a screen with QR codes takes a few seconds) and sends the next picture 2 s later
  code=$(fetch)
  [ "$code" = 200 ] || { rm -f "$out.part"; echo "No picture after switching to $screen (HTTP $code)." >&2; exit 1; }
fi
mv "$out.part" "$out"
echo "saved $out ($(wc -c < "$out" | tr -d ' ') bytes)"
