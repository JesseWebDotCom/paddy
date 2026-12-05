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
	// Override confirms past blockers that are a judgment call (the wrong printer model, nozzle or too little filament).
	Override bool `json:"override"`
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
