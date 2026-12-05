package printjob

import (
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

// Check decides whether a print may start. Odd requests must produce a problem or a plain answer, never a panic, and
// a busy or offline printer must never be told it is fine.
func TestCheckOddRequests(t *testing.T) {
	plate := &threemf.Plate{Index: 1, HasGcode: true, Filaments: []threemf.Filament{{ID: 1, Type: "PLA", UsedG: 20}, {ID: 2, Type: "PETG", UsedG: 1e9}}}
	idle := bambu.State{Online: true, Phase: "idle", Trays: []bambu.Tray{{Unit: 0, Slot: 0, Type: "PLA", Remain: 50}, {Unit: 3, Slot: 3, Type: "", Remain: -1}}}
	reqs := []Request{
		{}, {UseAMS: true}, {UseAMS: true, AMS: []int{-1, 99999}}, {UseAMS: true, AMS: []int{0}}, {UseAMS: true, AMS: []int{0, 15}},
		{UseAMS: false}, {Plate: -5}, {Plate: 1 << 30, UseAMS: true, AMS: make([]int, 500)},
	}
	for i, r := range reqs {
		for _, p := range []*threemf.Plate{plate, nil, {}} {
			res := Check(p, r, idle)
			if res.Problems == nil || res.Warnings == nil {
				t.Errorf("case %d: nil lists", i)
			}
		}
	}
	for _, ph := range []string{"printing", "prepare", "paused"} {
		st := idle
		st.Phase = ph
		if len(Check(plate, Request{UseAMS: true, AMS: []int{0, 0}}, st).Problems) == 0 {
			t.Errorf("a %s printer was told it can start", ph)
		}
	}
	off := idle
	off.Online = false
	if len(Check(plate, Request{}, off).Problems) == 0 {
		t.Error("an offline printer was told it can start")
	}
}

func FuzzProjectFile(f *testing.F) {
	f.Add("Benchy.gcode.3mf", 1, true, 0)
	f.Add("../../etc/passwd\x00", -1, false, -9)
	f.Fuzz(func(t *testing.T, name string, plate int, ams bool, slot int) {
		r := Request{Name: name, Plate: plate, UseAMS: ams, AMS: []int{slot}}
		ProjectFile(r, "d41d8cd98f00b204e9800998ecf8427e")
		SubtaskName(name)
		SkipObjects([]int{slot, plate})
		Check(&threemf.Plate{HasGcode: true}, r, bambu.State{Online: true, Phase: "idle"})
	})
}
