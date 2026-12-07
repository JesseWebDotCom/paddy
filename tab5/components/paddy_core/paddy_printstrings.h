/* Generated from help/printscreen.json by tools/genprintstrings.py. Do not edit. English; the other languages are in the JSON. */
#pragma once

#define PS_STATUS_PRINTING "PRINTING"
#define PS_STATUS_WARMING "WARMING UP"
#define PS_STATUS_COOLING "COOLING DOWN"
#define PS_STATUS_PAUSED "PAUSED"
#define PS_STATUS_FINISHED "FINISHED"
#define PS_STATUS_FAILED "FAILED"
#define PS_STATUS_CHECK "CHECK PRINT"
#define PS_STATUS_FAILING "PRINT FAILING"
#define PS_STATUS_RUNOUT "FILAMENT RUNOUT"
#define PS_STATUS_LOWFIL "LOW FILAMENT"
#define PS_STATUS_ERROR "PRINTER ERROR"
#define PS_PANEL_SAFETY_T "Do not touch inside"
#define PS_PANEL_SAFETY_S "The hot nozzle and bed could burn you"
#define PS_PANEL_TIP_COOL_T "Keep door open a little"
#define PS_PANEL_TIP_COOL_S "You're printing {material}, which likes cool air"
#define PS_PANEL_TIP_WARM_T "Keep door closed"
#define PS_PANEL_TIP_WARM_S "You're printing {material}, which likes warm air"
#define PS_PANEL_WARN_T "Pause and check the print"
#define PS_PANEL_WARN_S "AI is {pct}% sure it sees {sees}"
#define PS_PANEL_ERROR_T "Stop the print"
#define PS_PANEL_ERROR_S "{What} seen twice in a row"
#define PS_PANEL_PRINTER_ERROR_T "Load filament and resume"
#define PS_PANEL_PRINTER_ERROR_S "Resume when ready"
#define PS_PANEL_LOW_FILAMENT_T "Check the spool"
#define PS_PANEL_LOW_FILAMENT_S "It may not last the whole print"
#define PS_PANEL_PRINTER_FIX_T "Fix the problem, then resume"
#define PS_PANEL_PRINTER_FIX_S "The print is paused safely"
#define PS_PANEL_ISSUE_ERROR_T "Look at the printer now"
#define PS_PANEL_ISSUE_ERROR_S "The card above says what was found"
#define PS_PANEL_ISSUE_WARN_T "Check the printer soon"
#define PS_PANEL_ISSUE_WARN_S "The card above says what was found"
#define PS_ISSUE_WARN_TITLE "Possible {what}, {pct}% sure"
#define PS_ISSUE_WARN_PART "AI saw {words} {ago}"
#define PS_ISSUE_ERROR_TITLE "{What}, twice in a row"
#define PS_ISSUE_ERROR_PART "AI saw {words} {ago}"
#define PS_ISSUE_RUNOUT_TITLE "Filament ran out"
#define PS_ISSUE_RUNOUT_PART "Load filament, then resume the print"
#define PS_ISSUE_LOW_TITLE "Filament is running low"
#define PS_ISSUE_LOW_PART "Check the spool in use"
#define PS_ISSUE_ERROR_CODE_LINE "Code {code}. Resume once it is fixed"
#define PS_AI_WATCHING "Watching"
#define PS_AI_CHECKING "Checking now"
#define PS_AI_POSSIBLE "Possible problem"
#define PS_AI_FAILING "Print failing"
#define PS_AI_UNREACHABLE "Can't reach the AI"
#define PS_AI_VERDICT "Last look: {verdict}, {pct}% sure"
#define PS_AI_WHEN "Checked {ago}"
#define PS_AI_EVERY "Every {min} min"
#define PS_AI_WHO "Looked at by {model}"
#define PS_SAVER_READY "READY"
#define PS_SAVER_DONE "DONE"
#define PS_SAVER_FINISHED "Finished {ago}"
#define PS_SAVER_FAILED_AGO "Failed {ago}"
#define PS_SAVER_REMOVE "Part ready to remove"
#define PS_SAVER_COOLING "Plate cooling {temp}"
#define PS_SAVER_LOOK "Look at the printer · tap to look"
#define PS_SAVER_LOOK_WARN "Possible {what} · tap to look"
#define PS_SAVER_OFFLINE "Printer offline"
#define PS_SAVER_READY_BY "Ready by {at}"
#define PS_SAVER_READY_BY_PCT "Ready by {at} · {pct}%"
#define PS_SAVER_READY_BY_BED "Ready by {at} · Bed {temp}"
#define PS_SAVER_WAKE "Tap to wake"

/* the problem words, by the model's problem key */
typedef struct { const char *key, *name, *sees, *words, *errTitle, *errPart; } ps_problem_t;
static const ps_problem_t PS_PROBLEMS[] = {
    {"spaghetti", "spaghetti", "spaghetti", "tangled filament", "", ""},
    {"detached", "detached part", "a detached part", "a loose part", "", ""},
    {"blob", "blob", "a blob", "a nozzle blob", "", ""},
    {"layer-shift", "layer shift", "a layer shift", "layers shifted", "", ""},
    {"no-extrusion", "no extrusion", "no extrusion", "no filament out", "", ""},
    {"smoke", "smoke", "smoke", "smoke", "{What} seen", "AI saw {words} {ago}"},
    {"flame", "flame", "a flame", "a flame", "{What} seen", "AI saw {words} {ago}"},
    {"toolhead-off", "toolhead off", "the toolhead out of place", "a loose toolhead", "", ""},
    {"plate-off", "plate out of place", "a plate out of place", "a loose plate", "", ""},
    {"knocked-loose", "loose print", "a print knocked loose", "a loose print", "", ""},
    {"toolhead-hit", "toolhead hit", "the toolhead hit the print", "a toolhead crash", "", ""},
    {"first-layer", "first layer problem", "a first layer problem", "a weak first layer", "", ""},
    {"plate-not-clear", "object on the plate", "something on the plate", "something on the plate", "", ""},
    {"plate-type", "plate check", "a different plate", "a different plate", "", ""},
    {"other", "problem", "a problem", "something odd", "", ""},
};

/* every line that must fit on one line: the id, the text with its placeholders filled by the worst case, the font size and the width in pixels */
typedef struct { const char *id, *text; int px, width; } ps_line_t;
static const ps_line_t PS_LINES[] = {
    {"status.printing", "PRINTING", 26, 300},
    {"status.warming", "WARMING UP", 26, 300},
    {"status.cooling", "COOLING DOWN", 26, 300},
    {"status.paused", "PAUSED", 26, 300},
    {"status.finished", "FINISHED", 26, 300},
    {"status.failed", "FAILED", 26, 300},
    {"status.check", "CHECK PRINT", 26, 300},
    {"status.failing", "PRINT FAILING", 26, 300},
    {"status.runout", "FILAMENT RUNOUT", 26, 300},
    {"status.lowfil", "LOW FILAMENT", 26, 300},
    {"status.error", "PRINTER ERROR", 26, 300},
    {"panel.safety.t", "Do not touch inside", 22, 640},
    {"panel.safety.s", "The hot nozzle and bed could burn you", 14, 640},
    {"panel.tipCool.t", "Keep door open a little", 22, 640},
    {"panel.tipCool.s", "You're printing PETG, which likes cool air", 14, 640},
    {"panel.tipWarm.t", "Keep door closed", 22, 640},
    {"panel.tipWarm.s", "You're printing PETG, which likes warm air", 14, 640},
    {"panel.warn.t", "Pause and check the print", 22, 640},
    {"panel.warn.s", "AI is 100% sure it sees the toolhead hit the print", 14, 640},
    {"panel.error.t", "Stop the print", 22, 640},
    {"panel.error.s", "Plate out of place seen twice in a row", 14, 640},
    {"panel.printerError.t", "Load filament and resume", 22, 640},
    {"panel.printerError.s", "Resume when ready", 14, 640},
    {"panel.lowFilament.t", "Check the spool", 22, 640},
    {"panel.lowFilament.s", "It may not last the whole print", 14, 640},
    {"panel.printerFix.t", "Fix the problem, then resume", 22, 640},
    {"panel.printerFix.s", "The print is paused safely", 14, 640},
    {"panel.issueError.t", "Look at the printer now", 22, 640},
    {"panel.issueError.s", "The card above says what was found", 14, 640},
    {"panel.issueWarn.t", "Check the printer soon", 22, 640},
    {"panel.issueWarn.s", "The card above says what was found", 14, 640},
    {"issue.warnTitle", "Possible plate out of place, 100% sure", 26, 880},
    {"issue.warnPart", "AI saw the toolhead out of place 10 min ago", 26, 880},
    {"issue.errorTitle", "Plate out of place, twice in a row", 26, 880},
    {"issue.errorPart", "AI saw the toolhead out of place 10 min ago", 26, 880},
    {"issue.runoutTitle", "Filament ran out", 26, 880},
    {"issue.runoutPart", "Load filament, then resume the print", 26, 880},
    {"issue.lowTitle", "Filament is running low", 26, 880},
    {"issue.lowPart", "Check the spool in use", 26, 880},
    {"issue.errorCodeLine", "Code 0300 0100 0001 0007. Resume once it is fixed", 26, 880},
    {"ai.watching", "Watching", 22, 700},
    {"ai.checking", "Checking now", 22, 700},
    {"ai.possible", "Possible problem", 22, 700},
    {"ai.failing", "Print failing", 22, 700},
    {"ai.unreachable", "Can't reach the AI", 22, 700},
    {"ai.verdict", "Last look: possible problem, 100% sure", 22, 700},
    {"ai.when", "Checked 10 min ago", 22, 700},
    {"ai.every", "Every 15 min", 22, 700},
    {"ai.who", "Looked at by MaiPai Home vision", 22, 700},
    {"saver.ready", "READY", 26, 760},
    {"saver.done", "DONE", 26, 760},
    {"saver.finished", "Finished 10 min ago", 26, 760},
    {"saver.failedAgo", "Failed 10 min ago", 26, 760},
    {"saver.remove", "Part ready to remove", 26, 760},
    {"saver.cooling", "Plate cooling 100° of 110°", 26, 760},
    {"saver.look", "Look at the printer · tap to look", 26, 760},
    {"saver.lookWarn", "Possible plate out of place · tap to look", 26, 760},
    {"saver.offline", "Printer offline", 26, 760},
    {"saver.readyBy", "Ready by 11:06 PM", 26, 760},
    {"saver.readyByPct", "Ready by 11:06 PM · 100%", 26, 760},
    {"saver.readyByBed", "Ready by 11:06 PM · Bed 100° of 110°", 26, 760},
    {"saver.wake", "Tap to wake", 26, 760},
    {"problem.smoke.errorTitle", "Plate out of place seen", 26, 880},
    {"problem.smoke.panelSub", "Plate out of place seen", 14, 640},
    {"problem.smoke.errorPart", "AI saw the toolhead out of place 10 min ago", 26, 880},
    {"problem.flame.errorTitle", "Plate out of place seen", 26, 880},
    {"problem.flame.panelSub", "Plate out of place seen", 14, 640},
    {"problem.flame.errorPart", "AI saw the toolhead out of place 10 min ago", 26, 880},
};

/* the quick temperature chips: a label and degrees, per heater; the sheet adds a Job chip */
typedef struct { const char *name; int t; } ps_preset_t;
static const ps_preset_t PS_PRESETS_BED[] = {
    {"Off", 0},
    {"PLA", 60},
    {"PETG", 80},
    {"ABS", 100},
    {"ASA", 100},
    {"TPU", 50},
};
static const ps_preset_t PS_PRESETS_NOZZLE[] = {
    {"Off", 0},
    {"PLA", 210},
    {"PETG", 240},
    {"ABS", 260},
    {"ASA", 260},
    {"TPU", 230},
};
#define PS_PRESET_JOB "Job"
