package printjob

import (
	"strings"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

func p1s() bambu.State {
	st := idle()
	st.Model = "P1S"
	st.NozzleMM = 0.4
	st.Trays = []bambu.Tray{
		{Unit: 0, Slot: 0, Type: "PLA", Color: "#ffffff", Remain: 80},
		{Unit: 0, Slot: 1, Type: "PLA", Color: "#101010", Remain: 10},
		{Unit: 0, Slot: 2, Type: "PETG", Color: "#ff0000", Remain: -1},
		{Unit: 0, Slot: 3, Type: "Empty", Remain: -1},
	}
	return st
}

func file(model string, nozzle, bed float64, fils ...threemf.Filament) (*threemf.Info, *threemf.Plate) {
	p := threemf.Plate{Index: 1, HasGcode: true, Seconds: 5400, Filaments: fils}
	return &threemf.Info{Plates: []threemf.Plate{p}, Project: threemf.Project{PrinterModel: model, NozzleMM: nozzle, BedMM: bed}}, &p
}

func pla(g float64, color string) threemf.Filament {
	return threemf.Filament{ID: 1, Type: "PLA", Color: color, UsedG: g}
}

func codes(r Result, sev string) string {
	var c []string
	for _, i := range r.Issues {
		if i.Severity == sev {
			c = append(c, i.Code)
		}
	}
	return strings.Join(c, ",")
}

func TestAGoodFileHasNoBlockersOrWarnings(t *testing.T) {
	info, p := file("C12", 0.4, 256, pla(30, "#ffffff"))
	r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, p1s(), 5<<20)
	if len(r.Problems)+len(r.Warnings) != 0 || r.CanOverride {
		t.Fatalf("%+v", r)
	}
	if codes(r, Tip) != "time" || !strings.Contains(r.Issues[0].Text, "1 h 30 min") {
		t.Fatalf("tips: %+v", r.Issues)
	}
}

func TestOtherPrinterModel(t *testing.T) {
	for _, id := range []string{"N1", "Bambu Lab A1 mini", "C11", "BL-P001"} {
		info, p := file(id, 0.4, 180, pla(30, "#ffffff"))
		r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, p1s(), 0)
		if codes(r, Blocker) != "model" || !r.CanOverride || !strings.Contains(r.Problems[0], "Slice it again for the P1S") {
			t.Fatalf("%s: %+v", id, r)
		}
	}
	info, p := file("O9X", 0.4, 256, pla(30, "#ffffff")) // a model Paddy does not know: no complaint
	if r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, p1s(), 0); len(r.Problems) != 0 {
		t.Fatalf("%+v", r)
	}
}

func TestBedAndNozzle(t *testing.T) {
	info, p := file("C12", 0.6, 350, pla(30, "#ffffff"))
	r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, p1s(), 0)
	if codes(r, Blocker) != "bed,nozzle" || !r.CanOverride {
		t.Fatalf("%+v", r.Issues)
	}
	if !strings.Contains(r.Problems[1], "0.6 mm nozzle and the printer has a 0.4 mm") {
		t.Fatal(r.Problems[1])
	}
	st := p1s()
	st.NozzleMM = 0 // the printer has not said: no complaint
	if r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, st, 0); strings.Contains(codes(r, Blocker), "nozzle") {
		t.Fatal("nozzle checked without knowing it")
	}
}

func TestFilamentAmounts(t *testing.T) {
	// slot 2 has 10% of 1 kg = 100 g
	info, p := file("C12", 0.4, 256, pla(150, "#101010"))
	r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{1}}, p1s(), 0)
	if codes(r, Blocker) != "short" || !r.CanOverride || !strings.Contains(r.Problems[0], "about 100 g left") || !strings.Contains(r.Problems[0], "only guesses") {
		t.Fatalf("%+v", r)
	}
	info, p = file("C12", 0.4, 256, pla(90, "#101010"))
	if r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{1}}, p1s(), 0); codes(r, Warning) != "tight" {
		t.Fatalf("%+v", r.Issues)
	}
	info, p = file("C12", 0.4, 256, threemf.Filament{ID: 1, Type: "PETG", Color: "#ff0000", UsedG: 40})
	if r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{2}}, p1s(), 0); codes(r, Tip) != "unknown,time" {
		t.Fatalf("unknown remain: %+v", r.Issues)
	}
	info, p = file("C12", 0.4, 256, pla(40, "#ffffff"))
	r = CheckFile(info, p, Request{UseAMS: false}, p1s(), 0)
	if codes(r, Tip) != "spool,time" || len(r.Problems) != 0 {
		t.Fatalf("external spool: %+v", r.Issues)
	}
}

func TestSlotsTypesAndColors(t *testing.T) {
	info, p := file("C12", 0.4, 256, pla(20, "#ffffff"))
	r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{3}}, p1s(), 0)
	if codes(r, Blocker) != "empty" || r.CanOverride || !strings.Contains(r.Problems[0], "Load PLA in slot 4") {
		t.Fatalf("%+v", r)
	}
	r = CheckFile(info, p, Request{UseAMS: true, AMS: []int{2}}, p1s(), 0)
	if codes(r, Warning) != "type" || !strings.Contains(r.Warnings[0], "Load PLA in slot 3") {
		t.Fatalf("%+v", r)
	}
	r = CheckFile(info, p, Request{UseAMS: true, AMS: []int{1}}, p1s(), 0) // white wanted, black loaded
	if codes(r, Warning) != "color" || !strings.Contains(r.Warnings[0], "white in the file") || !strings.Contains(r.Warnings[0], "slot 2 holds black") {
		t.Fatalf("%+v", r.Warnings)
	}
	two := &threemf.Info{Plates: []threemf.Plate{{Index: 1, HasGcode: true, Filaments: []threemf.Filament{pla(10, "#ffffff"), pla(10, "#ffffff")}}}}
	r = CheckFile(two, &two.Plates[0], Request{UseAMS: true, AMS: []int{0, 0}}, p1s(), 0)
	if codes(r, Warning) != "twice" {
		t.Fatalf("%+v", r.Issues)
	}
}

func TestPlasticsThisPrinterHandlesBadly(t *testing.T) {
	abs := threemf.Filament{ID: 1, Type: "ABS", Color: "#ffffff", UsedG: 20}
	st := p1s()
	st.Trays[0].Type = "ABS"
	info, p := file("C12", 0.4, 256, abs)
	r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, st, 0)
	if codes(r, Warning) != "enclosure" || !strings.Contains(r.Warnings[0], "no heated chamber") {
		t.Fatalf("P1S: %+v", r.Issues)
	}
	st.Model = "P1P"
	r = CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, st, 0)
	if codes(r, Warning) != "enclosure" || !strings.Contains(r.Warnings[0], "open") {
		t.Fatalf("P1P: %+v", r.Issues)
	}
	st.Model = "X1C" // a heated chamber: fine
	if r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, st, 0); strings.Contains(codes(r, Warning), "enclosure") {
		t.Fatal("X1C warned about ABS")
	}
	tpu := threemf.Filament{ID: 1, Type: "TPU", Color: "#ffffff", UsedG: 20}
	st = p1s()
	st.Trays[0].Type = "TPU"
	info, p = file("C12", 0.4, 256, tpu)
	if r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, st, 0); codes(r, Warning) != "tpu" {
		t.Fatalf("%+v", r.Issues)
	}
	if r := CheckFile(info, p, Request{UseAMS: false}, st, 0); strings.Contains(codes(r, Warning), "tpu") || !strings.Contains(codes(r, Tip), "tpu") {
		t.Fatalf("%+v", r.Issues)
	}
}

func TestTipsOnlyWhenTheFileSaysSo(t *testing.T) {
	info, p := file("C12", 0.4, 256, pla(30, "#ffffff"))
	info.Project.Support, info.Project.Brim = true, true
	r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, p1s(), 150<<20)
	if got := codes(r, Tip); got != "support,brim,time,big" {
		t.Fatalf("tips: %s", got)
	}
}

func TestEverySentenceFitsTheTab5(t *testing.T) {
	var all []Result
	info, p := file("N1", 0.6, 350, pla(900, "#ffffff"), threemf.Filament{ID: 2, Type: "ABS", Color: "#ff0000", UsedG: 500})
	st := p1s()
	st.Trays[1].Type = "TPU"
	all = append(all, CheckFile(info, p, Request{UseAMS: true, AMS: []int{0, 1}}, st, 0), CheckFile(info, p, Request{UseAMS: true, AMS: []int{3, 3}}, st, 0))
	for _, r := range all {
		for _, i := range r.Issues {
			if len(i.Line()) > 140 || i.Text == "" {
				t.Errorf("%s: %d characters: %q", i.Code, len(i.Line()), i.Line())
			}
		}
	}
}

func TestHardStopsCannotBeOverridden(t *testing.T) {
	info, p := file("N1", 0.4, 180, pla(30, "#ffffff"))
	st := p1s()
	st.Online = false
	r := CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, st, 0)
	if codes(r, Blocker) != "offline,model" || r.CanOverride {
		t.Fatalf("%+v", r)
	}
	r = CheckFile(info, p, Request{UseAMS: true, AMS: []int{0}}, p1s(), 0)
	if !r.CanOverride {
		t.Fatalf("a wrong model alone should be an owner's call: %+v", r)
	}
}
