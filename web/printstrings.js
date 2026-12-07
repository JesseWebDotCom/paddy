// Generated from help/printscreen.json and help/presets.json by tools/genprintstrings.py. Do not edit.
const PS={
 "fit": {
  "title": {
   "px": 42,
   "width": 617,
   "note": "an instruction panel title, bold, at the real 1280 px panel"
  },
  "sub": {
   "px": 26,
   "width": 617,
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
 "problems": {
  "spaghetti": {
   "name": "spaghetti",
   "sees": "spaghetti",
   "words": "tangled filament"
  },
  "detached": {
   "name": "detached part",
   "sees": "a detached part",
   "words": "a loose part"
  },
  "blob": {
   "name": "blob",
   "sees": "a blob",
   "words": "a nozzle blob"
  },
  "layer-shift": {
   "name": "layer shift",
   "sees": "a layer shift",
   "words": "layers shifted"
  },
  "no-extrusion": {
   "name": "no extrusion",
   "sees": "no extrusion",
   "words": "no filament out"
  },
  "smoke": {
   "name": "smoke",
   "sees": "smoke",
   "words": "smoke",
   "errorTitle": "{What} seen",
   "errorPart": "AI saw {words} {ago}"
  },
  "flame": {
   "name": "flame",
   "sees": "a flame",
   "words": "a flame",
   "errorTitle": "{What} seen",
   "errorPart": "AI saw {words} {ago}"
  },
  "toolhead-off": {
   "name": "toolhead off",
   "sees": "a loose toolhead",
   "words": "a loose toolhead"
  },
  "plate-off": {
   "name": "plate out of place",
   "sees": "a loose plate",
   "words": "a loose plate"
  },
  "knocked-loose": {
   "name": "loose print",
   "sees": "a loose print",
   "words": "a loose print"
  },
  "toolhead-hit": {
   "name": "toolhead hit",
   "sees": "a toolhead crash",
   "words": "a toolhead crash"
  },
  "first-layer": {
   "name": "first layer problem",
   "sees": "a weak first layer",
   "words": "a weak first layer"
  },
  "plate-not-clear": {
   "name": "object on the plate",
   "sees": "a stray object",
   "words": "something on the plate"
  },
  "plate-type": {
   "name": "plate check",
   "sees": "another plate",
   "words": "a different plate"
  },
  "other": {
   "name": "problem",
   "sees": "a problem",
   "words": "something odd"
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
    "error": "PRINTER ERROR"
   },
   "panel": {
    "safety": {
     "t": "Do not touch inside",
     "s": "The hot nozzle and bed could burn you"
    },
    "tipCool": {
     "t": "Keep door open a little",
     "s": "You're printing {material}, which likes cool air"
    },
    "tipWarm": {
     "t": "Keep door closed",
     "s": "You're printing {material}, which likes warm air"
    },
    "warn": {
     "t": "Pause and check the print",
     "s": "AI is {pct}% sure it sees {sees}"
    },
    "error": {
     "t": "Stop the print",
     "s": "{What} seen twice in a row"
    },
    "printerError": {
     "t": "Load filament and resume",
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
     "t": "Look at the printer now",
     "s": "The card above says what was found"
    },
    "issueWarn": {
     "t": "Check the printer soon",
     "s": "The card above says what was found"
    },
    "warming": {
     "t": "Printing starts soon",
     "s": "{name} {temp}, nothing for you to do"
    }
   },
   "issue": {
    "warnTitle": "Possible {what}, {pct}% sure",
    "warnPart": "AI saw {words} {ago}",
    "errorTitle": "{What}, twice in a row",
    "errorPart": "AI saw {words} {ago}",
    "runoutTitle": "Filament ran out",
    "runoutPart": "Load filament, then resume the print",
    "lowTitle": "Filament is running low",
    "lowPart": "Check the spool in use",
    "errorCodeLine": "Code {code}. Resume once it is fixed"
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
    "who": "Looked at by {model}"
   },
   "saver": {
    "ready": "READY",
    "done": "DONE",
    "finished": "Finished {ago}",
    "failedAgo": "Failed {ago}",
    "remove": "Part ready to remove",
    "cooling": "Plate cooling {temp}",
    "look": "Look at the printer · tap to look",
    "lookWarn": "Possible {what} · tap to look",
    "offline": "Printer offline",
    "readyBy": "Ready by {at}",
    "readyByPct": "Ready by {at} · {pct}%",
    "readyByBed": "Ready by {at} · Bed {temp}",
    "wake": "Tap to wake"
   }
  }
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
