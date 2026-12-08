#!/usr/bin/env python3
"""Keeps the web app, the Tab5 app and the server in step.

parity.json lists every feature and printer state field with a decision for the
Tab5 (built, planned or never). This script reads the real code and fails when:

  * the server has an API route that parity.json does not mention;
  * the web app uses a route or a state field that parity.json does not mention;
  * parity.json says the Tab5 has something built that the Tab5 code does not use;
  * the Tab5 code uses something parity.json says is not built.

So adding a feature in one place forces a decision about the other. It also
writes PARITY.md, a readable table (python3 tools/parity.py --write); --check
fails if PARITY.md is out of date.

    python3 tools/parity.py            check
    python3 tools/parity.py --write    check, then rewrite PARITY.md
"""
import glob
import json
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def read(*patterns):
    out = ""
    for pat in patterns:
        for f in sorted(glob.glob(os.path.join(ROOT, pat), recursive=True)):
            if os.path.isfile(f):
                out += open(f, errors="ignore").read() + "\n"
    return out


def routes_in(text):
    found = set(re.findall(r'["\'`](/api/[A-Za-z0-9/_-]*[A-Za-z0-9_])', text))
    return found


def main():
    manifest = json.load(open(os.path.join(ROOT, "parity.json")))
    problems = []

    server_src = read("internal/server/*.go", "main.go")
    web_src = read("web/app.js", "web/push.js", "web/find.js")
    tab5_src = read("tab5/main/*.c", "tab5/main/*.h", "tab5/components/paddy_ui/*.c", "tab5/components/paddy_core/*.c")

    server_routes = routes_in(server_src) - {r for r in routes_in(server_src) if r.endswith("/")}
    web_routes = routes_in(web_src)
    tab5_routes = routes_in(tab5_src)

    listed = {}
    for f in manifest["features"]:
        for r in f["routes"]:
            if r in listed:
                problems.append(f"route {r} is listed under both '{listed[r]}' and '{f['id']}'")
            listed[r] = f["id"]
        if f["tab5"] not in ("built", "planned", "never"):
            problems.append(f"feature {f['id']}: tab5 must be built, planned or never")
        if f["tab5"] == "never" and not f.get("why"):
            problems.append(f"feature {f['id']} is 'never' on the Tab5 but gives no reason")
    internal = manifest.get("internalRoutes", {})
    known = set(listed) | set(internal)

    for r in sorted(server_routes - known):
        problems.append(f"server route {r} is not in parity.json. Add it to a feature and decide for the Tab5.")
    for r in sorted(web_routes - known):
        if any(r + "/" == x or x.startswith(r + "/") for x in known) and r not in server_routes:
            continue  # a prefix the web app builds on (such as /api/pair/)
        problems.append(f"the web app uses {r}, which is not in parity.json.")
    for r in sorted(known - server_routes):
        if r not in internal or r in server_routes:
            problems.append(f"parity.json lists {r}, which the server no longer serves.")

    for f in manifest["features"]:
        for r in f["routes"]:
            on_tab5 = r in tab5_routes
            if f["tab5"] == "built" and not on_tab5 and r in web_routes:
                problems.append(f"parity.json says '{f['id']}' is built on the Tab5, but the Tab5 code never uses {r}.")
            if f["tab5"] != "built" and on_tab5:
                problems.append(f"the Tab5 code uses {r} ('{f['id']}'), but parity.json says it is {f['tab5']}. Mark it built.")

    m_web = re.search(r"SAFE_TOUCH_C=(\d+)", read("web/tones.js"))
    m_tab = re.search(r"define PADDY_COOL_SAFE_C (\d+)", read("tab5/components/paddy_core/paddy_core.h"))
    if not m_web or not m_tab or m_web.group(1) != m_tab.group(1):
        problems.append("the safe-to-touch temperature (SAFE_TOUCH_C in web/tones.js, PADDY_COOL_SAFE_C in paddy_core.h) is missing or differs.")

    # printer state fields: those the server sends, those the web app reads, those the Tab5 parses
    bambu = read("internal/bambu/bambu.go")
    block = re.search(r"type State struct \{(.*?)\n\}", bambu, re.S)
    server_fields = set(re.findall(r'json:"([A-Za-z0-9]+)', block.group(1))) if block else set()
    sync_fn = re.search(r"function sync\(d\)\{(.*?)\n\}\n", web_src, re.S)
    web_text = (sync_fn.group(1) if sync_fn else "") + web_src
    web_fields = {k for k in server_fields if re.search(r"\bd\." + k + r"\b", web_text)}
    core_src = read("tab5/components/paddy_core/paddy_core.c")
    # only the state parser counts: other answers (the objects list, for instance) have their own fields of the same names
    m = re.search(r"static bool state_key\(.*?\n}\n", core_src, re.S)
    state_src = m.group(0) if m else core_src
    tab5_fields = {k for k in server_fields if '"' + k + '"' in state_src}
    sf = manifest["stateFields"]
    for k in sorted(server_fields - set(sf)):
        problems.append(f"the server sends the state field '{k}', which is not in parity.json stateFields.")
    for k in sorted(set(sf) - server_fields):
        problems.append(f"parity.json lists the state field '{k}', which the server no longer sends.")
    for k in sorted(set(sf) & server_fields):
        if sf[k] == "built" and k not in tab5_fields:
            problems.append(f"parity.json says the Tab5 reads the state field '{k}', but its parser never does.")
        if sf[k] != "built" and k in tab5_fields:
            problems.append(f"the Tab5 parser reads '{k}', but parity.json says it is {sf[k]}. Mark it built.")

    # guided help: one source, both clients
    hp = manifest.get("help")
    if not hp:
        problems.append("parity.json has no 'help' section for the guided help lessons.")
    else:
        lessons = json.load(open(os.path.join(ROOT, hp["source"])))["lessons"]
        src_ids = [l["id"] for l in lessons]
        for i in src_ids:
            if i not in hp["lessons"]:
                problems.append(f"help lesson '{i}' is in {hp['source']} but not in parity.json help.lessons.")
        for i in hp["lessons"]:
            if i not in src_ids:
                problems.append(f"parity.json lists the help lesson '{i}', which {hp['source']} no longer has.")
        web_lessons = read("web/lessons.js")
        tab5_lessons = read("tab5/components/paddy_ui/paddy_lessons.h")
        for l in lessons:
            if '"id":"' + l["id"] + '"' not in web_lessons:
                problems.append(f"the web app is missing the help lesson '{l['id']}'. Run python3 tools/genhelp.py.")
            if "static const help_card_t HL_" + re.sub(r"\W", "_", l["id"]) + "[]" not in tab5_lessons:
                problems.append(f"the Tab5 is missing the help lesson '{l['id']}'. Run python3 tools/genhelp.py.")
            for c in l["cards"]:
                if json.dumps(c["text"], ensure_ascii=False) not in web_lessons or json.dumps(c["text"], ensure_ascii=False) not in tab5_lessons:
                    problems.append(f"help lesson '{l['id']}', card '{c['title']}': the text is not the same on the web app and the Tab5. Run python3 tools/genhelp.py.")
        if "helpScreens" not in read("web/app.js") or "A_HELP" not in tab5_src:
            problems.append("the help button is not wired into the web app or the Tab5 screens.")
        # every screen both clients can show has a lesson behind its ? button
        ctx = json.load(open(os.path.join(ROOT, hp["source"])))["context"]
        web_map = re.search(r"\{\.\.\.helpScreens,([^}]*)\}\[S\.screen\]", read("web/app.js"))
        web_screens = [x.split(":")[0] for x in web_map.group(1).split(",") if not x.startswith("...")] if web_map else []
        tab5_names = re.search(r"SCREEN_NAMES\[S_COUNT\] = \{(.*?)\};", read("tab5/components/paddy_ui/paddy_ui.c"), re.S)
        tab5_screens = re.findall(r'"([a-z]+)"', tab5_names.group(1)) if tab5_names else []
        if not web_screens or not tab5_screens:
            problems.append("parity.py could not read the screen lists from web/app.js and paddy_ui.c.")
        for sc in web_screens:
            if sc not in ctx:
                problems.append(f"the web screen '{sc}' has no lesson in help/lessons.json context, so its ? button has nothing to open.")
        for sc in tab5_screens:
            if sc not in ctx:
                problems.append(f"the Tab5 screen '{sc}' has no lesson in help/lessons.json context, so its ? button has nothing to open.")
        guide_src = read("web/guide.js")
        for need in ("gIdle", "gBar", "gTip", "gHow", "gMatch"):
            if need not in read("web/guide.js"):
                problems.append(f"web/guide.js has no {need}.")
        for need in ("paddy_guide_ui_idle", "paddy_guide_ui_bar", "paddy_guide_ui_how", "paddy_guide_ui_tick"):
            if need not in tab5_src + read("tab5/components/paddy_ui/paddy_guide_ui.c"):
                problems.append(f"the Tab5 does not use {need}.")
        states = json.load(open(os.path.join(ROOT, "help", "states.json")))["states"]
        fixtures = read("tab5/tests/guide_fixtures.h")
        for st in states:
            if json.dumps(st["name"]) not in fixtures:
                problems.append(f"the mocked state '{st['name']}' is not in tab5/tests/guide_fixtures.h. Run python3 tools/genhelp.py.")
        for need in ("idle-no-files", "idle-with-files", "not-connected", "no-filament", "first-layer", "done-hot", "failed", "runout"):
            if need not in [x["name"] for x in states]:
                problems.append(f"help/states.json is missing the mocked state '{need}'.")
        gen = os.system(f"{sys.executable} {os.path.join(ROOT, 'tools', 'genhelp.py')} --check > /dev/null")
        if gen:
            problems.append("help/lessons.json is wrong or the generated help files are out of date. Run python3 tools/genhelp.py.")

    # the readable table
    lines = ["# Parity: web app, Tab5 app, server", "",
             "Generated by `python3 tools/parity.py --write` from `parity.json` and the code. Do not edit by hand.", "",
             "| Feature | Web | Tab5 | Routes |", "|---|---|---|---|"]
    for f in manifest["features"]:
        t = f["tab5"] + (f" ({f['why']})" if f["tab5"] == "never" else "")
        lines.append(f"| {f['title']} | built | {t} | {', '.join('`'+r+'`' for r in f['routes'])} |")
    if hp:
        ncards = sum(len(l["cards"]) for l in lessons)
        lines += ["", f"Guided help: {len(lessons)} lessons, {ncards} cards, the same on the web app and the Tab5 (`help/lessons.json`)."]
    lines += ["", "Printer state fields the Tab5 does not read yet: " + (", ".join(sorted(k for k, v in sf.items() if v != 'built')) or "none") + ".", ""]
    table = "\n".join(lines)
    path = os.path.join(ROOT, "PARITY.md")
    if "--write" in sys.argv:
        open(path, "w").write(table)
    elif os.path.exists(path) and open(path).read() != table:
        problems.append("PARITY.md is out of date. Run: python3 tools/parity.py --write")
    elif not os.path.exists(path):
        problems.append("PARITY.md is missing. Run: python3 tools/parity.py --write")

    built = sum(1 for f in manifest["features"] if f["tab5"] == "built")
    print(f"{len(manifest['features'])} features: {built} built on the Tab5, "
          f"{sum(1 for f in manifest['features'] if f['tab5']=='planned')} planned, "
          f"{sum(1 for f in manifest['features'] if f['tab5']=='never')} never. "
          f"{len(server_routes)} server routes, {len(server_fields)} state fields.")
    if problems:
        print("\nOUT OF SYNC:")
        for p in problems:
            print("  -", p)
        sys.exit(1)
    print("In sync.")


if __name__ == "__main__":
    main()
