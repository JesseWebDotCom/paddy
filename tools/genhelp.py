#!/usr/bin/env python3
"""Makes the guided help tables for the web app and the Tab5 from help/lessons.json.

help/lessons.json is the only place lesson text and illustrations are written. This
script turns it into:

  web/lessons.js                                   read by web/help.js
  tab5/components/paddy_ui/paddy_lessons.h         read by paddy_help.c

    python3 tools/genhelp.py          write both files (after checking the lessons)
    python3 tools/genhelp.py --check  fail if the lessons are wrong or the files are out of date
"""
import json
import re
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC = os.path.join(ROOT, "help", "lessons.json")
WEB = os.path.join(ROOT, "web", "lessons.js")
CH = os.path.join(ROOT, "tab5", "components", "paddy_ui", "paddy_lessons.h")
GH = os.path.join(ROOT, "tab5", "components", "paddy_ui", "paddy_guide_data.h")
FX = os.path.join(ROOT, "tab5", "tests", "guide_fixtures.h")
STATES = os.path.join(ROOT, "help", "states.json")
FACT_KEYS = {"screen", "sheet", "mode", "online", "door", "doorcap", "notices", "files", "filament", "layer", "cool", "library"}

COLORS = ["text", "dim", "card", "card2", "line", "acc", "ok", "warn", "err", "warnbg", "errbg", "dngbg",
          "white", "body", "body2", "glass", "rail", "steel", "pla", "skin"]
ANIMS = ["move", "fade", "scale", "growx"]


def problems(d):
    out = []
    lim = d["limits"]
    scenes = d["scenes"]
    ids = set()
    for l in d["lessons"]:
        if l["id"] in ids:
            out.append(f"lesson {l['id']} appears twice")
        ids.add(l["id"])
        n = len(l["cards"])
        if n < lim["minCards"] or n > lim["cards"]:
            out.append(f"lesson {l['id']} has {n} cards, it must have {lim['minCards']} to {lim['cards']}")
        for i, c in enumerate(l["cards"]):
            where = f"lesson {l['id']} card {i + 1}"
            if not c["title"].strip() or len(c["title"]) > lim["title"]:
                out.append(f"{where}: the title is empty or longer than {lim['title']} characters")
            if not c["text"].strip() or len(c["text"]) > lim["text"]:
                out.append(f"{where}: the text is empty or longer than {lim['text']} characters ({len(c['text'])})")
            if c["scene"] not in scenes:
                out.append(f"{where}: unknown scene {c['scene']}")
            low = " " + c["text"].lower() + " "
            for w in (" simply ", " just "):
                if w in low:
                    out.append(f"{where}: do not use{w.rstrip()}")
            if "—" in c["text"] or "—" in c["title"]:
                out.append(f"{where}: no em dashes")
    for name, els in scenes.items():
        for e in els:
            if e["c"] not in COLORS:
                out.append(f"scene {name}: unknown color {e['c']}")
            a = e.get("a")
            if a and a["t"] not in ANIMS:
                out.append(f"scene {name}: unknown animation {a['t']}")
            if e["k"] not in ("r", "c", "t"):
                out.append(f"scene {name}: unknown element {e['k']}")
            if e["k"] == "t" and (e["y"] + e["fs"] * 1.25 > 200 or e["y"] < 0 or len(e["s"]) * e["fs"] * 0.62 > 300):
                out.append(f"scene {name}: the text \"{e['s']}\" runs outside the 320 by 200 picture")
            if e["k"] == "r" and (e["x"] < 0 or e["y"] < 0 or e["x"] + e["w"] > 320 or e["y"] + e["h"] > 200):
                out.append(f"scene {name}: a rectangle at {e['x']},{e['y']} runs outside the picture")
            if e["k"] == "c" and (e["x"] - e["r"] < 0 or e["y"] - e["r"] < 0 or e["x"] + e["r"] > 320 or e["y"] + e["r"] > 200):
                out.append(f"scene {name}: a circle at {e['x']},{e['y']} runs outside the picture")
    for k, v in d["context"].items():
        if v.split(":")[0] not in ids:
            out.append(f"context {k} points at the missing lesson {v}")
    g = d["guide"]
    ids2 = {l["id"] for l in d["lessons"]}
    def conds(where, cs):
        for c in cs:
            for op in "=<>":
                if op in c:
                    key = c.split(op)[0]
                    break
            else:
                out.append(f"{where}: condition {c!r} has no = < or >")
                continue
            if key not in FACT_KEYS:
                out.append(f"{where}: unknown fact {key!r} in {c!r}")
    for r in g["ready"]:
        conds("ready", r["if"])
        if r.get("fix") and r["fix"] not in ids2:
            out.append(f"ready: fix lesson {r['fix']} is missing")
        for k in ("say", "button"):
            if not r[k] or len(r[k]) > 70:
                out.append(f"ready {r['button']}: {k} is empty or longer than 70 characters")
        if r.get("go") and r["go"] not in ("library", "filaments", "notices"):
            out.append(f"ready: unknown go {r['go']}")
    if g["ready"][-1]["if"]:
        out.append("ready: the last rule must have no conditions (the default)")
    for c in g["checks"]:
        conds("check " + c["id"], c["hide"] + c["bad"])
        if c["fix"] not in ids2:
            out.append(f"check {c['id']}: fix lesson {c['fix']} is missing")
    sids = {x["id"] for x in g["steps"]}
    for f in g["flow"]:
        conds("flow", f["if"])
        if f["step"] not in sids:
            out.append(f"flow: unknown step {f['step']}")
        for k in ("do", "why"):
            if not f[k] or len(f[k]) > 90:
                out.append(f"flow {f['step']}: {k} is empty or longer than 90 characters")
    for t in g["stuck"]:
        conds("stuck", t["if"])
        if t["lesson"] not in ids2:
            out.append(f"stuck: lesson {t['lesson']} is missing")
        if not t["text"] or len(t["text"]) > 90:
            out.append(f"stuck {t['lesson']}: text is empty or longer than 90 characters")
    for t in g["tips"]:
        conds("tip " + t["id"], t["if"])
        if t["lesson"] not in ids2:
            out.append(f"tip {t['id']}: lesson {t['lesson']} is missing")
        elif t["card"] >= len(next(l for l in d["lessons"] if l["id"] == t["lesson"])["cards"]):
            out.append(f"tip {t['id']}: card {t['card']} does not exist")
        if not t["text"] or len(t["text"]) > 90:
            out.append(f"tip {t['id']}: text is empty or longer than 90 characters")
    for sid in d.get("screens", []):
        v = d["context"].get(sid)
        if not v:
            out.append(f"screen {sid} has no lesson in context")
            continue
        les = next((l for l in d["lessons"] if l["id"] == v.split(":")[0]), None)
        if les is None or not 3 <= len(les["cards"]) <= 6:
            out.append(f"screen {sid}: its lesson {v} needs 3 to 6 cards")
    if not d.get("screens"):
        out.append("lessons.json needs a screens list (every screen and sheet that has a ? button)")
    sites = d.get("find", {}).get("sites", [])
    if not 1 <= len(sites) <= 12:
        out.append("find.sites needs 1 to 12 sites")
    for st_ in sites:
        if not st_["name"] or len(st_["name"]) > 24:
            out.append(f"find site {st_['name']!r}: the name is empty or longer than 24 characters")
        if not st_["url"].startswith("https://") or len(st_["url"]) > 200:
            out.append(f"find site {st_['name']}: the link must be https and short (a QR code holds about 200 characters)")
        if len(st_.get("note", "")) > 120:
            out.append(f"find site {st_['name']}: the note is longer than 120 characters")
    if "default" not in d["context"]:
        out.append("context needs a default")
    return out


def cstr(s):
    return json.dumps(s, ensure_ascii=False)


def cid(s):
    """A name that is a valid C identifier: ids like fix-nofiles have a hyphen."""
    return re.sub(r'\W', '_', s)


def make_web(d):
    body = {"limits": d["limits"], "context": d["context"], "lessons": d["lessons"], "scenes": d["scenes"], "colors": COLORS, "guide": d["guide"], "find": d["find"]}
    return ("// Generated by tools/genhelp.py from help/lessons.json. Do not edit.\n"
            "const LESSONS=" + json.dumps(body, ensure_ascii=False, separators=(",", ":")) + ";\n")


def make_c(d):
    scenes = d["scenes"]
    names = list(scenes)
    o = ["/* Generated by tools/genhelp.py from help/lessons.json. Do not edit. */",
         "#pragma once", "#include <stdint.h>", "",
         "enum { HC_" + ", HC_".join(c.upper() for c in COLORS) + " };",
         "enum { HK_RECT, HK_CIRCLE, HK_TEXT };",
         "enum { HA_NONE, HA_MOVE, HA_FADE, HA_SCALE, HA_GROWX };", "",
         "/* One drawn thing. A rectangle uses x y w h rx. A circle uses x y (centre) r in w. Text uses x y (centre) fs in h.",
         "   An animation: a0 and a1 are dx and dy for a move, from and to opacity for a fade, and the final percent for a scale or growx. */",
         "typedef struct { uint8_t k, c, o, rx, at, loop; int16_t x, y, w, h, a0, a1; uint16_t ms, d; const char *s; } help_el_t;",
         "typedef struct { const char *name; const help_el_t *el; int n; } help_scene_t;",
         "typedef struct { const char *title, *text; int scene; } help_card_t;",
         "typedef struct { const char *id, *title, *blurb; const help_card_t *card; int n; } help_lesson_t;",
         "typedef struct { const char *key; int lesson, card; } help_ctx_t;",
         "typedef struct { const char *name, *url, *note; } help_site_t;", ""]
    for nm in names:
        els = scenes[nm]
        o.append(f"static const help_el_t HS_{cid(nm)}[] = {{")
        for e in els:
            a = e.get("a")
            at, a0, a1, ms, dl, lp = 0, 0, 0, 0, 0, 0
            if a:
                at = 1 + ANIMS.index(a["t"])
                ms, dl, lp = a["ms"], a["d"], a["loop"]
                if a["t"] == "move":
                    a0, a1 = a["dx"], a["dy"]
                elif a["t"] == "fade":
                    a0, a1 = a["from"], a["to"]
                else:
                    a0 = a["to"]
            col = "HC_" + e["c"].upper()
            op = e.get("o", 100)
            if e["k"] == "r":
                row = (0, col, op, e.get("rx", 0), at, lp, e["x"], e["y"], e["w"], e["h"], a0, a1, ms, dl, "0")
            elif e["k"] == "c":
                row = (1, col, op, 0, at, lp, e["x"], e["y"], e["r"], 0, a0, a1, ms, dl, "0")
            else:
                row = (2, col, op, 0, at, lp, e["x"], e["y"], 0, e["fs"], a0, a1, ms, dl, cstr(e["s"]))
            o.append("    {" + ", ".join(str(v) for v in row) + "},")
        o.append("};")
    o += ["", "static const help_scene_t HELP_SCENES[] = {"]
    for nm in names:
        o.append(f"    {{{cstr(nm)}, HS_{cid(nm)}, (int)(sizeof HS_{cid(nm)} / sizeof HS_{cid(nm)}[0])}},")
    o += ["};", "#define HELP_SCENE_N ((int)(sizeof HELP_SCENES / sizeof HELP_SCENES[0]))", ""]
    for l in d["lessons"]:
        o.append(f"static const help_card_t HL_{cid(l['id'])}[] = {{")
        for c in l["cards"]:
            o.append(f"    {{{cstr(c['title'])}, {cstr(c['text'])}, {names.index(c['scene'])}}},")
        o.append("};")
    o += ["", "static const help_lesson_t HELP_LESSONS[] = {"]
    for l in d["lessons"]:
        o.append(f"    {{{cstr(l['id'])}, {cstr(l['title'])}, {cstr(l['blurb'])}, HL_{cid(l['id'])}, (int)(sizeof HL_{cid(l['id'])} / sizeof HL_{cid(l['id'])}[0])}},")
    o += ["};", "#define HELP_LESSON_N ((int)(sizeof HELP_LESSONS / sizeof HELP_LESSONS[0]))", "",
          "/* Which lesson (and card) opens from each place. \"default\" is used for any other screen. */",
          "static const help_ctx_t HELP_CTX[] = {"]
    ids = [l["id"] for l in d["lessons"]]
    for k, v in d["context"].items():
        les, _, card = v.partition(":")
        o.append(f"    {{{cstr(k)}, {ids.index(les)}, {int(card) if card else 0}}},")
    o += ["};", "#define HELP_CTX_N ((int)(sizeof HELP_CTX / sizeof HELP_CTX[0]))", "",
          "/* The standard list of model sites (the server sends the owner's own list when there is one). */",
          "static const help_site_t HELP_SITES[] = {"]
    for st_ in d["find"]["sites"]:
        o.append(f"    {{{cstr(st_['name'])}, {cstr(st_['url'])}, {cstr(st_.get('note', ''))}}},")
    o += ["};", "#define HELP_SITE_N ((int)(sizeof HELP_SITES / sizeof HELP_SITES[0]))", ""]
    return "\n".join(o)


def make_guide_c(d):
    g = d["guide"]
    o = ["/* Generated by tools/genhelp.py from help/lessons.json. Do not edit. */", "#pragma once", "",
         "typedef struct { const char *const *cond; const char *say, *button, *go, *fix; } guide_ready_t;",
         "typedef struct { const char *id, *name; const char *const *hide, *const *bad; const char *ok, *no, *fix, *go; } guide_check_t;",
         "typedef struct { const char *id, *label; } guide_step_t;",
         "typedef struct { const char *step; const char *const *cond; const char *todo, *why; } guide_flow_t;",
         "typedef struct { const char *id; const char *const *cond; const char *text, *lesson; int card; const char *retire; } guide_tip_t;",
         "typedef struct { const char *const *cond; const char *text, *lesson; int card; } guide_stuck_t;", ""]
    n = [0]
    def cl(cs):
        n[0] += 1
        name = f"GC_{n[0]}"
        o.append(f"static const char *const {name}[] = {{" + "".join(cstr(c) + ", " for c in cs) + "0};")
        return name
    def s(v):
        return cstr(v) if v else "0"
    rr, ck, fl, tp, sk = [], [], [], [], []
    for r in g["ready"]:
        rr.append(f"    {{{cl(r['if'])}, {s(r['say'])}, {s(r['button'])}, {s(r.get('go'))}, {s(r.get('fix'))}}},")
    for c in g["checks"]:
        ck.append(f"    {{{s(c['id'])}, {s(c['name'])}, {cl(c['hide'])}, {cl(c['bad'])}, {s(c['ok'])}, {s(c['no'])}, {s(c['fix'])}, {s(c.get('go'))}}},")
    for f in g["flow"]:
        fl.append(f"    {{{s(f['step'])}, {cl(f['if'])}, {s(f['do'])}, {s(f['why'])}}},")
    for t in g["stuck"]:
        sk.append(f"    {{{cl(t['if'])}, {s(t['text'])}, {s(t['lesson'])}, {t['card']}}},")
    for t in g["tips"]:
        tp.append(f"    {{{s(t['id'])}, {cl(t['if'])}, {s(t['text'])}, {s(t['lesson'])}, {t['card']}, {s(t.get('retire'))}}},")
    o += ["", "static const guide_ready_t GUIDE_READY[] = {"] + rr + ["};", "#define GUIDE_READY_N ((int)(sizeof GUIDE_READY / sizeof GUIDE_READY[0]))"]
    o += ["static const guide_check_t GUIDE_CHECKS[] = {"] + ck + ["};", "#define GUIDE_CHECK_N ((int)(sizeof GUIDE_CHECKS / sizeof GUIDE_CHECKS[0]))"]
    o += ["static const guide_step_t GUIDE_STEPS[] = {"] + [f"    {{{cstr(x['id'])}, {cstr(x['label'])}}}," for x in g["steps"]] + ["};", "#define GUIDE_STEP_N ((int)(sizeof GUIDE_STEPS / sizeof GUIDE_STEPS[0]))"]
    o += ["static const guide_flow_t GUIDE_FLOW[] = {"] + fl + ["};", "#define GUIDE_FLOW_N ((int)(sizeof GUIDE_FLOW / sizeof GUIDE_FLOW[0]))"]
    o += ["static const guide_stuck_t GUIDE_STUCK[] = {"] + sk + ["};", "#define GUIDE_STUCK_N ((int)(sizeof GUIDE_STUCK / sizeof GUIDE_STUCK[0]))"]
    o += ["static const guide_tip_t GUIDE_TIPS[] = {"] + tp + ["};", "#define GUIDE_TIP_N ((int)(sizeof GUIDE_TIPS / sizeof GUIDE_TIPS[0]))",
          f"static const char GUIDE_WHAT[] = {cstr(g['what'])};", ""]
    return "\n".join(o)


def make_fixtures(d):
    st = json.load(open(STATES))["states"]
    o = ["/* Generated by tools/genhelp.py from help/states.json. Do not edit. */",
         "typedef struct { const char *name, *screen, *sheet, *mode; int online, door, doorcap, notices, files, filament, layer, cool, library;",
         "                 const char *retired, *button, *go, *fix, *chk[4], *step, *tip, *stuck; } guide_fixture_t;",
         "static const guide_fixture_t GUIDE_FIXTURES[] = {"]
    def val(x, unk=-1):
        return unk if x == "?" else int(x)
    def q(x):
        return cstr(x) if x else "0"
    for s_ in st:
        f, e = s_["facts"], s_["expect"]
        ch = [e["checks"][k] for k in ("conn", "fil", "door", "notes")]
        o.append("    {" + ", ".join([cstr(s_["name"]), cstr(f["screen"]), cstr(f["sheet"]), cstr(f["mode"]), str(f["online"]), str(f["door"]), str(f["doorcap"]),
                                       str(f["notices"]), str(val(f["files"])), str(val(f["filament"])), str(f["layer"]), str(f["cool"]), str(f.get("library", 1)),
                                       cstr(",".join(s_["retired"])), q(e["ready"]["button"]), q(e["ready"].get("go")), q(e["ready"].get("fix")),
                                       "{" + ", ".join(cstr(c) for c in ch) + "}", q(e["step"]), q(e["tip"]), q(e.get("stuck"))]) + "},")
    o += ["};", "#define GUIDE_FIXTURE_N ((int)(sizeof GUIDE_FIXTURES / sizeof GUIDE_FIXTURES[0]))", ""]
    return "\n".join(o)


def main():
    d = json.load(open(SRC))
    bad = problems(d)
    if bad:
        print("help/lessons.json problems:")
        for b in bad:
            print("  -", b)
        sys.exit(1)
    want = {WEB: make_web(d), CH: make_c(d), GH: make_guide_c(d), FX: make_fixtures(d)}
    if "--check" in sys.argv:
        stale = [os.path.relpath(p, ROOT) for p, t in want.items() if not os.path.exists(p) or open(p).read() != t]
        if stale:
            print("out of date, run python3 tools/genhelp.py:", ", ".join(stale))
            sys.exit(1)
        print(f"help: {len(d['lessons'])} lessons, {sum(len(l['cards']) for l in d['lessons'])} cards, {len(d['scenes'])} scenes, generated files current.")
        return
    for p, t in want.items():
        open(p, "w").write(t)
    print("wrote", ", ".join(os.path.relpath(p, ROOT) for p in want))


if __name__ == "__main__":
    main()
