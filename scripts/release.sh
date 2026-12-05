#!/usr/bin/env bash
# Builds release files into dist/: a static binary per platform, the install
# script, and SHA256SUMS. Usage: scripts/release.sh [version]
# The version defaults to the nearest git tag, or the short commit.
set -euo pipefail
cd "$(dirname "$0")/.."
V="${1:-$(git describe --tags --always --dirty 2>/dev/null || echo dev)}"
V="${V#v}"
rm -rf dist && mkdir -p dist
LD="-s -w -X github.com/JesseWebDotCom/paddy/internal/version.Version=$V"
build() { GOOS="$1" GOARCH="$2" GOARM="${4:-}" CGO_ENABLED=0 go build -trimpath -ldflags "$LD" -o "dist/paddy-$3" .; echo "built paddy-$3"; }
build linux arm64 linux-arm64
build linux arm linux-armv7 7
build linux amd64 linux-amd64
build darwin arm64 darwin-arm64
cp deploy/install.sh dist/install.sh
(cd dist && shasum -a 256 paddy-* install.sh > SHA256SUMS)
echo "Version $V. Files and checksums are in dist/."
