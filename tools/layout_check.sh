#!/usr/bin/env bash
# Runs tools/layout_check.mjs against a throwaway demo server. Skips (exit 0) when Chrome or Node is missing.
set -euo pipefail
cd "$(dirname "$0")/.."
CHROME=${CHROME:-"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"}
if [ ! -x "$CHROME" ] || ! command -v node >/dev/null; then echo "layout check skipped: needs Chrome and Node"; exit 0; fi
WORK=$(mktemp -d -t paddy-layout.XXXXXX); SRV=""
cleanup() { [ -n "$SRV" ] && kill "$SRV" 2>/dev/null || true; }
trap cleanup EXIT
PORT=8291; while lsof -nP -iTCP:"$PORT" -sTCP:LISTEN >/dev/null 2>&1; do PORT=$((PORT + 1)); done
go build -o "$WORK/paddy" .
"$WORK/paddy" --demo --no-auth --no-mdns --listen "127.0.0.1:$PORT" --web-dir web --data "$WORK/data" >"$WORK/server.log" 2>&1 &
SRV=$!
curl -fs -o /dev/null --retry 30 --retry-connrefused --retry-delay 1 "http://127.0.0.1:$PORT/"
node tools/layout_check.mjs "$CHROME" "http://127.0.0.1:$PORT" "$WORK/profile"
node tools/paging_check.mjs "$CHROME" "http://127.0.0.1:$PORT" "$WORK/profile-paging"
