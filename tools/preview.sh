#!/usr/bin/env bash
# Intent: show README.md and every other Markdown file the way GitHub does, plus the generated docs site, in a browser (make preview).
# Builds the docs site and the small renderer in tools/preview, starts it detached on 127.0.0.1 and this Mac's Tailscale address (not 0.0.0.0),
# and prints the URLs. Running it again while the server is up prints the same URLs. Stop it with: make preview-stop
set -eu
cd "$(dirname "$0")/.."
ROOT="$(pwd)"
DIR="$ROOT/tools/preview"
PID="$DIR/.pid"; URL="$DIR/.url"; PORTF="$DIR/.port"; LOG=/tmp/paddy-preview.log

if [ -f "$PID" ] && kill -0 "$(cat "$PID")" 2>/dev/null && [ -f "$URL" ]; then
  echo "Preview already running (pid $(cat "$PID")):"; cat "$URL"; exit 0
fi
: >"$PORTF"; : >"$URL"

echo "Building the docs site..."
(cd docs/site && bun install && bun run build) >/tmp/paddy-preview-site.log 2>&1 || { echo "docs site build failed, see /tmp/paddy-preview-site.log"; tail -5 /tmp/paddy-preview-site.log; }

echo "Building the preview server (offline, vendored)..."
(cd "$DIR" && go build -mod=vendor -o preview-bin .)

HOSTS=127.0.0.1
TS="$(tailscale ip -4 2>/dev/null | head -1 || true)"
[ -n "$TS" ] || TS="$(ifconfig 2>/dev/null | awk '/inet 100\./{print $2; exit}')"
[ -n "$TS" ] && HOSTS="127.0.0.1,$TS"

: >"$PORTF"
nohup "$DIR/preview-bin" -root "$ROOT" -hosts "$HOSTS" -from 8192 -portfile "$PORTF" >"$LOG" 2>&1 &
echo $! >"$PID"

for _ in $(seq 1 50); do
  if [ -s "$PORTF" ] && curl -fs -o /dev/null "http://127.0.0.1:$(cat "$PORTF")/"; then break; fi
  kill -0 "$(cat "$PID")" 2>/dev/null || { echo "preview failed to start:"; cat "$LOG"; : >"$PID"; exit 1; }
  sleep 0.2
done
[ -s "$PORTF" ] || { echo "preview did not answer, see $LOG"; exit 1; }
PORT="$(cat "$PORTF")"
{ echo "  http://127.0.0.1:$PORT/"; if [ -n "$TS" ]; then echo "  http://$TS:$PORT/"; fi; } >"$URL"
echo "Preview running (pid $(cat "$PID")), log $LOG:"; cat "$URL"
echo "GitHub view at /, docs site at /site/. Stop with: make preview-stop"
