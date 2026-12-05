package printjob

import (
	"fmt"
	"math"
	"strconv"
	"strings"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

// Severity of one thing the check found.
const (
	Blocker = "blocker" // Start is off
	Warning = "warning" // the person may go on after reading it
	Tip     = "tip"     // good to know
)

// SpoolGrams is the weight Paddy assumes for a full spool. The AMS reports only a percent.
const SpoolGrams = 1000.0

// Issue is one finding, in plain words, with what to do about it.
type Issue struct {
	Severity string `json:"severity"`
	Code     string `json:"code"`
	Text     string `json:"text"`               // one sentence
	Next     string `json:"next,omitempty"`     // the next step
	Override bool   `json:"override,omitempty"` // a blocker the owner may confirm past
}

// Line is the issue as one string, for screens that show a plain list.
func (i Issue) Line() string {
	if i.Next == "" {
		return i.Text
	}
	return i.Text + " " + i.Next
}

type Result struct {
	Problems []string `json:"problems"` // blockers: cannot start
	Warnings []string `json:"warnings"` // go on only if the person insists
	Issues   []Issue  `json:"issues"`   // everything found, blockers first, with severity and next step
	// CanOverride is true when every blocker is a judgment call the owner may confirm past.
	CanOverride bool `json:"canOverride"`
}

func (r *Result) add(sev, code, text, next string, override bool) {
	r.Issues = append(r.Issues, Issue{Severity: sev, Code: code, Text: text, Next: next, Override: override})
}

func (r *Result) finish() {
	r.Problems, r.Warnings = []string{}, []string{}
	order := []Issue{}
	for _, sev := range []string{Blocker, Warning, Tip} {
		for _, i := range r.Issues {
			if i.Severity == sev {
				order = append(order, i)
			}
		}
	}
	r.Issues = order
	r.CanOverride = false
	n, ov := 0, 0
	for _, i := range r.Issues {
		switch i.Severity {
		case Blocker:
			r.Problems = append(r.Problems, i.Line())
			n++
			if i.Override {
				ov++
			}
		case Warning:
			r.Warnings = append(r.Warnings, i.Line())
		}
	}
	r.CanOverride = n > 0 && n == ov
}

// Check looks at the printer and the plate before anything is sent. It knows nothing about the
// file as a whole: see CheckFile.
func Check(plate *threemf.Plate, r Request, st bambu.State) Result {
	return CheckFile(nil, plate, r, st, 0)
}

// CheckFile is the "will this work?" check: the file against this printer and the filament in it.
// info may be nil (a file that has not been read); size is the file size in bytes, 0 if unknown.
func CheckFile(info *threemf.Info, plate *threemf.Plate, r Request, st bambu.State, size int64) (res Result) {
	defer res.finish()
	if !st.Online {
		res.add(Blocker, "offline", "The printer is offline.", "Check that it is on and on your Wi-Fi.", false)
	} else if st.Phase != "idle" && st.Phase != "done" && st.Phase != "failed" {
		res.add(Blocker, "busy", "The printer is busy.", "Wait until it is idle.", false)
	}
	if plate == nil {
		res.add(Blocker, "no-plate", "That plate is not in the file.", "", false)
		return res
	}
	if !plate.HasGcode {
		res.add(Blocker, "not-sliced", "This file has no print instructions for that plate.", "Slice it in Bambu Studio and export the .gcode.3mf file.", false)
	}
	if info != nil {
		checkProject(&res, info.Project, st, plate)
	}
	checkFilament(&res, plate, r, st)
	checkMaterials(&res, plate, r, st)
	if plate.Seconds > 0 {
		res.add(Tip, "time", fmt.Sprintf("This print takes about %s.", duration(plate.Seconds)), "", false)
	}
	if size > 100<<20 {
		res.add(Tip, "big", fmt.Sprintf("This file is big (%d MB).", size>>20), "The printer needs that much free space on its SD card. Paddy cannot see it, so delete old files there if sending fails.", false)
	}
	return res
}

func duration(sec int) string {
	m := (sec + 30) / 60
	if m < 60 {
		return fmt.Sprintf("%d min", m)
	}
	return fmt.Sprintf("%d h %02d min", m/60, m%60)
}

// withA puts "a" or "an" in front of a model name: "a P1S", "an A1 mini", "an X1 Carbon".
func withA(name string) string {
	if name != "" && strings.ContainsRune("AEFHILMNORSX", rune(name[0])) {
		return "an " + name
	}
	return "a " + name
}

func modelName(key string) string {
	if m, ok := bambu.Models[key]; ok {
		return m.Name
	}
	return key
}

func checkProject(res *Result, p threemf.Project, st bambu.State, plate *threemf.Plate) {
	want := bambu.ModelKey(p.PrinterModel)
	have := st.Model
	modelWrong := false
	if want != "" && have != "" && want != have {
		modelWrong = true
		res.add(Blocker, "model", fmt.Sprintf("This file was sliced for %s, and this printer is %s.", withA(modelName(want)), withA(modelName(have))),
			fmt.Sprintf("Slice it again for the %s in Bambu Studio.", modelName(have)), true)
	}
	if !modelWrong {
		if m, ok := bambu.Models[have]; ok && m.BedMM > 0 && p.BedMM > m.BedMM+1 {
			res.add(Blocker, "bed", fmt.Sprintf("The file is sliced for a %.0f mm plate and this printer has a %.0f mm one.", p.BedMM, m.BedMM),
				"Slice it again for this printer in Bambu Studio.", true)
		}
	}
	if p.NozzleMM > 0 && st.NozzleMM > 0 && math.Abs(p.NozzleMM-st.NozzleMM) > 0.01 {
		res.add(Blocker, "nozzle", fmt.Sprintf("The file is for a %s mm nozzle and the printer has a %s mm one.", mm(p.NozzleMM), mm(st.NozzleMM)),
			fmt.Sprintf("Change the nozzle, or slice it again for %s mm.", mm(st.NozzleMM)), true)
	}
	if p.Support {
		res.add(Tip, "support", "This print has support material.", "Pull it off once the part is cool.", false)
	}
	if p.Brim {
		res.add(Tip, "brim", "This print has a brim, a thin flat skirt around the part.", "Peel it off when the part is cool.", false)
	}
}

func mm(f float64) string { return strconv.FormatFloat(f, 'f', -1, 64) }

func checkFilament(res *Result, plate *threemf.Plate, r Request, st bambu.State) {
	if !r.UseAMS {
		if len(plate.Filaments) > 1 {
			res.add(Blocker, "colors", fmt.Sprintf("This print uses %d colors.", len(plate.Filaments)), "Use the AMS to print it.", false)
			return
		}
		for _, f := range plate.Filaments {
			if f.UsedG > 0 {
				res.add(Tip, "spool", fmt.Sprintf("This print needs about %.0f g of filament.", f.UsedG),
					"Paddy cannot see how much is left on the external spool, so check it by eye.", false)
			}
		}
		return
	}
	if len(r.AMS) != len(plate.Filaments) {
		res.add(Blocker, "mapping", fmt.Sprintf("Choose a slot for each of the %d colors in this print.", len(plate.Filaments)), "", false)
		return
	}
	byGlobal := map[int]bambu.Tray{}
	for _, t := range st.Trays {
		byGlobal[t.Unit*4+t.Slot] = t
	}
	used := map[int]int{}
	for i, f := range plate.Filaments {
		slot := r.AMS[i]
		used[slot]++
		t, ok := byGlobal[slot]
		if !ok || t.Type == "" || t.Type == "Empty" {
			res.add(Blocker, "empty", fmt.Sprintf("Slot %d is empty.", slot+1), fmt.Sprintf("Load %s in slot %d, or pick another slot.", orFilament(f.Type), slot+1), false)
			continue
		}
		if f.Type != "" && !strings.EqualFold(t.Type, f.Type) {
			res.add(Warning, "type", fmt.Sprintf("Color %d needs %s but slot %d holds %s.", i+1, f.Type, slot+1, t.Type),
				fmt.Sprintf("Load %s in slot %d, or pick another slot.", f.Type, slot+1), false)
		} else if d := colorDistance(f.Color, t.Color); d > 140 {
			res.add(Warning, "color", fmt.Sprintf("Color %d is %s in the file, but slot %d holds %s.", i+1, colorWord(f.Color), slot+1, colorWord(t.Color)),
				fmt.Sprintf("Load %s %s in slot %d, or print it in this color.", colorWord(f.Color), orFilament(f.Type), slot+1), false)
		}
		if t.Remain >= 0 && f.UsedG > 0 {
			left := float64(t.Remain) / 100 * SpoolGrams
			switch {
			case f.UsedG > left:
				res.add(Blocker, "short", fmt.Sprintf("Slot %d may run out: about %.0f g left, and this print needs %.0f g.", slot+1, left, f.UsedG),
					fmt.Sprintf("Load a fuller spool in slot %d. The AMS only guesses, so this is not exact.", slot+1), true)
			case f.UsedG > left*0.85:
				res.add(Warning, "tight", fmt.Sprintf("Slot %d is close: about %.0f g left for %.0f g.", slot+1, left, f.UsedG),
					"The AMS only guesses how much is left. Have a spare spool ready.", false)
			}
		} else if t.Remain < 0 && f.UsedG > 0 {
			res.add(Tip, "unknown", fmt.Sprintf("Paddy cannot tell how much is left in slot %d.", slot+1), fmt.Sprintf("This print needs about %.0f g. Check the spool.", f.UsedG), false)
		}
	}
	for slot, n := range used {
		if n > 1 {
			res.add(Warning, "twice", fmt.Sprintf("Slot %d is used for %d colors.", slot+1, n), "Give each color its own slot.", false)
		}
	}
}

func orFilament(t string) string {
	if t == "" {
		return "the filament"
	}
	return t
}

// checkMaterials warns about plastics this printer handles badly.
func checkMaterials(res *Result, plate *threemf.Plate, r Request, st bambu.State) {
	m := bambu.Models[st.Model]
	seen := map[string]bool{}
	for _, f := range plate.Filaments {
		t := strings.ToUpper(strings.TrimSpace(f.Type))
		if seen[t] {
			continue
		}
		seen[t] = true
		switch {
		case strings.HasPrefix(t, "ABS"), strings.HasPrefix(t, "ASA"), strings.HasPrefix(t, "PC"), strings.HasPrefix(t, "PA"), strings.HasPrefix(t, "PET-CF"), strings.HasPrefix(t, "PPS"):
			switch {
			case st.Model == "":
			case !m.Enclosed:
				res.add(Warning, "enclosure", fmt.Sprintf("%s needs a closed box, and the %s is open.", t, m.Name), "It will warp and give off fumes. Print it in an enclosure, in a room with fresh air.", false)
			case !m.Chamber:
				res.add(Warning, "enclosure", fmt.Sprintf("%s can warp and give off fumes on the %s, which has no heated chamber.", t, m.Name), "Keep the door closed, open a window, and keep the print small.", false)
			}
		case strings.HasPrefix(t, "TPU"):
			if r.UseAMS {
				res.add(Warning, "tpu", "TPU is soft and does not feed well through the AMS.", "Use the external spool, and print slowly.", false)
			} else {
				res.add(Tip, "tpu", "TPU is soft.", "Print it slowly and do not pull the filament by hand while it prints.", false)
			}
		}
	}
}

func hex(c string) (r, g, b int, ok bool) {
	c = strings.TrimPrefix(strings.ToLower(strings.TrimSpace(c)), "#")
	if len(c) >= 6 {
		n, err := strconv.ParseUint(c[:6], 16, 32)
		if err == nil {
			return int(n >> 16 & 255), int(n >> 8 & 255), int(n & 255), true
		}
	}
	return 0, 0, 0, false
}

// colorDistance is how far apart two colors look, 0 to about 440. Unknown colors are 0 (no complaint).
func colorDistance(a, b string) float64 {
	r1, g1, b1, ok1 := hex(a)
	r2, g2, b2, ok2 := hex(b)
	if !ok1 || !ok2 {
		return 0
	}
	// A cheap "redmean" weighting that tracks what an eye sees better than plain distance.
	rm := float64(r1+r2) / 2
	dr, dg, db := float64(r1-r2), float64(g1-g2), float64(b1-b2)
	return math.Sqrt((2+rm/256)*dr*dr + 4*dg*dg + (2+(255-rm)/256)*db*db)
}

func colorWord(c string) string {
	r, g, b, ok := hex(c)
	if !ok {
		return "another color"
	}
	mx, mn := max(r, g, b), min(r, g, b)
	switch {
	case mx < 60:
		return "black"
	case mn > 200:
		return "white"
	case mx-mn < 30 && mx < 130:
		return "dark gray"
	case mx-mn < 30:
		return "gray"
	case r >= g && r >= b:
		if g > 140 && b < 120 {
			return "orange or yellow"
		}
		if b > 140 {
			return "pink"
		}
		return "red"
	case g >= r && g >= b:
		return "green"
	}
	if r > 100 && g < 100 {
		return "purple"
	}
	return "blue"
}
