#!/usr/bin/env bash
# Builds the Tab5 firmware and writes the browser installer files into docs/firmware.
#   IDF_PATH=~/esp/esp-idf-6.1.1 bash tab5/build.sh
# Needs ESP-IDF 6.1 (tested with v6.1.1) installed with `install.sh esp32p4`, and network access the first
# time (the component manager fetches LVGL, the Tab5 board package, ESP-Hosted and mDNS).
# Set PADDY_BUILD_DIR to keep the build output outside the repository.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$here")
build=${PADDY_BUILD_DIR:-$here/build}
out=$repo/docs/firmware
version=${PADDY_TAB5_VERSION:-0.1.0}

if [ -z "${IDF_PATH:-}" ]; then
  echo "Set IDF_PATH to your ESP-IDF 6.1 folder, for example: IDF_PATH=\$HOME/esp/esp-idf-6.1.1 bash tab5/build.sh" >&2
  exit 1
fi
# shellcheck disable=SC1091
. "$IDF_PATH/export.sh" >/dev/null

cd "$here"
[ -f sdkconfig ] || idf.py -B "$build" set-target esp32p4
idf.py -B "$build" build

mkdir -p "$out"
(cd "$build" && esptool --chip esp32p4 merge-bin --output "$out/paddy-tab5.bin" @flash_args)

size=$(wc -c <"$out/paddy-tab5.bin" | tr -d ' ')
sha=$(shasum -a 256 "$out/paddy-tab5.bin" | cut -d' ' -f1)
cat >"$out/manifest.json" <<JSON
{
  "name": "Paddy for M5Stack Tab5",
  "version": "$version",
  "new_install_prompt_erase": true,
  "builds": [
    {
      "chipFamily": "ESP32-P4",
      "parts": [{ "path": "paddy-tab5.bin", "offset": 0 }]
    }
  ]
}
JSON
echo "$sha  paddy-tab5.bin" >"$out/paddy-tab5.sha256"
echo "Wrote $out/paddy-tab5.bin ($size bytes, sha256 $sha)"
