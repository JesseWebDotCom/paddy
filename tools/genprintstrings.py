#!/usr/bin/env python3
"""Makes the print screen's words for the web app and the Tab5 from help/printscreen.json, and checks that every line fits.

help/printscreen.json is the only place these words are written. This script turns it into:

  web/printstrings.js                                   read by web/app.js
  tab5/components/paddy_core/paddy_printstrings.h       read by paddy_core.c, paddy_ui.c and the simulator's fit test

The fit check here is the web side: the widest letters of the Montserrat face, 0.64 of the font size per character, a safe upper
bound. The Tab5 side measures the same lines with the real font in the simulator and fails there too. A line that does not fit must be
shortened; Paddy never cuts a line with dots.

    python3 tools/genprintstrings.py          write both files (after checking the words)
    python3 tools/genprintstrings.py --check  fail if the words are wrong or the files are out of date
"""
import json
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC = os.path.join(ROOT, "help", "printscreen.json")
PRE = os.path.join(ROOT, "help", "presets.json")
MAT = os.path.join(ROOT, "help", "materials.json")
WEB = os.path.join(ROOT, "web", "printstrings.js")
CH = os.path.join(ROOT, "tab5", "components", "paddy_core", "paddy_printstrings.h")
EM = 0.55  # characters are at most this wide, in ems (the simulator measures the real font and is the authority)


def expand(text, worst):
    return re.sub(r"\{(\w+)\}", lambda m: worst.get(m.group(1), "{" + m.group(1) + "}"), text)


def lines(d):
    """Every (language, id, text, fit group) that must fit one line."""
    out = []
    for lang, g in d["langs"].items():
        for k, v in g["status"].items():
            out.append((lang, "status." + k, v, "status"))
        for k, v in g["panel"].items():
            out.append((lang, "panel." + k + ".t", v["t"], "title"))
            out.append((lang, "panel." + k + ".s", v["s"], "sub"))
        for k, v in g["issue"].items():
            out.append((lang, "issue." + k, v, "issuePart" if k.endswith(("Part", "CodeLine")) else "issue"))
        for k, v in g["ai"].items():
            out.append((lang, "ai." + k, v, "ai"))
        for k, v in g.get("saver", {}).items():
            out.append((lang, "saver." + k, v, "saver"))
        for k, v in g.get("home", {}).items():
            out.append((lang, "home." + k, v, "sub"))
        for k, v in d["problems"].items():  # a problem may have its own error lines (smoke and flame are seen once, not twice in a row)
            if v.get("errorTitle"):
                out.append((lang, "problem." + k + ".errorTitle", v["errorTitle"], "issue"))
                out.append((lang, "problem." + k + ".panelSub", v["errorTitle"], "sub"))
            if v.get("errorPart"):
                out.append((lang, "problem." + k + ".errorPart", v["errorPart"], "issuePart"))
    return out


def problems(d):
    out = []
    worst = d["worst"]
    for lang, ident, text, grp in lines(d):
        f = d["fit"][grp]
        fulls = [expand(text, worst)]
        if re.search(r"\{(what|What|sees|words)\}", text):  # each problem on its own, not one made-up worst case
            fulls = []
            for pr in d["problems"].values():
                w = {**worst, "what": pr["name"], "What": pr["name"][:1].upper() + pr["name"][1:], "sees": pr["sees"], "words": pr["words"]}
                fulls.append(expand(text, w))
        lim = d.get("limits", {})
        cap = lim.get("title") if ident.endswith(".t") else lim.get("issueTitle", 24) if grp == "issue" else lim.get("sub") if (ident.endswith(".s") or ident.startswith("home.") or grp == "issuePart") else None
        for full in fulls:
            if cap and len(full) > cap:
                out.append(f"{lang} {ident}: {full!r} has {len(full)} characters, the limit is {cap}: shorten it")
            if "{" in full:
                out.append(f"{lang} {ident}: unknown placeholder in {text!r}")
            if len(full) * f["px"] * EM > f["width"]:
                out.append(f"{lang} {ident}: {full!r} is about {int(len(full) * f['px'] * EM)} px wide at {f['px']} px, the line has {f['width']} px: shorten it")
        if "..." in text or "…" in text:
            out.append(f"{lang} {ident}: no dots, shorten the line instead")
    for k, v in d["problems"].items():
        for fld in ("name", "sees", "words"):
            if not v.get(fld):
                out.append(f"problem {k} has no {fld}")
    return out


def c_str(s):
    return json.dumps(s, ensure_ascii=False)


def presets():
    """The quick temperature chips, with the material names taken from the materials data. Returns (data, problems)."""
    p, m = json.load(open(PRE)), json.load(open(MAT))
    bad, out = [], {"job": p["jobLabel"], "bed": [], "nozzle": []}
    for heater in ("bed", "nozzle"):
        for c in p[heater]:
            if c["id"] == "off":
                name = "Off"
            elif c["id"] in m["materials"]:
                name = m["materials"][c["id"]]["name"]
            else:
                bad.append(f"preset {heater} {c['id']}: not a material in help/materials.json")
                continue
            if not 0 <= c["t"] <= p["limits"][heater]:
                bad.append(f"preset {heater} {c['id']}: {c['t']} is outside 0 to {p['limits'][heater]}")
            if len(name) > 6:
                bad.append(f"preset {heater} {c['id']}: the label {name!r} is too long for a chip")
            out[heater].append({"name": name, "t": c["t"]})
    return out, bad


def make_web(d):
    pre, _ = presets()
    return ("// Generated from help/printscreen.json and help/presets.json by tools/genprintstrings.py. Do not edit.\n"
            "const PS=" + json.dumps({"fit": d["fit"], "limits": d.get("limits", {}), "problems": d["problems"], "langs": d["langs"], "aboutPage": d["aboutPage"], "presets": pre}, ensure_ascii=False, indent=1) + ";\n")


def snake(k):
    return re.sub(r"([A-Z])", r"_\1", k).upper()


def make_c(d):
    en = d["langs"]["en"]
    o = ["/* Generated from help/printscreen.json by tools/genprintstrings.py. Do not edit. English; the other languages are in the JSON. */",
         "#pragma once", ""]
    for k, v in en["status"].items():
        o.append("#define PS_STATUS_%s %s" % (snake(k), c_str(v)))
    for k, v in en["panel"].items():
        o.append("#define PS_PANEL_%s_T %s" % (snake(k), c_str(v["t"])))
        o.append("#define PS_PANEL_%s_S %s" % (snake(k), c_str(v["s"])))
    for k, v in en["issue"].items():
        o.append("#define PS_ISSUE_%s %s" % (snake(k), c_str(v)))
    for k, v in en["ai"].items():
        o.append("#define PS_AI_%s %s" % (snake(k), c_str(v)))
    for k, v in en.get("saver", {}).items():
        o.append("#define PS_SAVER_%s %s" % (snake(k), c_str(v)))
    for k, v in d["aboutPage"].items():
        o.append("#define PS_ABOUT_%s %s" % (snake(k), c_str(v)))
    o += ["", "/* the problem words, by the model's problem key */",
          "typedef struct { const char *key, *name, *sees, *words, *errTitle, *errPart; } ps_problem_t;",
          "static const ps_problem_t PS_PROBLEMS[] = {"]
    for k, v in d["problems"].items():
        o.append("    {%s, %s, %s, %s, %s, %s}," % (c_str(k), c_str(v["name"]), c_str(v["sees"]), c_str(v["words"]), c_str(v.get("errorTitle", "")), c_str(v.get("errorPart", ""))))
    o += ["};", "",
          "/* every line that must fit on one line: the id, the text with its placeholders filled by the worst case, the font size and the width in pixels */",
          "typedef struct { const char *id, *text; int px, width; } ps_line_t;",
          "static const ps_line_t PS_LINES[] = {"]
    for lang, ident, text, grp in lines(d):
        if lang == "en":
            f = d["fit"][grp]
            o.append("    {%s, %s, %d, %d}," % (c_str(ident), c_str(expand(text, d["worst"])), f["px"], f["width"]))
    o.append("};")
    pre, _ = presets()
    o += ["", "/* the quick temperature chips: a label and degrees, per heater; the sheet adds a Job chip */",
          "typedef struct { const char *name; int t; } ps_preset_t;"]
    for h in ("bed", "nozzle"):
        o.append("static const ps_preset_t PS_PRESETS_%s[] = {" % h.upper())
        for c in pre[h]:
            o.append("    {%s, %d}," % (c_str(c["name"]), c["t"]))
        o.append("};")
    o.append("#define PS_PRESET_JOB %s" % c_str(pre["job"]))
    return "\n".join(o) + "\n"


def main():
    d = json.load(open(SRC))
    bad = problems(d) + presets()[1]
    if bad:
        print("print screen words are wrong:")
        for b in bad:
            print("  - " + b)
        return 1
    web, ch = make_web(d), make_c(d)
    if "--check" in sys.argv:
        stale = [p for p, t in ((WEB, web), (CH, ch)) if not os.path.exists(p) or open(p).read() != t]
        if stale:
            print("out of date, run tools/genprintstrings.py: " + ", ".join(os.path.basename(p) for p in stale))
            return 1
        print("print screen words OK")
        return 0
    open(WEB, "w").write(web)
    open(CH, "w").write(ch)
    print("wrote %s and %s" % (os.path.relpath(WEB, ROOT), os.path.relpath(CH, ROOT)))
    return 0


sys.exit(main())
