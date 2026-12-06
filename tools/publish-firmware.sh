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

def signing_key():
    """PADDY_SIGN_KEY (a PEM file), else the macOS keychain item paddy-tab5-signing-key (base64 of the 32 byte private scalar, or of a PEM); None if neither exists."""
    import base64, subprocess, tempfile
    k = os.environ.get("PADDY_SIGN_KEY")
    if k:
        return k, False
    if os.environ.get("PADDY_NO_KEYCHAIN"):
        return None
    try:
        out = subprocess.run(["security", "find-generic-password", "-s", "paddy-tab5-signing-key", "-w"],
                             capture_output=True, text=True, check=True).stdout.strip()
        raw = base64.b64decode(out)
        if len(raw) == 32:  # the keychain holds the 32 byte private scalar (the password prompt caps at 128 characters): rebuild the PEM
            der = bytes.fromhex("3031020101" "0420") + raw + bytes.fromhex("a00a06082a8648ce3d030107")
            raw = b"-----BEGIN EC PRIVATE KEY-----\n" + base64.encodebytes(der) + b"-----END EC PRIVATE KEY-----\n"
        fd, path = tempfile.mkstemp(suffix=".pem")
        os.fchmod(fd, 0o600)
        with os.fdopen(fd, "wb") as f:
            f.write(raw)
        return path, True
    except Exception:
        return None

signed = "not signed (no key: set PADDY_SIGN_KEY or create the keychain item paddy-tab5-signing-key)"
sk = signing_key()
if sk:
    import subprocess
    keyfile, temp = sk
    try:
        msg = ("paddy-tab5|%s|%d|%s" % (m["version"], m["size"], m["sha256"])).encode()
        sig = subprocess.run(["openssl", "dgst", "-sha256", "-sign", keyfile], input=msg, capture_output=True, check=True).stdout
        pub = subprocess.run(["openssl", "pkey", "-in", keyfile, "-pubout"], capture_output=True, check=True).stdout
        pf = keyfile + ".pub"
        open(pf, "wb").write(pub)
        sf = keyfile + ".sig"
        open(sf, "wb").write(sig)
        mf = keyfile + ".msg"
        open(mf, "wb").write(msg)
        ok = subprocess.run(["openssl", "dgst", "-sha256", "-verify", pf, "-signature", sf, mf], capture_output=True).returncode == 0
        for f in (pf, sf, mf):
            os.unlink(f)
        if not ok:
            sys.exit("The signature did not verify against its own public key. Not publishing.")
        m["sig"] = sig.hex()
        signed = "signed"
    except subprocess.CalledProcessError as e:
        sys.exit("Signing failed: " + (e.stderr or b"").decode()[:200])
    finally:
        if temp:
            os.unlink(keyfile)
mt = os.path.join(dest, "manifest.json.part")
open(mt, "w").write(json.dumps(m) + "\n")
os.replace(mt, os.path.join(dest, "manifest.json"))
print("published %s (%d bytes, sha256 %s...) to %s; %s" % (version, len(b), m["sha256"][:12], dest, signed))
PY
