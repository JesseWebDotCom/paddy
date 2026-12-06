#!/usr/bin/env bash
# Builds the browser view of the Tab5 (web/tab5-view/tab5.js + tab5.wasm) from the real Tab5 screens with Emscripten.
# The server embeds those two files, so run this after changing tab5/components/paddy_ui or paddy_core, then rebuild the server.
set -euo pipefail
cd "$(dirname "$0")/../tab5/sim"
command -v emcc >/dev/null || { echo "Emscripten is missing: brew install emscripten" >&2; exit 1; }
make -f wasm.mk -j"$(sysctl -n hw.ncpu 2>/dev/null || nproc)"
ls -l ../../web/tab5-view
