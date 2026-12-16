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
#define PS_STATUS_READY "READY"
#define PS_STATUS_DONE "DONE"
#define PS_PANEL_SAFETY_T "Do not touch inside"
#define PS_PANEL_SAFETY_S "Nozzle and bed can burn you"
#define PS_PANEL_SAFETY_TEMP_T "Do not touch inside"
#define PS_PANEL_SAFETY_TEMP_S "{name} is {deg}"
#define PS_PANEL_TIP_COOL_T "Open door a little"
#define PS_PANEL_TIP_COOL_S "{material} likes cool air"
#define PS_PANEL_TIP_WARM_T "Keep door closed"
#define PS_PANEL_TIP_WARM_S "{material} likes warm air"
#define PS_PANEL_TIP_VENT_T "Ventilate the room"
#define PS_PANEL_TIP_VENT_S "{material} gives off fumes"
#define PS_PANEL_WARN_T "Pause and check"
#define PS_PANEL_WARN_S "Possible {what}"
#define PS_PANEL_ERROR_T "Stop the print"
#define PS_PANEL_ERROR_S "{What} seen twice"
#define PS_PANEL_PRINTER_ERROR_T "Load filament, resume"
#define PS_PANEL_PRINTER_ERROR_S "Resume when ready"
#define PS_PANEL_LOW_FILAMENT_T "Check the spool"
#define PS_PANEL_LOW_FILAMENT_S "It may not last the whole print"
#define PS_PANEL_PRINTER_FIX_T "Fix it, then resume"
#define PS_PANEL_PRINTER_FIX_S "The print is paused safely"
#define PS_PANEL_ISSUE_ERROR_T "Check the printer now"
#define PS_PANEL_ISSUE_ERROR_S "See Details for what was found"
#define PS_PANEL_ISSUE_WARN_T "Check the printer soon"
#define PS_PANEL_ISSUE_WARN_S "See Details for what was found"
#define PS_PANEL_LOOK_ERROR_T "Go look at the printer"
#define PS_PANEL_LOOK_ERROR_S "Paddy cannot tell what is wrong"
#define PS_PANEL_WARMING_T "Printing starts soon"
#define PS_PANEL_WARMING_S "{name} {temp}"
#define PS_PANEL_COOL_WAIT_T "Wait for plate to cool"
#define PS_PANEL_COOL_WAIT_S "About {min} min left"
#define PS_PANEL_COOL_WAIT_TEMP_T "Wait for plate to cool"
#define PS_PANEL_COOL_WAIT_TEMP_S "{name} is {temp}"
#define PS_PANEL_AI_FINE_T "AI Watch is on"
#define PS_PANEL_AI_FINE_S "Last checked {ago}"
#define PS_PANEL_AI_LOOKING_T "AI Watch is looking"
#define PS_PANEL_AI_LOOKING_S "Checking again"
#define PS_PANEL_AI_SAW_T "AI Watch saw a problem"
#define PS_PANEL_AI_SAW_S "{why}, {ago}"
#define PS_PANEL_AI_FAIL_T "AI sees a failure"
#define PS_PANEL_AI_FAIL_S "{why}, {ago}"
#define PS_PANEL_AI_DOWN_T "Can't reach the AI"
#define PS_PANEL_AI_DOWN_S "AI Watch is not looking"
#define PS_PANEL_AI_CAMERA_T "AI can't see well"
#define PS_PANEL_AI_CAMERA_S "The camera view is poor"
#define PS_PANEL_AI_LIGHT_T "AI Watch needs light"
#define PS_PANEL_AI_LIGHT_S "The chamber light is off"
#define PS_PANEL_FIL_SLOT_T "{material} in slot {slot}"
#define PS_PANEL_FIL_SLOT_S "From the active spool"
#define PS_PANEL_FIL_EXT_T "{material}, external spool"
#define PS_PANEL_FIL_EXT_S "From the external spool"
#define PS_PANEL_FIL_JOB_T "Printing with {material}"
#define PS_PANEL_FIL_JOB_S "From the job's file"
#define PS_PANEL_STEP_CARD_T "Printer step"
#define PS_PANEL_STEP_CARD_S "The printer's own step"
#define PS_PANEL_LAYER_CARD_T "Layer {n} of {total}"
#define PS_PANEL_LAYER_CARD_S "Printing"
#define PS_PANEL_FINISHED_DONE_T "Plate is cooling"
#define PS_PANEL_FINISHED_DONE_S "Wait before you touch it"
#define PS_PANEL_FINISHED_FAILED_T "Check the print"
#define PS_PANEL_FINISHED_FAILED_S "Wait before you touch it"
#define PS_PANEL_FINISHED_NOW_T "Print finished"
#define PS_PANEL_FINISHED_NOW_S "A moment ago"
#define PS_PANEL_COOL_WAIT_NO_T "Wait for plate to cool"
#define PS_PANEL_COOL_WAIT_NO_S "It is still too hot"
#define PS_PANEL_REMOVE_PART_T "Remove the part"
#define PS_PANEL_REMOVE_PART_S "Plate is {deg}"
#define PS_PANEL_CLEAR_PLATE_T "Clear the plate"
#define PS_PANEL_CLEAR_PLATE_S "Before the next print"
#define PS_PANEL_CLEAR_PLATE_AGO_T "Clear the plate"
#define PS_PANEL_CLEAR_PLATE_AGO_S "Finished {ago}"
#define PS_PANEL_PICK_PRINT_T "Pick a print"
#define PS_PANEL_PICK_PRINT_S "Open the Library"
#define PS_PANEL_SAFE_TOUCH_T "Safe to touch"
#define PS_PANEL_SAFE_TOUCH_S "The door can be opened"
#define PS_PANEL_FAILED_CHECK_T "Check plate and nozzle"
#define PS_PANEL_FAILED_CHECK_S "Look before you print again"
#define PS_PANEL_DOOR_OPEN_T "The door is open"
#define PS_PANEL_DOOR_OPEN_S "Close it so the print stays warm"
#define PS_PANEL_NOTICE1_T "1 printer notice"
#define PS_PANEL_NOTICE1_S "Tap Details to read it"
#define PS_PANEL_NOTICE_N_T "{n} printer notices"
#define PS_PANEL_NOTICE_N_S "Tap Details to read them"
#define PS_ISSUE_WARN_TITLE "Possible {what}"
#define PS_ISSUE_WARN_PART "{words}, {ago}"
#define PS_ISSUE_ERROR_TITLE "{What} detected"
#define PS_ISSUE_ERROR_PART "Seen twice, {ago}"
#define PS_ISSUE_RUNOUT_TITLE "Filament ran out"
#define PS_ISSUE_RUNOUT_PART "Load filament, then resume"
#define PS_ISSUE_LOW_TITLE "Filament is running low"
#define PS_ISSUE_LOW_PART "Check the spool in use"
#define PS_ISSUE_ERROR_CODE_LINE "Code {code}"
#define PS_AI_WATCHING "Watching"
#define PS_AI_CHECKING "Checking now"
#define PS_AI_POSSIBLE "Possible problem"
#define PS_AI_FAILING "Print failing"
#define PS_AI_UNREACHABLE "Can't reach the AI"
#define PS_AI_VERDICT "Last look: {verdict}, {pct}% sure"
#define PS_AI_WHEN "Checked {ago}"
#define PS_AI_EVERY "Every {min} min"
#define PS_AI_WHO "Checked by the vision model ({model})"
#define PS_AI_KIND_PRINT "Looked at: the print itself"
#define PS_AI_KIND_SAFETY "Looked at: smoke and flame"
#define PS_AI_KIND_CAMERA "Looked at: the camera picture"
#define PS_AI_KIND_LIGHT "Looked at: the chamber light"
#define PS_AI_KIND_UNCLEAR "Looked at: a picture it could not judge"
#define PS_AI_VOTES "{votes} of {need} looks agree"
#define PS_AI_FRAMES "Compared {frames} pictures"
#define PS_AI_LIGHT_AUTO "AI Watch turned the light on"
#define PS_SAVER_READY "READY"
#define PS_SAVER_DONE "DONE"
#define PS_SAVER_FINISHED "Finished {ago}"
#define PS_SAVER_FAILED_AGO "Failed {ago}"
#define PS_SAVER_REMOVE "Part ready to remove"
#define PS_SAVER_COOLING "{name} {temp}"
#define PS_SAVER_LOOK "Look at the printer · tap to look"
#define PS_SAVER_LOOK_WARN "Possible {what} · tap to look"
#define PS_SAVER_OFFLINE "Printer offline"
#define PS_SAVER_READY_BY "Ready by {at}"
#define PS_SAVER_READY_BY_PCT "Ready by {at} · {pct}%"
#define PS_SAVER_READY_BY_BED "Ready by {at} · Bed {temp}"
#define PS_SAVER_WAKE "Tap to wake"
#define PS_ABOUT_TITLE "About Paddy"
#define PS_ABOUT_LINE "Paddy is free and open source. If you find it useful, you can sponsor its development on GitHub."
#define PS_ABOUT_URL "https://github.com/sponsors/JesseWebDotCom"
#define PS_ABOUT_SCAN "Scan to open the Sponsors page on your phone. Nothing is sent from here."
#define PS_ABOUT_CLOSE "Close"
#define PS_ABOUT_MAIPAI "AI Watch works with MaiPai Home, your own AI at home."
#define PS_ABOUT_MAIPAI_URL "https://github.com/getmaipai/home"

/* the problem words, by the model's problem key */
typedef struct { const char *key, *name, *sees, *words, *errTitle, *errPart; } ps_problem_t;
static const ps_problem_t PS_PROBLEMS[] = {
    {"spaghetti", "spaghetti", "spaghetti", "Tangled filament", "", ""},
    {"detached", "detached part", "a detached part", "A loose part", "", ""},
    {"blob", "blob", "a blob", "A nozzle blob", "", ""},
    {"layer-shift", "layer shift", "a layer shift", "Layers shifted", "", ""},
    {"no-extrusion", "no extrusion", "no extrusion", "No filament out", "", ""},
    {"smoke", "smoke", "smoke", "Smoke", "{What} seen", "Seen {ago}"},
    {"flame", "flame", "a flame", "A flame", "{What} seen", "Seen {ago}"},
    {"toolhead-off", "toolhead off", "a loose toolhead", "A loose toolhead", "", ""},
    {"plate-off", "loose plate", "a loose plate", "A loose plate", "", ""},
    {"plate-missing", "no plate", "no build plate", "No build plate", "", ""},
    {"knocked-loose", "loose print", "a loose print", "A loose print", "", ""},
    {"toolhead-hit", "toolhead hit", "a toolhead crash", "A toolhead crash", "", ""},
    {"first-layer", "bad first layer", "a weak first layer", "A weak first layer", "", ""},
    {"plate-not-clear", "stray object", "a stray object", "Something on the plate", "", ""},
    {"plate-type", "plate check", "another plate", "A different plate", "", ""},
    {"other", "problem", "a problem", "Something odd", "", ""},
};

/* every line that must fit on one line: the id, the text with its placeholders filled by the worst case, the font size and the width in pixels */
typedef struct { const char *id, *text; int px, width; } ps_line_t;
static const ps_line_t PS_LINES[] = {
    {"status.printing", "PRINTING", 52, 868},
    {"status.warming", "WARMING UP", 52, 868},
    {"status.cooling", "COOLING DOWN", 52, 868},
    {"status.paused", "PAUSED", 52, 868},
    {"status.finished", "FINISHED", 52, 868},
    {"status.failed", "FAILED", 52, 868},
    {"status.check", "CHECK PRINT", 52, 868},
    {"status.failing", "PRINT FAILING", 52, 868},
    {"status.runout", "FILAMENT RUNOUT", 52, 868},
    {"status.lowfil", "LOW FILAMENT", 52, 868},
    {"status.error", "PRINTER ERROR", 52, 868},
    {"status.ready", "READY", 52, 868},
    {"status.done", "DONE", 52, 868},
    {"panel.safety.t", "Do not touch inside", 34, 502},
    {"panel.safety.s", "Nozzle and bed can burn you", 26, 502},
    {"panel.safetyTemp.t", "Do not touch inside", 34, 502},
    {"panel.safetyTemp.s", "Nozzle is 120°C", 26, 502},
    {"panel.tipCool.t", "Open door a little", 34, 502},
    {"panel.tipCool.s", "PETG likes cool air", 26, 502},
    {"panel.tipWarm.t", "Keep door closed", 34, 502},
    {"panel.tipWarm.s", "PETG likes warm air", 26, 502},
    {"panel.tipVent.t", "Ventilate the room", 34, 502},
    {"panel.tipVent.s", "PETG gives off fumes", 26, 502},
    {"panel.warn.t", "Pause and check", 34, 502},
    {"panel.warn.s", "Possible bad first layer", 26, 502},
    {"panel.error.t", "Stop the print", 34, 502},
    {"panel.error.s", "Bad first layer seen twice", 26, 502},
    {"panel.printerError.t", "Load filament, resume", 34, 502},
    {"panel.printerError.s", "Resume when ready", 26, 502},
    {"panel.lowFilament.t", "Check the spool", 34, 502},
    {"panel.lowFilament.s", "It may not last the whole print", 26, 502},
    {"panel.printerFix.t", "Fix it, then resume", 34, 502},
    {"panel.printerFix.s", "The print is paused safely", 26, 502},
    {"panel.issueError.t", "Check the printer now", 34, 502},
    {"panel.issueError.s", "See Details for what was found", 26, 502},
    {"panel.issueWarn.t", "Check the printer soon", 34, 502},
    {"panel.issueWarn.s", "See Details for what was found", 26, 502},
    {"panel.lookError.t", "Go look at the printer", 34, 502},
    {"panel.lookError.s", "Paddy cannot tell what is wrong", 26, 502},
    {"panel.warming.t", "Printing starts soon", 34, 502},
    {"panel.warming.s", "Nozzle 100°C of 110°C", 26, 502},
    {"panel.coolWait.t", "Wait for plate to cool", 34, 502},
    {"panel.coolWait.s", "About 15 min left", 26, 502},
    {"panel.coolWaitTemp.t", "Wait for plate to cool", 34, 502},
    {"panel.coolWaitTemp.s", "Nozzle is 100°C of 110°C", 26, 502},
    {"panel.aiFine.t", "AI Watch is on", 34, 502},
    {"panel.aiFine.s", "Last checked 10 min ago", 26, 502},
    {"panel.aiLooking.t", "AI Watch is looking", 34, 502},
    {"panel.aiLooking.s", "Checking again", 26, 502},
    {"panel.aiSaw.t", "AI Watch saw a problem", 34, 502},
    {"panel.aiSaw.s", "a lump on the nozzle, 10 min ago", 26, 502},
    {"panel.aiFail.t", "AI sees a failure", 34, 502},
    {"panel.aiFail.s", "a lump on the nozzle, 10 min ago", 26, 502},
    {"panel.aiDown.t", "Can't reach the AI", 34, 502},
    {"panel.aiDown.s", "AI Watch is not looking", 26, 502},
    {"panel.aiCamera.t", "AI can't see well", 34, 502},
    {"panel.aiCamera.s", "The camera view is poor", 26, 502},
    {"panel.aiLight.t", "AI Watch needs light", 34, 502},
    {"panel.aiLight.s", "The chamber light is off", 26, 502},
    {"panel.filSlot.t", "PETG in slot 4", 34, 502},
    {"panel.filSlot.s", "From the active spool", 26, 502},
    {"panel.filExt.t", "PETG, external spool", 34, 502},
    {"panel.filExt.s", "From the external spool", 26, 502},
    {"panel.filJob.t", "Printing with PETG", 34, 502},
    {"panel.filJob.s", "From the job's file", 26, 502},
    {"panel.stepCard.t", "Printer step", 34, 502},
    {"panel.stepCard.s", "The printer's own step", 26, 502},
    {"panel.layerCard.t", "Layer 3 of 300", 34, 502},
    {"panel.layerCard.s", "Printing", 26, 502},
    {"panel.finishedDone.t", "Plate is cooling", 34, 502},
    {"panel.finishedDone.s", "Wait before you touch it", 26, 502},
    {"panel.finishedFailed.t", "Check the print", 34, 502},
    {"panel.finishedFailed.s", "Wait before you touch it", 26, 502},
    {"panel.finishedNow.t", "Print finished", 34, 502},
    {"panel.finishedNow.s", "A moment ago", 26, 502},
    {"panel.coolWaitNo.t", "Wait for plate to cool", 34, 502},
    {"panel.coolWaitNo.s", "It is still too hot", 26, 502},
    {"panel.removePart.t", "Remove the part", 34, 502},
    {"panel.removePart.s", "Plate is 120°C", 26, 502},
    {"panel.clearPlate.t", "Clear the plate", 34, 502},
    {"panel.clearPlate.s", "Before the next print", 26, 502},
    {"panel.clearPlateAgo.t", "Clear the plate", 34, 502},
    {"panel.clearPlateAgo.s", "Finished 10 min ago", 26, 502},
    {"panel.pickPrint.t", "Pick a print", 34, 502},
    {"panel.pickPrint.s", "Open the Library", 26, 502},
    {"panel.safeTouch.t", "Safe to touch", 34, 502},
    {"panel.safeTouch.s", "The door can be opened", 26, 502},
    {"panel.failedCheck.t", "Check plate and nozzle", 34, 502},
    {"panel.failedCheck.s", "Look before you print again", 26, 502},
    {"panel.doorOpen.t", "The door is open", 34, 502},
    {"panel.doorOpen.s", "Close it so the print stays warm", 26, 502},
    {"panel.notice1.t", "1 printer notice", 34, 502},
    {"panel.notice1.s", "Tap Details to read it", 26, 502},
    {"panel.noticeN.t", "3 printer notices", 34, 502},
    {"panel.noticeN.s", "Tap Details to read them", 26, 502},
    {"issue.warnTitle", "Possible bad first layer", 30, 868},
    {"issue.warnPart", "Something on the plate, 10 min ago", 22, 868},
    {"issue.errorTitle", "Bad first layer detected", 30, 868},
    {"issue.errorPart", "Seen twice, 10 min ago", 22, 868},
    {"issue.runoutTitle", "Filament ran out", 30, 868},
    {"issue.runoutPart", "Load filament, then resume", 22, 868},
    {"issue.lowTitle", "Filament is running low", 30, 868},
    {"issue.lowPart", "Check the spool in use", 22, 868},
    {"issue.errorCodeLine", "Code 0300 0100 0001 0007", 22, 868},
    {"ai.watching", "Watching", 22, 700},
    {"ai.checking", "Checking now", 22, 700},
    {"ai.possible", "Possible problem", 22, 700},
    {"ai.failing", "Print failing", 22, 700},
    {"ai.unreachable", "Can't reach the AI", 22, 700},
    {"ai.verdict", "Last look: possible problem, 100% sure", 22, 700},
    {"ai.when", "Checked 10 min ago", 22, 700},
    {"ai.every", "Every 15 min", 22, 700},
    {"ai.who", "Checked by the vision model (MaiPai Home vision)", 22, 700},
    {"ai.kindPrint", "Looked at: the print itself", 22, 700},
    {"ai.kindSafety", "Looked at: smoke and flame", 22, 700},
    {"ai.kindCamera", "Looked at: the camera picture", 22, 700},
    {"ai.kindLight", "Looked at: the chamber light", 22, 700},
    {"ai.kindUnclear", "Looked at: a picture it could not judge", 22, 700},
    {"ai.votes", "3 of 3 looks agree", 22, 700},
    {"ai.frames", "Compared 2 pictures", 22, 700},
    {"ai.lightAuto", "AI Watch turned the light on", 22, 700},
    {"saver.ready", "READY", 46, 1180},
    {"saver.done", "DONE", 46, 1180},
    {"saver.finished", "Finished 10 min ago", 46, 1180},
    {"saver.failedAgo", "Failed 10 min ago", 46, 1180},
    {"saver.remove", "Part ready to remove", 46, 1180},
    {"saver.cooling", "Nozzle 100°C of 110°C", 46, 1180},
    {"saver.look", "Look at the printer · tap to look", 46, 1180},
    {"saver.lookWarn", "Possible bad first layer · tap to look", 46, 1180},
    {"saver.offline", "Printer offline", 46, 1180},
    {"saver.readyBy", "Ready by 11:06 PM", 46, 1180},
    {"saver.readyByPct", "Ready by 11:06 PM · 100%", 46, 1180},
    {"saver.readyByBed", "Ready by 11:06 PM · Bed 100°C of 110°C", 46, 1180},
    {"saver.wake", "Tap to wake", 46, 1180},
    {"home.startingSoon", "Starting soon", 26, 502},
    {"home.preheating", "Preheating", 26, 502},
    {"home.preheatSub", "Not printing yet", 26, 502},
    {"home.almostDone", "Almost done", 26, 502},
    {"home.heaterLab", "Nozzle, target 100°C of 110°C", 26, 502},
    {"home.plateCooling", "Cooling down", 26, 502},
    {"home.waitTouch", "Wait before you touch it", 26, 502},
    {"home.readyToPrint", "Ready to print", 26, 502},
    {"home.readyNext", "Ready for your next print", 26, 502},
    {"home.readySub", "Nothing is printing", 26, 502},
    {"home.plateLab", "plate", 26, 502},
    {"home.nozzleLab", "nozzle", 26, 502},
    {"home.failedBig", "Print failed", 26, 502},
    {"home.failedSub", "Stopped at 100%", 26, 502},
    {"home.tookFor", "Print took 10 h 35 m", 26, 502},
    {"home.layersDone", "3 layers printed", 26, 502},
    {"home.printDone", "Print finished", 26, 502},
    {"home.chipAuxFan", "Aux fan", 26, 502},
    {"home.chipChamberFan", "Chamber fan", 26, 502},
    {"home.chipNozzle", "Nozzle", 26, 502},
    {"home.chipBed", "Bed", 26, 502},
    {"problem.smoke.errorTitle", "Bad first layer seen", 30, 868},
    {"problem.smoke.panelSub", "Bad first layer seen", 26, 502},
    {"problem.smoke.errorPart", "Seen 10 min ago", 22, 868},
    {"problem.flame.errorTitle", "Bad first layer seen", 30, 868},
    {"problem.flame.panelSub", "Bad first layer seen", 26, 502},
    {"problem.flame.errorPart", "Seen 10 min ago", 22, 868},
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
