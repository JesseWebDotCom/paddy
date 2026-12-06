#!/usr/bin/env bash
# Intent: stop the server that tools/preview.sh started (make preview-stop).
set -u
cd "$(dirname "$0")/preview"
if [ -s .pid ] && kill -0 "$(cat .pid)" 2>/dev/null; then
  kill "$(cat .pid)"; echo "preview stopped"
else
  echo "preview is not running"
fi
: >.pid; : >.url; : >.port
