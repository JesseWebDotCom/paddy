#!/usr/bin/env bash
# Builds the Tab5 firmware and writes the browser installer files into docs/firmware.
#   IDF_PATH=~/esp/esp-idf bash tab5/build.sh
# Needs ESP-IDF 5.5.4 (the version the published image is built with) installed with `install.sh esp32p4`, and network access the first
# time (the component manager fetches LVGL, the Tab5 board package, ESP-Hosted and mDNS).
# Set PADDY_BUILD_DIR to keep the build output outside the repository.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(dirname "$here")
build=${PADDY_BUILD_DIR:-$here/build}
out=$repo/docs/firmware
# The version shown in Settings and written into the manifest is the short git commit, the same as tab5/dev-flash.sh uses, so the
# installer image, its manifest and the update check always agree. Set PADDY_FW_VERSION to override it (a release number, say).
version=${PADDY_FW_VERSION:-$(git -C "$repo" rev-parse --short=7 HEAD 2>/dev/null || echo dev)}
if [ "$version" = dev ]; then echo "Cannot read the git commit. Build from a git checkout, or set PADDY_FW_VERSION." >&2; exit 1; fi
if [ -z "${PADDY_FW_VERSION:-}" ] && [ -n "$(git -C "$repo" status --porcelain -- tab5/main tab5/components tab5/bsp_override tab5/partitions.csv tab5/sdkconfig.defaults tab5/CMakeLists.txt)" ]; then
  echo "The firmware source has uncommitted changes. Commit them first: the installer image must be built from a commit (tools/check_installer.py refuses a dirty build)." >&2
  exit 1
fi
export PADDY_FW_VERSION=$version

if [ -z "${IDF_PATH:-}" ]; then
  echo "Set IDF_PATH to your ESP-IDF 5.5.4 folder, for example: IDF_PATH=\$HOME/esp/esp-idf bash tab5/build.sh" >&2
  exit 1
fi
# shellcheck disable=SC1091
. "$IDF_PATH/export.sh" >/dev/null

cd "$here"
# Always use the config kept beside the build folder, never a leftover tab5/sdkconfig: an old one keeps old values (rollback off,
# small stacks) that crash the unit (tab5/LESSONS.md).
mkdir -p "$build"
idf.py -B "$build" -D SDKCONFIG="$build/sdkconfig" -D DEPENDENCIES_LOCK="$build/dependencies.lock" \
  -D IDF_TARGET=esp32p4 -D SDKCONFIG_DEFAULTS=sdkconfig.defaults reconfigure build

mkdir -p "$out"
(cd "$build" && python -m esptool --chip esp32p4 merge_bin --output "$out/paddy-tab5.bin" @flash_args)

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
# Refuse to leave behind an image that cannot update itself, does not match its manifest or is built from a dirty tree.
python3 "$repo/tools/check_installer.py" --source || { echo "The image just built did not pass the installer check." >&2; exit 1; }
echo "Wrote $out/paddy-tab5.bin ($size bytes, sha256 $sha)"
