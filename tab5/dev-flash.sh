#!/usr/bin/env bash
# Build the Tab5 firmware with ESP-IDF 5.5.4 and flash it to a connected Tab5. For development on a Mac.
#   bash tab5/dev-flash.sh            build, then flash
#   bash tab5/dev-flash.sh build      build only
# It finds the Tab5 by asking each USB serial port for its chip: the Tab5 is an ESP32-P4. It never writes to any other
# device (a StackChan, for example, is an ESP32-S3 and is skipped).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
export IDF_PATH=${IDF_PATH:-$HOME/esp/esp-idf}            # ESP-IDF 5.5.4
build=${PADDY_BUILD_DIR:-$HOME/scratch/paddy-tab5/build55}

# export.sh picks the Python environment that matches "python3"; ESP-IDF 5.5 was installed for Python 3.12.
mkdir -p /tmp/py312 && ln -sf "$(command -v python3.12)" /tmp/py312/python3
export PATH=/tmp/py312:$PATH
# shellcheck disable=SC1091
. "$IDF_PATH/export.sh" >/dev/null

mkdir -p "$build"
cd "$here"
# The version shown in Settings and compared with the server's: the short git commit (set PADDY_FW_VERSION to override).
if [ -z "${PADDY_FW_VERSION:-}" ]; then PADDY_FW_VERSION=$(git -C "$here" rev-parse --short=7 HEAD 2>/dev/null || echo dev); fi
export PADDY_FW_VERSION
idf.py -B "$build" -D SDKCONFIG="$build/../sdkconfig55" -D DEPENDENCIES_LOCK="$build/../dependencies55.lock" \
  -D IDF_TARGET=esp32p4 -D SDKCONFIG_DEFAULTS=sdkconfig.defaults reconfigure build
[ "${1:-}" = build ] && exit 0

port=""
for p in /dev/cu.usbmodem*; do
  if [[ "$(python -m esptool --port "$p" --connect-attempts 2 chip_id 2>&1 || true)" == *ESP32-P4* ]]; then port=$p; break; fi
done
[ -n "$port" ] || { echo "No Tab5 found. Connect it with USB and try again." >&2; exit 1; }
echo "Flashing the Tab5 on $port"
cd "$build"
python -m esptool --chip esp32p4 --port "$port" -b 921600 --before default_reset --after hard_reset write_flash \
  --flash_mode dio --flash_size 16MB --flash_freq 80m "@flash_args"
