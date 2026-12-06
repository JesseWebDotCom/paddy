#!/usr/bin/env python3
"""Checks the release and deploy files for the mistakes the 2026-12-06 review found. Needs only Python 3.

  - every GitHub Action is pinned to a full commit, and workflows start read-only
  - the Docker image does not run as root, and Docker uses a Go version that is still supported (the one in go.mod)
  - deploy/paddy.service and the copy inside deploy/install.sh are the same text, and both are hardened
  - the Docker Compose file drops capabilities and has a read-only root
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
bad = []


def read(p):
    with open(os.path.join(ROOT, p)) as f:
        return f.read()


def fail(m):
    bad.append(m)


for wf in sorted(glob.glob(os.path.join(ROOT, ".github", "workflows", "*.yml"))):
    name = os.path.relpath(wf, ROOT)
    t = open(wf).read()
    for m in re.finditer(r"^\s*(?:-\s*)?uses:\s*(\S+)", t, re.M):
        ref = m.group(1)
        if not re.fullmatch(r"[\w./-]+@[0-9a-f]{40}", ref):
            fail("%s: %s is not pinned to a full commit" % (name, ref))
    top = re.search(r"^permissions:\n((?:  .*\n)+)", t, re.M)
    if not top or re.search(r"write", top.group(1)) and "pages.yml" not in name:
        fail("%s: the top-level permissions must exist and be read-only (give a job its own write permissions)" % name)

gomod = read("go.mod")
gv = re.search(r"^go (\d+)\.(\d+)", gomod, re.M)
if not gv or (int(gv.group(1)), int(gv.group(2))) < (1, 24):
    fail("go.mod: Go %s is out of support" % (gv.group(0) if gv else "?"))
df = read("Dockerfile")
if not re.search(r"^USER\s+(?!0\b|root\b)\S+", df, re.M):
    fail("Dockerfile: the final image runs as root (no USER line)")
fg = re.search(r"golang:(\d+)\.(\d+)", df)
if gv and fg and (fg.group(1), fg.group(2)) != (gv.group(1), gv.group(2)):
    fail("Dockerfile: builds with Go %s.%s but go.mod says %s.%s" % (fg.group(1), fg.group(2), gv.group(1), gv.group(2)))
dc = read("docker-compose.yml")
for need in ("read_only: true", "cap_drop:", "no-new-privileges"):
    if need not in dc:
        fail("docker-compose.yml: missing %s" % need)

unit = read("deploy/paddy.service")
m = re.search(r"cat > \"\$UNIT\" <<'UNITEOF'\n(.*?)UNITEOF", read("deploy/install.sh"), re.S)
if not m:
    fail("deploy/install.sh: the service file text was not found")
elif m.group(1) != unit:
    fail("deploy/install.sh and deploy/paddy.service describe different services; keep them the same")
for need in ("NoNewPrivileges=yes", "ProtectSystem=strict", "PrivateTmp=yes", "RestrictAddressFamilies=", "SystemCallFilter="):
    if need not in unit:
        fail("deploy/paddy.service: missing %s" % need)

if bad:
    print("deploy checks failed:")
    for b in bad:
        print("  - " + b)
    sys.exit(1)
print("deploy checks: ok")
