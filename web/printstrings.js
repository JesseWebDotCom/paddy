// Generated from help/printscreen.json and help/presets.json by tools/genprintstrings.py. Do not edit.
const PS={
 "fit": {
  "title": {
   "px": 34,
   "width": 502,
   "note": "an instruction panel title, bold, at the real 1280 px panel"
  },
  "sub": {
   "px": 26,
   "width": 502,
   "note": "an instruction panel subtitle"
  },
  "issue": {
   "px": 30,
   "width": 868,
   "note": "the title and part lines of the top card, replaced by the issue"
  },
  "status": {
   "px": 52,
   "width": 868,
   "note": "the status word, all capitals, bold"
  },
  "ai": {
   "px": 22,
   "width": 700,
   "note": "a line of the AI detail sheet"
  },
  "saver": {
   "px": 46,
   "width": 1180,
   "note": "a line of the clock screen saver, at the real 1280 px size"
  },
  "issuePart": {
   "px": 22,
   "width": 868,
   "note": "the part line of the top card, replaced by the issue's second line"
  }
 },
 "limits": {
  "title": 22,
  "issueTitle": 24,
  "sub": 34,
  "note": "Characters, not pixels: a panel or issue title is at most 22, a subtitle or part line at most 34, always on one line."
 },
 "problems": {
  "spaghetti": {
   "name": "spaghetti",
   "sees": "spaghetti",
   "words": "Tangled filament"
  },
  "detached": {
   "name": "detached part",
   "sees": "a detached part",
   "words": "A loose part"
  },
  "blob": {
   "name": "blob",
   "sees": "a blob",
   "words": "A nozzle blob"
  },
  "layer-shift": {
   "name": "layer shift",
   "sees": "a layer shift",
   "words": "Layers shifted"
  },
  "no-extrusion": {
   "name": "no extrusion",
   "sees": "no extrusion",
   "words": "No filament out"
  },
  "smoke": {
   "name": "smoke",
   "sees": "smoke",
   "words": "Smoke",
   "errorTitle": "{What} seen",
   "errorPart": "Seen {ago}"
  },
  "flame": {
   "name": "flame",
   "sees": "a flame",
   "words": "A flame",
   "errorTitle": "{What} seen",
   "errorPart": "Seen {ago}"
  },
  "toolhead-off": {
   "name": "toolhead off",
   "sees": "a loose toolhead",
   "words": "A loose toolhead"
  },
  "plate-off": {
   "name": "loose plate",
   "sees": "a loose plate",
   "words": "A loose plate"
  },
  "plate-missing": {
   "name": "no plate",
   "sees": "no build plate",
   "words": "No build plate"
  },
  "knocked-loose": {
   "name": "loose print",
   "sees": "a loose print",
   "words": "A loose print"
  },
  "toolhead-hit": {
   "name": "toolhead hit",
   "sees": "a toolhead crash",
   "words": "A toolhead crash"
  },
  "first-layer": {
   "name": "bad first layer",
   "sees": "a weak first layer",
   "words": "A weak first layer"
  },
  "plate-not-clear": {
   "name": "stray object",
   "sees": "a stray object",
   "words": "Something on the plate"
  },
  "plate-type": {
   "name": "plate check",
   "sees": "another plate",
   "words": "A different plate"
  },
  "other": {
   "name": "problem",
   "sees": "a problem",
   "words": "Something odd"
  }
 },
 "langs": {
  "en": {
   "status": {
    "printing": "PRINTING",
    "warming": "WARMING UP",
    "cooling": "COOLING DOWN",
    "paused": "PAUSED",
    "finished": "FINISHED",
    "failed": "FAILED",
    "check": "CHECK PRINT",
    "failing": "PRINT FAILING",
    "runout": "FILAMENT RUNOUT",
    "lowfil": "LOW FILAMENT",
    "error": "PRINTER ERROR",
    "ready": "READY",
    "done": "DONE"
   },
   "panel": {
    "safety": {
     "t": "Do not touch inside",
     "s": "Nozzle and bed can burn you"
    },
    "safetyTemp": {
     "t": "Do not touch inside",
     "s": "{name} is {deg}"
    },
    "tipCool": {
     "t": "Open door a little",
     "s": "{material} likes cool air"
    },
    "tipWarm": {
     "t": "Keep door closed",
     "s": "{material} likes warm air"
    },
    "tipVent": {
     "t": "Ventilate the room",
     "s": "{material} gives off fumes"
    },
    "warn": {
     "t": "Pause and check",
     "s": "Possible {what}"
    },
    "error": {
     "t": "Stop the print",
     "s": "{What} seen twice"
    },
    "printerError": {
     "t": "Load filament, resume",
     "s": "Resume when ready"
    },
    "lowFilament": {
     "t": "Check the spool",
     "s": "It may not last the whole print"
    },
    "printerFix": {
     "t": "Fix it, then resume",
     "s": "The print is paused safely"
    },
    "issueError": {
     "t": "Check the printer now",
     "s": "See Details for what was found"
    },
    "issueWarn": {
     "t": "Check the printer soon",
     "s": "See Details for what was found"
    },
    "lookError": {
     "t": "Go look at the printer",
     "s": "Paddy cannot tell what is wrong"
    },
    "warming": {
     "t": "Printing starts soon",
     "s": "{name} {temp}"
    },
    "coolWait": {
     "t": "Wait for plate to cool",
     "s": "About {min} min left"
    },
    "coolWaitTemp": {
     "t": "Wait for plate to cool",
     "s": "{name} is {temp}"
    },
    "aiFine": {
     "t": "AI Watch is on",
     "s": "Last checked {ago}"
    },
    "aiLooking": {
     "t": "AI Watch is looking",
     "s": "Checking again"
    },
    "aiSaw": {
     "t": "AI Watch saw a problem",
     "s": "{why}, {ago}"
    },
    "aiFail": {
     "t": "AI sees a failure",
     "s": "{why}, {ago}"
    },
    "aiDown": {
     "t": "Can't reach the AI",
     "s": "AI Watch is not looking"
    },
    "aiCamera": {
     "t": "AI can't see well",
     "s": "The camera view is poor"
    },
    "aiLight": {
     "t": "AI Watch needs light",
     "s": "The chamber light is off"
    },
    "filSlot": {
     "t": "{material} in slot {slot}",
     "s": "From the active spool"
    },
    "filExt": {
     "t": "{material}, external spool",
     "s": "From the external spool"
    },
    "filJob": {
     "t": "Printing with {material}",
     "s": "From the job's file"
    },
    "stepCard": {
     "t": "Printer step",
     "s": "The printer's own step"
    },
    "layerCard": {
     "t": "Layer {n} of {total}",
     "s": "Printing"
    },
    "finishedDone": {
     "t": "Plate is cooling",
     "s": "Wait before you touch it"
    },
    "finishedFailed": {
     "t": "Check the print",
     "s": "Wait before you touch it"
    },
    "finishedNow": {
     "t": "Print finished",
     "s": "A moment ago"
    },
    "coolWaitNo": {
     "t": "Wait for plate to cool",
     "s": "It is still too hot"
    },
    "removePart": {
     "t": "Remove the part",
     "s": "Plate is {deg}"
    },
    "clearPlate": {
     "t": "Clear the plate",
     "s": "Before the next print"
    },
    "clearPlateAgo": {
     "t": "Clear the plate",
     "s": "Finished {ago}"
    },
    "pickPrint": {
     "t": "Pick a print",
     "s": "Open the Library"
    },
    "safeTouch": {
     "t": "Safe to touch",
     "s": "The door can be opened"
    },
    "failedCheck": {
     "t": "Check plate and nozzle",
     "s": "Look before you print again"
    },
    "doorOpen": {
     "t": "The door is open",
     "s": "Close it so the print stays warm"
    },
    "notice1": {
     "t": "1 printer notice",
     "s": "Tap Details to read it"
    },
    "noticeN": {
     "t": "{n} printer notices",
     "s": "Tap Details to read them"
    }
   },
   "issue": {
    "warnTitle": "Possible {what}",
    "warnPart": "{words}, {ago}",
    "errorTitle": "{What} detected",
    "errorPart": "Seen twice, {ago}",
    "runoutTitle": "Filament ran out",
    "runoutPart": "Load filament, then resume",
    "lowTitle": "Filament is running low",
    "lowPart": "Check the spool in use",
    "errorCodeLine": "Code {code}"
   },
   "ai": {
    "watching": "Watching",
    "checking": "Checking now",
    "possible": "Possible problem",
    "failing": "Print failing",
    "unreachable": "Can't reach the AI",
    "verdict": "Last look: {verdict}, {pct}% sure",
    "when": "Checked {ago}",
    "every": "Every {min} min",
    "who": "Checked by the vision model ({model})",
    "kindPrint": "Looked at: the print itself",
    "kindSafety": "Looked at: smoke and flame",
    "kindCamera": "Looked at: the camera picture",
    "kindLight": "Looked at: the chamber light",
    "kindUnclear": "Looked at: a picture it could not judge",
    "votes": "{votes} of {need} looks agree",
    "frames": "Compared {frames} pictures",
    "lightAuto": "AI Watch turned the light on"
   },
   "saver": {
    "ready": "READY",
    "done": "DONE",
    "finished": "Finished {ago}",
    "failedAgo": "Failed {ago}",
    "remove": "Part ready to remove",
    "cooling": "{name} {temp}",
    "look": "Look at the printer · tap to look",
    "lookWarn": "Possible {what} · tap to look",
    "offline": "Printer offline",
    "readyBy": "Ready by {at}",
    "readyByPct": "Ready by {at} · {pct}%",
    "readyByBed": "Ready by {at} · Bed {temp}",
    "wake": "Tap to wake"
   },
   "home": {
    "startingSoon": "Starting soon",
    "preheating": "Preheating",
    "preheatSub": "Not printing yet",
    "almostDone": "Almost done",
    "heaterLab": "{name}, target {temp}",
    "plateCooling": "Cooling down",
    "waitTouch": "Wait before you touch it",
    "readyToPrint": "Ready to print",
    "readyNext": "Ready for your next print",
    "readySub": "Nothing is printing",
    "plateLab": "plate",
    "nozzleLab": "nozzle",
    "failedBig": "Print failed",
    "failedSub": "Stopped at {pct}%",
    "tookFor": "Print took {dur}",
    "layersDone": "{n} layers printed",
    "printDone": "Print finished",
    "chipAuxFan": "Aux fan",
    "chipChamberFan": "Chamber fan",
    "chipNozzle": "Nozzle",
    "chipBed": "Bed"
   }
  }
 },
 "aboutPage": {
  "title": "About Paddy",
  "line": "Paddy is free and open source. If you find it useful, you can sponsor its development on GitHub.",
  "url": "https://github.com/sponsors/JesseWebDotCom",
  "scan": "Scan to open the Sponsors page on your phone. Nothing is sent from here.",
  "close": "Close",
  "maipai": "AI Watch works with MaiPai Home, your own AI at home.",
  "maipaiUrl": "https://github.com/getmaipai/home"
 },
 "presets": {
  "job": "Job",
  "bed": [
   {
    "name": "Off",
    "t": 0
   },
   {
    "name": "PLA",
    "t": 60
   },
   {
    "name": "PETG",
    "t": 80
   },
   {
    "name": "ABS",
    "t": 100
   },
   {
    "name": "ASA",
    "t": 100
   },
   {
    "name": "TPU",
    "t": 50
   }
  ],
  "nozzle": [
   {
    "name": "Off",
    "t": 0
   },
   {
    "name": "PLA",
    "t": 210
   },
   {
    "name": "PETG",
    "t": 240
   },
   {
    "name": "ABS",
    "t": 260
   },
   {
    "name": "ASA",
    "t": 260
   },
   {
    "name": "TPU",
    "t": 230
   }
  ]
 }
};
