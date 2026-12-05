#!/usr/bin/env bash
# Starts the real Paddy server in demo mode and checks the portable C code against it.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
tmp=$(mktemp -d)
trap 'kill "$pid" 2>/dev/null || true; rm -rf "$tmp"' EXIT
(cd "$repo" && go build -o "$tmp/paddy" .)
"$tmp/paddy" --demo --listen 127.0.0.1:18090 --data "$tmp/data" --no-mdns --pin 24681357 >"$tmp/log" 2>&1 &
pid=$!
curl -fs --retry 30 --retry-connrefused --retry-delay 1 http://127.0.0.1:18090/api/session >/dev/null
make -C "$here" live_check >/dev/null
"$here/live_check" 127.0.0.1 18090 24681357
