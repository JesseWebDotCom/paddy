#!/usr/bin/env python3
"""Makes the plain-name tables for the web app and the Tab5 from help/jobnames.txt (the server embeds the text itself).

    python3 tools/genjobnames.py          write web/jobnames.js and tab5/components/paddy_core/paddy_jobnames.h
    python3 tools/genjobnames.py --check  fail if they are out of date
"""
import json, os, sys
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rows = []
for ln in open(os.path.join(ROOT, "help", "jobnames.txt"), encoding="utf-8"):
    ln = ln.strip()
    if not ln or ln.startswith("#"):
        continue
    pat, name = ln.split("|", 1)
    rows.append((pat.strip().lower(), name.strip()))
js = "// Made by tools/genjobnames.py from help/jobnames.txt. Do not edit.\nconst JOBNAMES=" + json.dumps(rows, ensure_ascii=False) + ";\n"
c = "/* Made by tools/genjobnames.py from help/jobnames.txt. Do not edit. */\nstatic const struct { const char *pat, *name; } JOBNAMES[] = {\n"
c += "".join('    {%s, %s},\n' % (json.dumps(p), json.dumps(n)) for p, n in rows) + "};\n"
outs = {os.path.join(ROOT, "web", "jobnames.js"): js, os.path.join(ROOT, "tab5", "components", "paddy_core", "paddy_jobnames.h"): c}
bad = 0
for p, t in outs.items():
    if "--check" in sys.argv:
        if not os.path.exists(p) or open(p, encoding="utf-8").read() != t:
            print("out of date:", os.path.relpath(p, ROOT)); bad = 1
    else:
        open(p, "w", encoding="utf-8").write(t)
sys.exit(bad)
