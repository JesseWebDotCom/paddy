#!/usr/bin/env python3
"""Makes the Print tips tables from help/materials.json (see help/materials.schema.md).

    python3 tools/genmaterials.py          write web/materials.js, tab5/components/paddy_core/paddy_materials.h,
                                           tab5/tests/materials_all.txt and docs/user/materials.md (the Materials guide)
    python3 tools/genmaterials.py --check  fail if they are out of date, or if the reference resolver in this
                                           file disagrees with the shared examples in tab5/tests/materials.txt

The server embeds the JSON itself (help/materials.go). The `unverified` list, the sources and the maintainer notes
never reach a screen: web/materials.js and the C tables hold only the verified, user-facing fields.

The reference resolver below is the specification. The web app (web/tips.js), the server (help/materials.go) and
the Tab5 (paddy_core.c) each have their own copy of it, and every one is tested against the same two files:
tab5/tests/materials.txt (written by hand) and tab5/tests/materials_all.txt (every material, variant and model,
written by this tool).
"""
import json
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC = os.path.join(ROOT, "help", "materials.json")
MODELS = ["P1S", "P1P", "A1", "A1M", "X1C", "X1E", "H2D"]  # the order of the C tables; index 7 is "no model"
DOORS = ["unspecified", "open", "crack", "closed", "off"]  # the C enum order
STRIP = {"source", "unverified", "maintainer_notes"}  # never shown anywhere

DATA = json.load(open(SRC, encoding="utf-8"))


# ---------- the reference resolver ----------

def tokens(s):
    return [t for t in re.split(r"[^a-z0-9]+", s.lower()) if t]


def word_hits(word, toks):
    """A match word hits when its parts (split on anything but letters and digits) are consecutive tokens."""
    parts = tokens(word)
    if not parts:
        return False
    for i in range(len(toks) - len(parts) + 1):
        if toks[i:i + len(parts)] == parts:
            return True
    return False


def any_hits(words, toks):
    return any(word_hits(w, toks) for w in words)


def layered(m, variant, model):
    """The material's advice for one variant and printer model: default, then the variant, then the model."""
    r = dict(m["default"])
    if variant:
        r.update({k: v for k, v in m["variants"][variant].items() if k != "match"})
    if model and model in m["models"]:
        r.update(m["models"][model])
    return r


def pick_variant(m, toks):
    for name, v in m.get("variants", {}).items():
        if any_hits(v["match"], toks):
            return name
    return None


def resolve(ftype, model):
    """-> tip dict or None. One filament type string."""
    toks = tokens(ftype)
    for key in DATA["order"]:
        m = DATA["materials"][key]
        if any_hits(m["match"], toks):
            variant = pick_variant(m, toks)
            r = layered(m, variant, model)
            dl = r.get("door_lid") or {}
            return {
                "key": key, "name": m["name"], "variant": variant or "",
                "door": dl.get("value", "unspecified"), "bed_over_c": dl.get("bed_over_c", 0),
                "vent": bool((r.get("ventilation") or {}).get("needed")),
                "headline": r["headline"], "details": list(r["details"]),
                "plate": (r.get("plate") or {}).get("text", ""), "nozzle": (r.get("nozzle") or {}).get("text", ""),
                "dry": (r.get("dry") or {}).get("text", ""), "ams": (r.get("ams") or {}).get("text", ""),
            }
    return None


def demand(t):
    """Sort key for the most demanding filament: closed door first, then fresh air, then the `order` list."""
    d = 2 if t["door"] == "closed" else 1 if t["door"] in ("crack", "open") else 0
    return (-d, 0 if t["vent"] else 1, DATA["order"].index(t["key"]))


def pick(types, model):
    best = None
    for ft in types:
        t = resolve(ft, model)
        if t and (best is None or demand(t) < demand(best)):
            best = t
    return best


def door_at(t, bed_c):
    """The door advice for a bed target. bed_over_c says where the advice changes; with no bed target the plain value stands."""
    v = t["door"]
    over = t["bed_over_c"]
    if not over or not bed_c or bed_c <= 0:
        return v
    if bed_c > over:
        return "crack" if v == "closed" else v
    return "shut_ok" if v in ("crack", "open") else v


def chip(t, bed_c):
    d = door_at(t, bed_c)
    if d == "crack":
        return "Door: crack open"
    if d == "open":
        return "Door: open"
    if d == "closed":
        return "Keep door closed, ventilate" if t["vent"] else "Keep door closed"
    if d == "shut_ok":
        return "Door can stay shut"
    return "Print in fresh air" if t["vent"] else t["name"] + " tips"


# ---------- the shared example files ----------

def read_fixture(path):
    rows = []
    for ln in open(path, encoding="utf-8"):
        ln = ln.rstrip("\n")
        if not ln or ln.startswith("#"):
            continue
        rows.append(ln.split("|"))
    return rows


def check_fixture(path):
    """Every row of the hand-written file against the reference resolver. Returns a list of failures."""
    bad = []
    for c in read_fixture(path):
        c += [""] * (7 - len(c))
        ftype, model, key, head, bed, door, chp = c[:7]
        t = pick([x for x in ftype.split(";")], model)
        got_key, got_head = (t["key"], t["headline"]) if t else ("", "")
        if (got_key, got_head) != (key, head):
            bad.append("%s|%s: got %r %r, wanted %r %r" % (ftype, model, got_key, got_head, key, head))
        if t and bed:
            if door and door_at(t, float(bed)) != door:
                bad.append("%s|%s|%s: door %r, wanted %r" % (ftype, model, bed, door_at(t, float(bed)), door))
            if chp and chip(t, float(bed)) != chp:
                bad.append("%s|%s|%s: chip %r, wanted %r" % (ftype, model, bed, chip(t, float(bed)), chp))
        elif t and chp and chip(t, 0) != chp:
            bad.append("%s|%s: chip %r, wanted %r" % (ftype, model, chip(t, 0), chp))
    return bad


# ---------- web/materials.js ----------

def clean(o):
    if isinstance(o, dict):
        return {k: clean(v) for k, v in o.items() if k not in STRIP}
    return o


def make_js():
    d = {"order": DATA["order"], "materials": {k: clean(m) for k, m in DATA["materials"].items()}}
    return ("// Made by tools/genmaterials.py from help/materials.json (verified advice only). Do not edit.\n"
            "const MATERIALS=" + json.dumps(d, ensure_ascii=True, separators=(",", ":")) + ";\n")


# ---------- the C tables ----------

def cstr(s):
    return json.dumps(s, ensure_ascii=True)


def make_c():
    pool, offs = [""], {"": 0}  # offset 0 is the empty string

    def sid(s):
        if s not in offs:
            offs[s] = sum(len(x) + 1 for x in pool)
            pool.append(s)
        return offs[s]

    recs, recidx = [], {}
    mats = []  # (key, name, match, [(variant match)], index start)
    idx = []
    for key in DATA["order"]:
        m = DATA["materials"][key]
        variants = [None] + list(m.get("variants", {}))
        start = len(idx)
        for v in variants:
            for mi in range(8):
                model = MODELS[mi] if mi < 7 else ""
                r = layered(m, v, model)
                dl = r.get("door_lid") or {}
                det = list(r["details"]) + [""] * (3 - len(r["details"]))
                rec = (sid(r["headline"]), sid(det[0]), sid(det[1]), sid(det[2]),
                       sid((r.get("plate") or {}).get("text", "")), sid((r.get("nozzle") or {}).get("text", "")),
                       sid((r.get("dry") or {}).get("text", "")), sid((r.get("ams") or {}).get("text", "")),
                       DOORS.index(dl.get("value", "unspecified")), int(dl.get("bed_over_c", 0)),
                       1 if (r.get("ventilation") or {}).get("needed") else 0)
                if rec not in recidx:
                    recidx[rec] = len(recs)
                    recs.append(rec)
                idx.append(recidx[rec])
        mats.append((key, m["name"], m["match"], [m["variants"][v]["match"] for v in variants[1:]], start))
    assert len(recs) < 256 and sum(len(x) + 1 for x in pool) < 65535
    o = ["/* Made by tools/genmaterials.py from help/materials.json (verified advice only). Do not edit. */",
         "/* Print tips: %d records, %d bytes of text. Records are the layered advice (default, variant, model) worked out once. */"
         % (len(recs), sum(len(x) + 1 for x in pool)),
         "#define TIP_MODELS \"%s\"" % " ".join(MODELS),
         "/* door: 0 unspecified, 1 open, 2 crack, 3 closed, 4 off (the PADDY_TIP_DOOR_ values in paddy_core.h). Index 7 of a variant's row is \"no model\". */",
         "typedef struct { uint16_t head, det[3], plate, nozzle, dry, ams; uint8_t door, bed_over, vent; } tip_rec_t;",
         "static const char TIP_TXT[] ="]
    off = 0
    for s in pool:
        o.append("    %s /* %d */" % (cstr(s + "\0").replace("\\u0000", "\\0"), off))
        off += len(s) + 1
    o[-1] += ";"
    o.append("static const tip_rec_t TIP_REC[] = {")
    for r in recs:
        o.append("    {%d, {%d, %d, %d}, %d, %d, %d, %d, %d, %d, %d}," % r)
    o.append("};")
    o.append("static const uint8_t TIP_IDX[] = {")
    line = "   "
    for i in idx:
        line += " %d," % i
        if len(line) > 110:
            o.append(line)
            line = "   "
    o.append(line + "};")
    # match words: a hyphenated word is its parts in a row, written as "pet g" (words separated by a space)
    def words(ws):
        return ", ".join(cstr(" ".join(tokens(w))) for w in ws)
    o.append("static const struct { const char *key, *name; const char *const *match; const char *const *vmatch[4]; uint8_t nvar; uint16_t idx; } TIP_MAT[] = {")
    for key, name, match, vm, start in mats:
        assert len(vm) <= 4
        o.append("    {%s, %s, (const char *const[]){%s, 0}, {%s}, %d, %d}," % (
            cstr(key), cstr(name), words(match),
            ", ".join("(const char *const[]){%s, 0}" % words(x) for x in vm), len(vm), start))
    o.append("};")
    return "\n".join(o) + "\n", len(recs), sum(len(x) + 1 for x in pool)


# ---------- tab5/tests/materials_all.txt ----------

def sample_type(key, variant):
    """A filament type string that lands on this material and variant."""
    m = DATA["materials"][key]
    words = [m["match"][0]]
    if variant:
        words.append(m["variants"][variant]["match"][0])
    return " ".join(words)


def make_all():
    o = ["# Made by tools/genmaterials.py from help/materials.json. Do not edit.",
         "# type|model|key|headline|bed|door|chip|details (joined by ~)|plate|nozzle|dry|ams|vent",
         "# Every material and variant, for every printer model and for none (the empty model). The web app, the server and the Tab5 each resolve it the same way."]
    for key in DATA["order"]:
        m = DATA["materials"][key]
        for v in [None] + list(m.get("variants", {})):
            ft = sample_type(key, v)
            for model in MODELS + [""]:
                t = resolve(ft, model)
                assert t and t["key"] == key and (t["variant"] or None) == v, (ft, key, v, t and (t["key"], t["variant"]))
                o.append("|".join([ft, model, t["key"], t["headline"], "0", door_at(t, 0), chip(t, 0),
                                   "~".join(t["details"]), t["plate"], t["nozzle"], t["dry"], t["ams"], "1" if t["vent"] else "0"]))
    return "\n".join(o) + "\n"


# ---------- docs/user/materials.md ----------

MODEL_NAME = {"P1S": "P1S", "P1P": "P1P", "A1": "A1", "A1M": "A1 mini", "X1C": "X1 Carbon", "X1E": "X1E", "H2D": "H2D"}
LABEL = [("door_lid", "Door or lid"), ("chamber", "Chamber"), ("ventilation", "Fresh air"), ("plate", "Plate"), ("nozzle", "Nozzle"),
         ("dry", "Drying"), ("ams", "AMS"), ("first_layer_cooling", "First layer"), ("cooldown", "Cooling down")]
MONTHS = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]


def picture(name):
    """A picture line and its one-sentence caption, with the words kept in docs/img/alt.json and captions.json (written with the pictures)."""
    img = os.path.join(ROOT, "docs", "img")
    alt = json.load(open(os.path.join(img, "alt.json"), encoding="utf-8"))[name]
    cap = json.load(open(os.path.join(img, "captions.json"), encoding="utf-8"))[name]
    return ["![%s](../img/%s)" % (alt, name), "", "*%s*" % cap, ""]


def long_date(iso):
    y, m, d = iso.split("-")
    return "%d %s %s" % (int(d), MONTHS[int(m) - 1], y)


def field_text(v):
    """The one sentence a field says (door_lid, plate and the others are objects with a text; the rest are plain text)."""
    if v is None:
        return ""
    return v["text"] if isinstance(v, dict) else v


def page_title(url):
    return url.split("://", 1)[-1]  # the page as the reader would find it: wiki.bambulab.com/en/filament/pla


ACRONYMS = {"pla", "petg", "pet", "pa", "abs", "asa", "pc", "cf", "gf", "ams", "tpu", "pva", "bvoh"}


def variant_name(vn):
    """"pla-cf" -> PLA-CF, "tpu-for-ams" -> TPU for AMS, "silk" -> Silk."""
    w = vn.split("-")
    if all(x in ACRONYMS for x in w):
        return "-".join(x.upper() for x in w)
    out = [x.upper() if x in ACRONYMS else x for x in w]
    out[0] = out[0] if out[0] in {x.upper() for x in ACRONYMS} else out[0].capitalize()
    return " ".join(out)


def make_doc():
    d = DATA
    o = ["---", "group: Use Paddy", "order: 105", "type: reference", "audience: user", "---", "# Materials guide", "",
         "Which door, plate, nozzle and drying each filament likes, in plain words. "
         "<span class=\"tag untested\">Untested</span> This page is a short version of Bambu Lab's own guidance, taken from their wiki on %s, "
         "with a link under every material. Paddy is unofficial and is not endorsed by Bambu Lab. If a Bambu Lab page and this page differ, trust the Bambu Lab page. "
         "We have not checked these tips against each printer." % long_date(d["fetched"]), "",
         "Paddy shows the same advice on the screen as **Print tips**: a card when you start a print, a door tip on the front page and a button under each spool on the Filaments page. "
         "You can turn them off. See [Settings](settings.md#print-tips). The words below are the words on the screens.", "",
         *picture("tab5-print-tips.png"),
         *picture("tab5-print-tips-sheet.png"),
         "## How to read this page", "",
         "- Paddy picks the material from the spool the printer says is in use (the active AMS slot, or the external spool), then from the filament list in the job's file (for example PLA, PETG-CF or TPU 95A), then from the job's own temperatures. When these disagree, the stricter material wins. Carbon and glass fiber types (CF, GF) win over the base material, so PETG-CF follows the carbon fiber section. The tip holds steady for 60 seconds and never disappears while the active slot is briefly unknown. **Details** on the front page says where the tip came from.",
         "- The front page shows two short lines for the filament in use: **Open door a little** for PLA and PETG, **Keep door closed** for ABS, ASA, PC, PA and the carbon-fiber PET and nylon types, and **Ventilate the room** for ABS, ASA, PC and PA. The longer advice below is on the tips sheet.",
         "- With more than one filament in a print, Paddy shows the tip for the most demanding one: a closed door first, then fresh air.",
         "- A material with no section here shows no tip.",
         "- The advice for your printer comes first. The last part of each section lists what changes by printer model.",
         "- A line that depends on the bed says so. The door line for PLA changes with the bed temperature, and the door tip on the front page follows it.", ""]
    for key in d["order"][::-1]:  # the order of the file is the test order; the page goes from the most common material down
        pass
    page = ["pla", "petg", "tpu", "abs", "asa", "pc", "pa", "cf-gf", "pva-support"]
    assert sorted(page) == sorted(d["materials"]), "a material is missing from the page order"
    for key in page:
        m = d["materials"][key]
        r = m["default"]
        o += ["## " + m["name"], "", "**" + r["headline"] + ".**", ""]
        for f, lab in LABEL:
            t = field_text(r.get(f))
            if t:
                o.append("- **%s:** %s" % (lab, t))
        o.append("")
        if m.get("variants"):
            o += ["### Types that differ", ""]
            for vn, v in m["variants"].items():
                words = " or ".join("`%s`" % w for w in v["match"])
                parts = []
                for f, lab in LABEL:
                    if f in v and field_text(v[f]):
                        parts.append("%s: %s" % (lab, field_text(v[f])))
                if parts:
                    o.append("- **%s** (names with %s): %s" % (variant_name(vn), words, " ".join(parts)))
            o.append("")
        groups = []
        for mo in MODELS:
            ov = m["models"].get(mo)
            if not ov:
                continue
            texts = tuple((lab, field_text(ov[f])) for f, lab in LABEL if f in ov and field_text(ov[f]))
            if not texts:
                continue
            for g in groups:
                if g[1] == texts:
                    g[0].append(mo)
                    break
            else:
                groups.append(([mo], texts))
        if groups:
            o += ["### By printer", ""]
            for names, texts in groups:
                nm = [MODEL_NAME[x] for x in names]
                who = nm[0] if len(nm) == 1 else ", ".join(nm[:-1]) + " and " + nm[-1]
                o.append("- **%s:** %s" % (who, " ".join("%s: %s" % (lab, t) if lab != "Door or lid" else t for lab, t in texts)))
            o.append("")
        o += ["### Sources", ""]
        for s in m["source"]:
            cov = ", ".join(dict.fromkeys(dict(LABEL)[c].lower() for c in s["covers"] if c in dict(LABEL)))
            o.append("- [%s](%s), read %s (%s)" % (page_title(s["url"]), s["url"], long_date(s["fetched"]), cov))
        o.append("")
    o += ["## Still need help?", "",
          "If a tip looks wrong for your printer, check it against the Bambu Lab page linked under that material, then [open an issue](https://github.com/JesseWebDotCom/paddy/issues) and tell us the material, your printer model and the line you doubt.", ""]
    return "\n".join(o)


# ---------- main ----------

def outputs():
    c, nrec, nbytes = make_c()
    return {
        os.path.join(ROOT, "web", "materials.js"): make_js(),
        os.path.join(ROOT, "tab5", "components", "paddy_core", "paddy_materials.h"): c,
        os.path.join(ROOT, "tab5", "tests", "materials_all.txt"): make_all(),
        os.path.join(ROOT, "docs", "user", "materials.md"): make_doc(),
    }


def main():
    outs = outputs()
    bad = 0
    for p, t in outs.items():
        if "--check" in sys.argv:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != t:
                print("out of date:", os.path.relpath(p, ROOT))
                bad = 1
        else:
            open(p, "w", encoding="utf-8").write(t)
    if "--check" in sys.argv:
        for f in check_fixture(os.path.join(ROOT, "tab5", "tests", "materials.txt")):
            print("materials.txt:", f)
            bad = 1
        c = outs[os.path.join(ROOT, "tab5", "components", "paddy_core", "paddy_materials.h")]
        print("genmaterials: %s" % c.split("\n")[1].strip("/* ").strip())
    sys.exit(bad)


if __name__ == "__main__":
    main()
