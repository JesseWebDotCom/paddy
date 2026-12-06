#!/usr/bin/env bash
# Puts the Paddy software on an M5Stack Tab5 from a computer, over USB. Most people can use the browser installer
# instead (docs/user/tab5-install.md); use this when you prefer the command line.
#
#   bash tools/flash-tab5.sh                       newest release from GitHub
#   bash tools/flash-tab5.sh --file paddy-tab5.bin a file you already have
#   bash tools/flash-tab5.sh --port /dev/ttyACM0   when it can't find the Tab5 by itself
#
# It needs esptool (pip install esptool). It checks the download against the release's SHA256SUMS before writing,
# and it only writes to a device that says it is an ESP32-P4, which is what the Tab5 is.
# After the first install, later updates arrive over Wi-Fi from your Paddy server (Settings, Printer & network).
set -euo pipefail

FILE="" PORT=""
BASE="${PADDY_RELEASE_BASE:-https://github.com/JesseWebDotCom/paddy/releases/latest/download}"
while [ $# -gt 0 ]; do
  case "$1" in
    --file) FILE="$2"; shift 2 ;;
    --port) PORT="$2"; shift 2 ;;
    -h|--help) sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "Unknown option: $1. Run with --help." >&2; exit 2 ;;
  esac
done

if command -v esptool >/dev/null 2>&1; then ESPTOOL=(esptool)
elif command -v esptool.py >/dev/null 2>&1; then ESPTOOL=(esptool.py)
elif python3 -m esptool version >/dev/null 2>&1; then ESPTOOL=(python3 -m esptool)
else echo "esptool is not installed. Install it with: pip install esptool" >&2; exit 1; fi

sha() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }

if [ -z "$FILE" ]; then
  FILE="$(mktemp -d)/paddy-tab5.bin"
  echo "Downloading paddy-tab5.bin from $BASE"
  curl -fsSL "$BASE/paddy-tab5.bin" -o "$FILE" || { echo "Could not download the Tab5 software. Check your internet connection, or pass --file." >&2; exit 1; }
  WANT="$(curl -fsSL "$BASE/SHA256SUMS" | awk '$2 == "paddy-tab5.bin" {print $1}')"
  [ -n "$WANT" ] || { echo "The release has no checksum for paddy-tab5.bin, so nothing was written." >&2; exit 1; }
  [ "$(sha "$FILE")" = "$WANT" ] || { echo "The download's checksum does not match. Nothing was written." >&2; exit 1; }
  echo "Checksum matches."
fi
[ -f "$FILE" ] || { echo "No such file: $FILE" >&2; exit 1; }

if [ -z "$PORT" ]; then
  for p in /dev/cu.usbmodem* /dev/ttyACM* /dev/ttyUSB*; do
    [ -e "$p" ] || continue
    if [[ "$("${ESPTOOL[@]}" --port "$p" --connect-attempts 2 chip_id 2>&1 || true)" == *ESP32-P4* ]]; then PORT="$p"; break; fi
  done
fi
[ -n "$PORT" ] || { echo "No Tab5 found. Plug it in with a USB cable that carries data, put it in download mode (hold the power button until the green light blinks), and run this again. Or pass --port." >&2; exit 1; }

echo "Writing the Tab5 software on $PORT. This takes a few minutes. Don't unplug it."
"${ESPTOOL[@]}" --chip esp32p4 --port "$PORT" -b 921600 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_size 16MB --flash_freq 80m 0x0 "$FILE"
echo "Done. The Tab5 restarts. Give it your Wi-Fi and the server address on its first screen."
