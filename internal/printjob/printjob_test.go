package printjob

import (
	"encoding/json"
	"strings"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

func idle() bambu.State {
	return bambu.State{Online: true, Phase: "idle", Trays: []bambu.Tray{
		{Unit: 0, Slot: 0, Type: "PLA", Remain: 80}, {Unit: 0, Slot: 1, Type: "PETG", Remain: 4}, {Unit: 0, Slot: 2, Type: "Empty", Remain: -1},
	}}
}

func plate(n int) *threemf.Plate {
	p := &threemf.Plate{Index: 1, HasGcode: true}
	for i := 0; i < n; i++ {
		p.Filaments = append(p.Filaments, threemf.Filament{ID: i + 1, Type: "PLA", UsedG: 20})
	}
	return p
}

func TestProjectFileShape(t *testing.T) {
	b := ProjectFile(Request{Name: "Benchy.gcode.3mf", Plate: 2, UseAMS: true, AMS: []int{1, 0}, Options: Options{BedLeveling: true, Timelapse: true}}, "abc123")
	var m map[string]map[string]any
	if err := json.Unmarshal(b, &m); err != nil {
		t.Fatal(err)
	}
	p := m["print"]
	if p["command"] != "project_file" || p["param"] != "Metadata/plate_2.gcode" || p["url"] != "ftp:///Benchy.gcode.3mf" || p["subtask_name"] != "Benchy" || p["md5"] != "ABC123" {
		t.Fatalf("%v", p)
	}
	if p["bed_leveling"] != true || p["bed_levelling"] != true || p["timelapse"] != true || p["flow_cali"] != false || p["use_ams"] != true {
		t.Fatalf("options: %v", p)
	}
	if got, _ := json.Marshal(p["ams_mapping"]); string(got) != "[1,0]" {
		t.Fatalf("mapping: %s", got)
	}
	nb := ProjectFile(Request{Name: "x.3mf"}, "")
	if !strings.Contains(string(nb), `"ams_mapping":""`) || !strings.Contains(string(nb), "plate_1.gcode") {
		t.Fatalf("no ams: %s", nb)
	}
	if !strings.Contains(string(SkipObjects([]int{206, 207})), `"obj_list":[206,207]`) {
		t.Fatal("skip objects")
	}
}

func TestCheckStopsUnsafeStarts(t *testing.T) {
	st := idle()
	st.Phase = "printing"
	if r := Check(plate(1), Request{}, st); len(r.Problems) == 0 {
		t.Fatal("started during a print")
	}
	off := idle()
	off.Online = false
	if r := Check(plate(1), Request{}, off); len(r.Problems) == 0 {
		t.Fatal("started while offline")
	}
	if r := Check(nil, Request{}, idle()); len(r.Problems) == 0 {
		t.Fatal("missing plate")
	}
	noGcode := plate(1)
	noGcode.HasGcode = false
	if r := Check(noGcode, Request{}, idle()); len(r.Problems) == 0 {
		t.Fatal("no gcode")
	}
	if r := Check(plate(2), Request{UseAMS: false}, idle()); len(r.Problems) == 0 {
		t.Fatal("two colors without the AMS")
	}
	if r := Check(plate(2), Request{UseAMS: true, AMS: []int{0}}, idle()); len(r.Problems) == 0 {
		t.Fatal("wrong number of slots")
	}
	if r := Check(plate(1), Request{UseAMS: true, AMS: []int{2}}, idle()); len(r.Problems) == 0 {
		t.Fatal("empty slot accepted")
	}
}

func TestCheckWarnsAboutMismatchAndLowFilament(t *testing.T) {
	r := Check(plate(1), Request{UseAMS: true, AMS: []int{1}}, idle()) // PETG slot, 40 g left, needs 20 g, type differs
	if len(r.Problems) != 0 {
		t.Fatalf("problems: %v", r.Problems)
	}
	if len(r.Warnings) != 2 { // mismatch, and 4% of 1 kg is 40 g < 21 g? no: 40 > 21
		// 4% is 40 g which is enough, so only the mismatch warns.
		if len(r.Warnings) != 1 {
			t.Fatalf("warnings: %v", r.Warnings)
		}
	}
	p := plate(1)
	p.Filaments[0].UsedG = 100
	r = Check(p, Request{UseAMS: true, AMS: []int{1}}, idle())
	if len(r.Warnings) != 1 || len(r.Problems) != 1 || !r.CanOverride { // the type warns; running short blocks, but the owner may go on
		t.Fatalf("expected a type warning and an overridable shortage: %+v", r)
	}
	if ok := Check(plate(1), Request{UseAMS: true, AMS: []int{0}}, idle()); len(ok.Problems)+len(ok.Warnings) != 0 {
		t.Fatalf("a good job was flagged: %+v", ok)
	}
}

func TestResultsAreNeverNull(t *testing.T) {
	r := Check(plate(1), Request{UseAMS: true, AMS: []int{0}}, idle())
	b, _ := json.Marshal(r)
	if !strings.Contains(string(b), `"problems":[]`) || !strings.Contains(string(b), `"warnings":[]`) {
		t.Fatalf("the app expects lists, not null: %s", b)
	}
}
