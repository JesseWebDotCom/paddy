// Package printjob builds the command that starts a print and checks that it
// is safe to send.
//
// UNVERIFIED ON A REAL PRINTER. The message layout follows the public
// OpenBambuAPI notes. The exact AMS mapping rules are described unclearly
// there, so multi-color prints are sent as one slot per color in slicer order
// and are labelled experimental in the app.
package printjob

import (
	"encoding/json"
	"fmt"
	"strings"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

type Options struct {
	BedLeveling   bool `json:"bedLeveling"`
	FlowCali      bool `json:"flowCali"`
	VibrationCali bool `json:"vibrationCali"`
	LayerInspect  bool `json:"layerInspect"`
	Timelapse     bool `json:"timelapse"`
}

type Request struct {
	Name    string  `json:"name"`  // file name on the printer, like "Benchy.gcode.3mf"
	Plate   int     `json:"plate"` // 1-based
	Options Options `json:"options"`
	UseAMS  bool    `json:"useAms"`
	AMS     []int   `json:"ams"` // slot for each color, in slicer order
	Force   bool    `json:"force"`
}

// SubtaskName is the print's display name: the file name without extensions.
func SubtaskName(file string) string {
	n := strings.TrimSuffix(file, ".3mf")
	n = strings.TrimSuffix(n, ".gcode")
	return n
}

// ProjectFile builds the MQTT message that starts a print from a file that is
// already on the printer's storage.
func ProjectFile(r Request, md5hex string) []byte {
	if r.Plate < 1 {
		r.Plate = 1
	}
	var mapping any = ""
	if r.UseAMS && len(r.AMS) > 0 {
		mapping = r.AMS
	}
	m := map[string]any{
		"sequence_id": "0", "command": "project_file",
		"param":      fmt.Sprintf("Metadata/plate_%d.gcode", r.Plate),
		"project_id": "0", "profile_id": "0", "task_id": "0", "subtask_id": "0",
		"subtask_name": SubtaskName(r.Name),
		"file":         "",
		"url":          "ftp:///" + r.Name,
		"md5":          strings.ToUpper(md5hex),
		"timelapse":    r.Options.Timelapse,
		"bed_type":     "auto",
		// The public notes spell this both ways, so send both. Unknown keys are ignored.
		"bed_leveling": r.Options.BedLeveling, "bed_levelling": r.Options.BedLeveling,
		"flow_cali": r.Options.FlowCali, "vibration_cali": r.Options.VibrationCali,
		"layer_inspect": r.Options.LayerInspect,
		"ams_mapping":   mapping, "use_ams": r.UseAMS,
	}
	b, _ := json.Marshal(map[string]any{"print": m})
	return b
}

// SkipObjects builds the message that cancels objects on the plate.
func SkipObjects(ids []int) []byte {
	b, _ := json.Marshal(map[string]any{"print": map[string]any{"sequence_id": "0", "command": "skip_objects", "obj_list": ids}})
	return b
}

type Result struct {
	Problems []string `json:"problems"` // stop: cannot start
	Warnings []string `json:"warnings"` // go on only if the person insists
}

// Check looks at the printer and the file before anything is sent.
func Check(plate *threemf.Plate, r Request, st bambu.State) Result {
	res := Result{Problems: []string{}, Warnings: []string{}}
	bad := func(s string) { res.Problems = append(res.Problems, s) }
	warn := func(s string) { res.Warnings = append(res.Warnings, s) }
	if !st.Online {
		bad("The printer is offline.")
	} else if st.Phase != "idle" && st.Phase != "done" && st.Phase != "failed" {
		bad("The printer is busy. Wait until it is idle.")
	}
	if plate == nil {
		bad("That plate is not in the file.")
		return res
	}
	if !plate.HasGcode {
		bad("This file has no print instructions for that plate. Slice it in Bambu Studio and export the .gcode.3mf file.")
	}
	if !r.UseAMS {
		if len(plate.Filaments) > 1 {
			bad("This print uses " + fmt.Sprint(len(plate.Filaments)) + " colors. Use the AMS to print it.")
		}
		return res
	}
	if len(r.AMS) != len(plate.Filaments) {
		bad(fmt.Sprintf("Choose a slot for each of the %d colors in this print.", len(plate.Filaments)))
		return res
	}
	byGlobal := map[int]bambu.Tray{}
	for _, t := range st.Trays {
		byGlobal[t.Unit*4+t.Slot] = t
	}
	for i, f := range plate.Filaments {
		slot := r.AMS[i]
		t, ok := byGlobal[slot]
		if !ok || t.Type == "" || t.Type == "Empty" {
			bad(fmt.Sprintf("Slot %d is empty. Load %s or pick another slot.", slot+1, f.Type))
			continue
		}
		if f.Type != "" && !strings.EqualFold(t.Type, f.Type) {
			warn(fmt.Sprintf("Color %d needs %s but slot %d holds %s.", i+1, f.Type, slot+1, t.Type))
		}
		// An estimate: assume a 1 kg spool.
		if t.Remain >= 0 && f.UsedG > 0 && float64(t.Remain)*10 < f.UsedG*1.05 {
			warn(fmt.Sprintf("Slot %d may not have enough filament (about %d g left, this print needs %.0f g). The AMS can only estimate.", slot+1, t.Remain*10, f.UsedG))
		}
	}
	return res
}
