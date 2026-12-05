#!/bin/sh
# Proves web/qr.js makes real QR codes: renders the SVGs it produces for the
# strings in tools/qrverify.json to PNG, decodes them with macOS CoreImage (an
# independent decoder) and compares. Needs node and swift (macOS only).
set -eu
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
node tools/qrpng.js "$out"
swift tools/qrdecode.swift "$out" > "$out/decoded.tsv"
node -e '
const fs = require("fs"), dir = process.argv[1];
const { qrMatrix } = require("./web/qr.js");
const seen = new Set();
const want = JSON.parse(fs.readFileSync(dir + "/expected.json", "utf8"));
const got = fs.readFileSync(dir + "/decoded.tsv", "utf8").trim().split("\n").map(l => JSON.parse(l.split("\t")[1])[0]);
let bad = 0;
want.forEach((w, i) => {
  const ok = got[i] === w;
  if (!ok) bad++;
  const v = qrMatrix(w).version;
  seen.add(v);
  console.log((ok ? "OK   " : "FAIL ") + i + " v" + v + " (" + Buffer.byteLength(w) + " bytes) " + JSON.stringify(w.length > 50 ? w.slice(0, 47) + "..." : w) + (ok ? "" : " decoded as " + JSON.stringify(got[i])));
});
console.log(want.length - bad + " of " + want.length + " decoded exactly; versions covered: " + [...seen].sort((a, b) => a - b).join(","));
process.exit(bad ? 1 : 0);
' "$out"
