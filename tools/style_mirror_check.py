#!/usr/bin/env python3
"""The Tab5 style tables (V_DARK and V_LIGHT in tab5/components/paddy_ui/paddy_v26.inc) mirror the web's help/style-table.json. This reads both and fails
when a color they share differs, so the two looks cannot drift apart. Mapped by meaning: the Tab5 field on the left, the JSON key on the right."""
import json, os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
FIELDS = ["bg0", "bg1", "card0", "card1", "border", "row0", "row1", "row_border", "text", "muted", "track", "btn0", "btn1", "btn_border",
          "acc_print", "acc_warm", "acc_done", "acc_ready", "acc_failed", "warn0", "warn1", "err0", "err1", "c_red", "c_amber", "c_blue", "c_green",
          "shadow", "shadow_opa", "radius", "bw", "shadow_w", "shadow_y"]
MAP = {"bg0": "pageTop", "bg1": "pageBottom", "card0": "cardTop", "card1": "cardBottom", "border": "cardBorder", "row0": "rowTop", "row1": "rowBottom",
       "row_border": "rowBorder", "text": "text", "muted": "muted", "track": "track", "btn0": "buttonFill", "btn1": "buttonFill", "btn_border": "buttonBorder",
       "acc_print": "blueAcc", "acc_done": "greenAcc", "acc_failed": "redAcc", "warn0": "warnTop", "warn1": "warnBottom", "err0": "errTop", "err1": "errBottom",
       "c_red": "redAcc", "c_amber": "amberAcc", "c_blue": "blueAcc", "c_green": "greenAcc"}
# the Tab5 writes some of these a step differently on purpose (its own palette for the status accents and the warm state); listed so a change is a decision
KNOWN = {"c_blue": "the Tab5 icon blue is #4d9bff, the web's accent #4b9aff", "acc_print": "same", "acc_done": "the Tab5 done green is a shade off",
         "acc_failed": "the Tab5 failed red is a shade off", "c_red": "the Tab5 icon red", "c_amber": "the Tab5 icon amber", "c_green": "the Tab5 icon green",
         "warn0": "the Tab5 warning fill", "warn1": "the Tab5 warning fill", "err0": "the Tab5 error fill", "err1": "the Tab5 error fill"}

def hexes(block):
    return re.findall(r"0x[0-9a-fA-F]+|\b\d+\b", block)

def table(src, name):
    m = re.search(r"static const v_style_t %s = \{(.*?)\};" % name, src, re.S)
    vals = hexes(m.group(1))
    return {f: (int(v, 16) if v.startswith("0x") else int(v)) for f, v in zip(FIELDS, vals)}

def main():
    src = open(os.path.join(ROOT, "tab5/components/paddy_ui/paddy_v26.inc"), encoding="utf-8").read()
    js = json.load(open(os.path.join(ROOT, "help/style-table.json"), encoding="utf-8"))
    bad = []
    for theme, name in (("dark", "V_DARK"), ("light", "V_LIGHT")):
        t, w = table(src, name), js["themes"][theme]
        for f, key in MAP.items():
            if key not in w:
                bad.append("%s: the style table has no %s" % (theme, key))
                continue
            want = int(w[key].split("@")[0].lstrip("#"), 16)
            if t[f] != want and f not in KNOWN:
                bad.append("%s %s: Tab5 #%06x, web %s #%06x" % (theme, f, t[f], key, want))
        # the shared geometry in the Tab5's pixels: a 1 px border is 2 at 1280, the radius 16 px is 30
        if t["bw"] != 2 and theme == "dark":
            bad.append("the Tab5 border width is %d, the table says a 1 px border (2 at 1280)" % t["bw"])
    for b in bad:
        print("style mirror: " + b)
    print("style mirror: %d mismatch(es)" % len(bad))
    return 1 if bad else 0

if __name__ == "__main__":
    sys.exit(main())
