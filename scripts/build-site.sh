#!/usr/bin/env bash
# Intent: build the documentation site (docs-site/out/) from docs/user/*.md and docs/dev/*.md with the same generator the StackChan docs use.
# Usage: bash scripts/build-site.sh [--base-url URL]    then open docs-site/out/index.html. Needs only Python 3 (no packages).
set -eu
cd "$(dirname "$0")/.."
python3 scripts/docs-site/build.py "$@"
python3 scripts/docs-site/check-site.py
