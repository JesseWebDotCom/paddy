#!/usr/bin/env python3
"""Check help/materials.json (see help/materials.schema.md). Stdlib only."""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PATH = os.path.join(ROOT, "help", "materials.json")

MODELS = {"P1S", "P1P", "A1", "A1M", "X1C", "X1E", "H2D"}
FIELDS = ["door_lid", "chamber", "ventilation", "plate", "nozzle", "dry",
          "ams", "first_layer_cooling", "cooldown", "headline", "details"]
DERIVED = {"headline", "details"}  # written from the other facts, no source needed
DOOR = {"open", "crack", "closed", "off", "unspecified"}
AMS = {"works", "not_recommended", "no", "unspecified"}
GLUE = {"required", "advised", "optional", "not_recommended", "unspecified"}
NOZZLE = {"stainless", "hardened", "unspecified"}
DRY = {"yes", "recommended", "no"}
MAX_HEAD, MAX_DETAIL = 40, 70
DATE = re.compile(r"^\d{4}-\d{2}-\d{2}$")
EMOJI = re.compile("[←-⇿⌀-⏿①-➿⤀-⥿⬀-⯿"
                   "〰〽㊗㊙\U0001f000-\U0001faff️‍]")
errors = []


def err(msg):
    errors.append(msg)


def text_ok(where, s):
    if "—" in s:
        err("%s: em dash" % where)
    if EMOJI.search(s):
        err("%s: emoji" % where)


def walk_text(where, node):
    if isinstance(node, str):
        text_ok(where, node)
    elif isinstance(node, list):
        for i, v in enumerate(node):
            walk_text("%s[%d]" % (where, i), v)
    elif isinstance(node, dict):
        for k, v in node.items():
            walk_text("%s.%s" % (where, k), v)


def nonempty(val):
    return isinstance(val, str) and val.strip() != ""


def check_value(where, field, val):
    """Shape of one field's value (None is handled by the caller)."""
    if field in ("chamber", "first_layer_cooling", "cooldown"):
        if not nonempty(val):
            err("%s: must be a non-empty string" % where)
    elif field == "headline":
        if not nonempty(val):
            err("%s: must be a non-empty string" % where)
        elif len(val) > MAX_HEAD:
            err("%s: headline is %d chars (max %d)" % (where, len(val), MAX_HEAD))
    elif field == "details":
        if not isinstance(val, list) or not 2 <= len(val) <= 3:
            err("%s: details must be a list of 2 or 3 lines" % where)
        else:
            for i, line in enumerate(val):
                if not nonempty(line):
                    err("%s[%d]: empty line" % (where, i))
                elif len(line) > MAX_DETAIL:
                    err("%s[%d]: %d chars (max %d)" % (where, i, len(line), MAX_DETAIL))
    else:
        if not isinstance(val, dict):
            err("%s: must be an object" % where)
            return
        if not nonempty(val.get("text")):
            err("%s: needs a non-empty text" % where)
        if field == "door_lid":
            if val.get("value") not in DOOR:
                err("%s: value must be one of %s" % (where, sorted(DOOR)))
            if "bed_over_c" in val and not isinstance(val["bed_over_c"], (int, float)):
                err("%s: bed_over_c must be a number" % where)
        elif field == "ventilation":
            if not isinstance(val.get("needed"), bool):
                err("%s: needed must be true or false" % where)
        elif field == "plate":
            rec = val.get("recommended")
            if not isinstance(rec, list) or not rec or not all(isinstance(x, str) for x in rec):
                err("%s: recommended must be a list of plate names" % where)
            if val.get("glue") not in GLUE:
                err("%s: glue must be one of %s" % (where, sorted(GLUE)))
        elif field == "nozzle":
            if val.get("type") not in NOZZLE:
                err("%s: type must be one of %s" % (where, sorted(NOZZLE)))
        elif field == "dry":
            if val.get("needed") not in DRY:
                err("%s: needed must be one of %s" % (where, sorted(DRY)))
            for k in ("temp_c", "hours", "hours_max"):
                v = val.get(k)
                if v is not None and not isinstance(v, (int, float)):
                    err("%s: %s must be a number or null" % (where, k))
            if val.get("needed") in ("yes", "recommended"):
                if not isinstance(val.get("temp_c"), (int, float)) or \
                        not isinstance(val.get("hours"), (int, float)):
                    err("%s: temp_c and hours are needed when drying is advised" % where)
        elif field == "ams":
            if val.get("value") not in AMS:
                err("%s: value must be one of %s" % (where, sorted(AMS)))


def check_overrides(where, ov, covered, allow_null):
    if not isinstance(ov, dict):
        err("%s: must be an object" % where)
        return
    for field, val in ov.items():
        if field == "match":
            continue
        if field not in FIELDS:
            err("%s: unknown field %r" % (where, field))
            continue
        if val is None:
            if not allow_null:
                err("%s.%s: null is only allowed in default" % (where, field))
            continue
        check_value("%s.%s" % (where, field), field, val)
        if field not in DERIVED and field not in covered:
            err("%s.%s: no source covers this field" % (where, field))


def check_sources(where, m):
    covered = set()
    if not isinstance(m["source"], list) or not m["source"]:
        err("%s: needs at least one source" % where)
        return covered
    for i, s in enumerate(m["source"]):
        w = "%s.source[%d]" % (where, i)
        if not isinstance(s, dict):
            err("%s: must be an object" % w)
            continue
        if not str(s.get("url", "")).startswith("https://wiki.bambulab.com/"):
            err("%s: url must be a wiki.bambulab.com page" % w)
        if not DATE.match(str(s.get("fetched", ""))):
            err("%s: fetched must be YYYY-MM-DD" % w)
        cov = s.get("covers")
        if not isinstance(cov, list) or not cov:
            err("%s: covers must be a non-empty list" % w)
            continue
        for c in cov:
            if c not in FIELDS:
                err("%s: unknown covered field %r" % (w, c))
        covered.update(cov)
    return covered


def check_unverified(where, m):
    fields = set()
    if not isinstance(m["unverified"], list):
        err("%s: unverified must be a list" % where)
        return fields
    for i, u in enumerate(m["unverified"]):
        w = "%s.unverified[%d]" % (where, i)
        if not isinstance(u, dict) or u.get("verified") is not False:
            err("%s: must be an object with verified false" % w)
            continue
        for k in ("field", "claim", "why"):
            if not nonempty(u.get(k)):
                err("%s: needs %s" % (w, k))
        fields.add(u.get("field"))
    return fields


def check_material(mid, m):
    where = "materials.%s" % mid
    for k in ("name", "match", "default", "models", "source", "unverified"):
        if k not in m:
            err("%s: missing %s" % (where, k))
            return
    if not isinstance(m["match"], list) or not m["match"]:
        err("%s: match must be a non-empty list" % where)
    else:
        for w in m["match"]:
            if not nonempty(w) or w != w.lower():
                err("%s: match word %r must be lower-case text" % (where, w))
    covered = check_sources(where, m)
    unverified_fields = check_unverified(where, m)
    d = m["default"]
    if not isinstance(d, dict):
        err("%s.default: must be an object" % where)
        return
    for f in FIELDS:
        if f not in d:
            err("%s.default: missing %s" % (where, f))
        elif d[f] is None:
            if f in DERIVED:
                err("%s.default.%s: cannot be null" % (where, f))
            elif f not in unverified_fields:
                err("%s.default.%s: null needs an entry in unverified" % (where, f))
    check_overrides("%s.default" % where, d, covered, True)
    if not isinstance(m["models"], dict):
        err("%s.models: must be an object" % where)
    else:
        for code, ov in m["models"].items():
            if code not in MODELS:
                err("%s.models: unknown model code %r" % (where, code))
            check_overrides("%s.models.%s" % (where, code), ov, covered, False)
    for vid, v in (m.get("variants") or {}).items():
        w = "%s.variants.%s" % (where, vid)
        if not isinstance(v, dict) or not isinstance(v.get("match"), list) or not v["match"]:
            err("%s: needs a match list" % w)
            continue
        for word in v["match"]:
            if not nonempty(word) or word != word.lower():
                err("%s: match word %r must be lower-case" % (w, word))
        check_overrides(w, v, covered, False)


def main():
    try:
        with open(PATH, encoding="utf-8") as fh:
            data = json.load(fh)
    except (OSError, ValueError) as e:
        print("materials_check: cannot read %s: %s" % (PATH, e))
        return 1
    walk_text("file", data)
    if data.get("version") != 1:
        err("version must be 1")
    if not DATE.match(str(data.get("fetched", ""))):
        err("fetched must be YYYY-MM-DD")
    if not nonempty(data.get("note")):
        err("note is required")
    mats = data.get("materials")
    if not isinstance(mats, dict) or not mats:
        err("materials must be a non-empty object")
        mats = {}
    order = data.get("order")
    if order is not None and (not isinstance(order, list) or sorted(order) != sorted(mats)):
        err("order must list every material id exactly once")
    for mid, m in mats.items():
        if isinstance(m, dict):
            check_material(mid, m)
        else:
            err("materials.%s: must be an object" % mid)
    want = {"pla", "petg", "tpu", "abs", "asa", "pc", "pa", "cf-gf", "pva-support"}
    if want - set(mats):
        err("missing materials: %s" % sorted(want - set(mats)))
    if errors:
        print("materials_check: %d problem(s)" % len(errors))
        for e in errors:
            print("  - " + e)
        return 1
    print("materials_check: ok (%d materials)" % len(mats))
    return 0


if __name__ == "__main__":
    sys.exit(main())
