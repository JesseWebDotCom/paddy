#!/usr/bin/env bash
# The publish plan for JesseWebDotCom/paddy. It does NOTHING to GitHub unless you pass --go.
#   bash tools/publish-github.sh          print every step (a dry run; only read-only checks run)
#   bash tools/publish-github.sh --go     do it, after the owner has said to publish
# Steps: check the tree, create the public repo, set About and topics, push main (no force), turn on Pages and private
# vulnerability reporting, tag v0.1.0 (the release workflow builds the binaries, checksums, Tab5 images and the Docker image),
# then verify the URLs. The Tab5 installer image must be rebuilt first (scripts/release.sh refuses a stale one).
set -euo pipefail
cd "$(dirname "$0")/.."
GO=0; [ "${1:-}" = "--go" ] && GO=1
REPO="JesseWebDotCom/paddy"
VERSION="${PADDY_VERSION:-0.1.0}"
DESC="Add a touchscreen to your Bambu Lab printer, with an AI that watches the camera for failed prints. An M5Stack Tab5, an old phone or tablet, or any browser. Works with MaiPai Home or any OpenAI-compatible server, and with AI agents through MCP."
TOPICS="bambu-lab 3d-printing p1s esp32-p4 m5stack-tab5 mqtt self-hosted pwa lvgl proxmox ai mcp print-failure-detection spaghetti-detection"
say() { printf '%s\n' "$*"; }
run() { if [ "$GO" = 1 ]; then say "+ $*"; eval "$*"; else say "  [plan] $*"; fi; }

say "== 1. Checks (read-only)"
[ -z "$(git status --porcelain | grep -v data-scratch-mockups || true)" ] || { say "The working tree has uncommitted changes. Commit or stash them first." >&2; exit 1; }
make test >/dev/null && say "make test: ok"
gitleaks detect --source . --no-banner >/dev/null 2>&1 && say "gitleaks (history): no leaks"
python3 tools/check_installer.py >/dev/null 2>&1 && say "Tab5 installer image: fit to publish" || { say "Tab5 installer image: NOT fit to publish (c6 must rebuild docs/firmware with tab5/build.sh)." >&2; [ "$GO" = 1 ] && exit 1; }
gh auth status >/dev/null 2>&1 && say "gh: logged in" || { say "gh is not logged in." >&2; exit 1; }
gh repo view "$REPO" >/dev/null 2>&1 && { say "$REPO already exists on GitHub. Stopping." >&2; exit 1; } || say "$REPO does not exist yet (good)."

say "== 2. GitHub (nothing below runs without --go)"
run "source /Users/jessetorres/Developer/github.com/getmaipai/home/data-scratch/bin/https-git.env"
run "gh repo create $REPO --public --description \"$DESC\" --homepage https://jessewebdotcom.github.io/paddy/"
run "gh repo edit $REPO $(for t in $TOPICS; do printf -- '--add-topic %s ' "$t"; done)"
run "git remote add origin https://github.com/$REPO.git"
run "git push -u origin main"
run "gh api -X POST repos/$REPO/pages -f build_type=workflow"
run "gh api -X PUT repos/$REPO/private-vulnerability-reporting"
run "git tag -a v$VERSION -m 'Paddy $VERSION'"
run "git push origin v$VERSION"

say "== 3. Verify (after --go)"
say "  repo page:      https://github.com/$REPO"
say "  docs site:      https://jessewebdotcom.github.io/paddy/"
say "  release:        https://github.com/$REPO/releases/tag/v$VERSION"
say "  installer URL:  https://github.com/$REPO/releases/latest/download/install.sh (check it downloads and its sha256 is in SHA256SUMS)"
[ "$GO" = 1 ] || say "Dry run only. Nothing was created."
