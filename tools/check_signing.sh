#!/usr/bin/env bash
# Host test for update signing: a throwaway key (made here, deleted at the end, never stored anywhere) signs a fake Tab5 image
# through tools/publish-firmware.sh; the manifest's signature must verify with openssl exactly the way the Tab5 checks it
# (ECDSA P-256 over SHA-256 of "paddy-tab5|version|size|sha256"), a tampered field must fail, and with no key the publish must
# still work and say "not signed".
set -euo pipefail
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
python3 - "$T" <<'PY'
import struct, sys
b = bytearray(0x100)
b[0] = 0xE9
struct.pack_into("<I", b, 0x20, 0xABCD5432)
b[0x30:0x30 + 7] = b"abc1234"
open(sys.argv[1] + "/paddy_tab5.bin", "wb").write(b)
PY
openssl ecparam -name prime256v1 -genkey -noout -out "$T/key.pem" 2>/dev/null
openssl pkey -in "$T/key.pem" -pubout -out "$T/pub.pem"

PADDY_SIGN_KEY="$T/key.pem" bash tools/publish-firmware.sh "$T/data" "$T" | grep -q "; signed" || { echo "FAIL: not signed with a key"; exit 1; }
python3 - "$T" <<'PY'
import json, subprocess, sys
t = sys.argv[1]
m = json.load(open(t + "/data/firmware/manifest.json"))
def verify(msg):
    open(t + "/msg", "wb").write(msg)
    open(t + "/sig", "wb").write(bytes.fromhex(m["sig"]))
    return subprocess.run(["openssl", "dgst", "-sha256", "-verify", t + "/pub.pem", "-signature", t + "/sig", t + "/msg"], capture_output=True).returncode == 0
good = ("paddy-tab5|%s|%d|%s" % (m["version"], m["size"], m["sha256"])).encode()
assert verify(good), "FAIL: signature does not verify"
assert not verify(good.replace(b"abc1234", b"abc1235")), "FAIL: a changed version still verifies"
assert not verify(good.replace(b"|256|", b"|257|")) , "FAIL: a changed size still verifies"
print("signing ok: version %s, signature %d hex chars" % (m["version"], len(m["sig"])))
PY
rm -rf "$T/data"
out=$(env -u PADDY_SIGN_KEY PADDY_NO_KEYCHAIN=1 PATH="/usr/bin:/bin" bash tools/publish-firmware.sh "$T/data" "$T" 2>&1)
echo "$out" | grep -q "not signed" || { echo "FAIL: no-key publish did not say not signed: $out"; exit 1; }
python3 -c "import json,sys; m=json.load(open('$T/data/firmware/manifest.json')); assert 'sig' not in m, 'unsigned manifest carries a sig'"
echo "no-key publish ok (not signed, still published)"
