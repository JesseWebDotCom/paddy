#!/usr/bin/env bash
# Publish a Tab5 build so the Tab5 can update itself from this Paddy server (Settings, Printer & server, Tab5 software).
#
#   tools/publish-firmware.sh [data-folder] [build-folder]
#
# data-folder   the folder the server runs with (-data / PADDY_DATA); default: $PADDY_DATA, else ./paddy-data
# build-folder  where `bash tab5/dev-flash.sh build` put paddy_tab5.bin; default: $PADDY_BUILD_DIR, else ~/scratch/paddy-tab5/build55
#
# It copies the image to <data>/firmware/paddy-tab5.bin and writes manifest.json (version, size, sha256). The version is read from
# the image itself, so the manifest cannot disagree with what the Tab5 will report after installing it. The server needs no restart.
set -euo pipefail
data=${1:-${PADDY_DATA:-paddy-data}}
build=${2:-${PADDY_BUILD_DIR:-$HOME/scratch/paddy-tab5/build55}}
bin="$build/paddy_tab5.bin"
[ -f "$bin" ] || { echo "No Tab5 build at $bin. Run: bash tab5/dev-flash.sh build" >&2; exit 1; }

dest="$data/firmware"
mkdir -p "$dest"
# Never swap the image under a Tab5 that is installing: the server touches firmware.active on every download request.
if [ -z "${PADDY_FORCE_PUBLISH:-}" ] && [ -n "$(find "$data/firmware.active" -mmin -2 2>/dev/null)" ]; then
  echo "A Tab5 downloaded the update in the last 2 minutes. Publishing now could break its install. Wait, or set PADDY_FORCE_PUBLISH=1." >&2
  exit 3
fi
python3 - "$bin" "$dest" <<'PY'
import hashlib, json, os, shutil, struct, sys
src, dest = sys.argv[1], sys.argv[2]
b = open(src, "rb").read()
if len(b) < 0x60 or b[0] != 0xE9:
    sys.exit("That file is not an ESP32 app image: " + src)
magic, = struct.unpack_from("<I", b, 0x20)  # esp_app_desc_t follows the 24 byte image header and the 8 byte first segment header
if magic != 0xABCD5432:
    sys.exit("The app description is missing from " + src)
version = b[0x30:0x50].split(b"\0")[0].decode()
if not version or version == "dev":
    sys.exit("The build has no version. Build with: bash tab5/dev-flash.sh build (it uses the git commit)")
img = os.path.join(dest, "paddy-tab5.bin")
tmp = img + ".part"
shutil.copyfile(src, tmp)
os.replace(tmp, img)  # the image first, the manifest last: the server offers nothing until both match
m = {"version": version, "size": len(b), "sha256": hashlib.sha256(b).hexdigest()}
mt = os.path.join(dest, "manifest.json.part")
open(mt, "w").write(json.dumps(m) + "\n")
os.replace(mt, os.path.join(dest, "manifest.json"))
print("published %s (%d bytes, sha256 %s...) to %s" % (version, len(b), m["sha256"][:12], dest))
PY
