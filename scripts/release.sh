#!/usr/bin/env bash
# Builds release files into dist/: a static binary per platform (Linux amd64, arm64, armv7; macOS arm64, amd64), the install
# scripts, the Tab5 firmware image, and SHA256SUMS. Usage: scripts/release.sh [version]
# The version defaults to the nearest git tag, or the short commit.
set -euo pipefail
cd "$(dirname "$0")/.."
# Refuse to publish a Tab5 installer image that does not match its manifest, has no update slots, or is older than the firmware
# source. This stops before anything is built. Fix it by rebuilding with tab5/build.sh (see TAB5.md, "Release image").
python3 tools/check_installer.py --source || { echo "Release stopped: the Tab5 installer image in docs/firmware is not fit to publish." >&2; exit 1; }
V="${1:-$(git describe --tags --always --dirty 2>/dev/null || echo dev)}"
V="${V#v}"
rm -rf dist && mkdir -p dist
LD="-s -w -X github.com/JesseWebDotCom/paddy/internal/version.Version=$V"
build() { GOOS="$1" GOARCH="$2" GOARM="${4:-}" CGO_ENABLED=0 go build -trimpath -ldflags "$LD" -o "dist/paddy-$3" .; echo "built paddy-$3"; }
build linux arm64 linux-arm64
build linux arm linux-armv7 7
build linux amd64 linux-amd64
build darwin arm64 darwin-arm64
build darwin amd64 darwin-amd64
cp deploy/install.sh dist/install.sh
cp deploy/install-macos.sh dist/install-macos.sh
cp deploy/proxmox/paddy-lxc.sh dist/paddy-lxc.sh
cp docs/firmware/paddy-tab5.bin dist/paddy-tab5.bin
cp docs/firmware/manifest.json dist/tab5-manifest.json
(cd dist && shasum -a 256 $(ls | grep -v SHA256SUMS) > SHA256SUMS)
echo "Version $V. Files and checksums are in dist/."
