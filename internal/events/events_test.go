package events

import (
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

func st(phase string) bambu.State {
	return bambu.State{Online: true, Phase: phase, Job: "Benchy", Layers: 100}
}

func types(es []Event) []Type {
	var t []Type
	for _, e := range es {
		t = append(t, e.Type)
	}
	return t
}

func eq(a, b []Type) bool {
	if len(a) != len(b) {
		return false
	}
	for i := range a {
		if a[i] != b[i] {
			return false
		}
	}
	return true
}

func TestPrintLifecycle(t *testing.T) {
	d := New()
	steps := []struct {
		s    bambu.State
		want []Type
	}{
		{st("idle"), nil},
		{st("prepare"), []Type{Started}},
		{st("printing"), nil},
		{st("paused"), nil},
		{st("printing"), nil},
		{st("done"), []Type{Done}},
		{st("idle"), nil},
		{st("printing"), []Type{Started}},
		{st("failed"), []Type{Failed}},
		{st("printing"), []Type{Started}},
		{st("idle"), []Type{Stopped}},
	}
	for i, c := range steps {
		if got := types(d.Observe(c.s)); !eq(got, c.want) {
			t.Fatalf("step %d (%s): got %v want %v", i, c.s.Phase, got, c.want)
		}
	}
}

func TestRunoutAndLowFilamentOncePerPrint(t *testing.T) {
	d := New()
	d.Observe(st("idle"))
	d.Observe(st("printing"))
	low := st("printing")
	low.Trays = []bambu.Tray{{Active: true, Remain: 8}}
	if got := types(d.Observe(low)); !eq(got, []Type{LowFil}) {
		t.Fatalf("low: %v", got)
	}
	if got := d.Observe(low); len(got) != 0 {
		t.Fatalf("low repeated: %v", got)
	}
	run := st("paused")
	run.Error = "Printer error 0300"
	if got := types(d.Observe(run)); !eq(got, []Type{Runout}) {
		t.Fatalf("runout: %v", got)
	}
	if got := d.Observe(run); len(got) != 0 {
		t.Fatalf("runout repeated: %v", got)
	}
}

func TestOfflineOnlineAndRestartMidPrint(t *testing.T) {
	d := New()
	if got := d.Observe(st("printing")); len(got) != 1 || got[0].Type != Started || !got[0].Resumed {
		t.Fatalf("restart mid print: %v", got)
	}
	off := st("offline")
	off.Online = false
	if got := types(d.Observe(off)); !eq(got, []Type{Offline}) {
		t.Fatalf("offline: %v", got)
	}
	if got := types(d.Observe(st("printing"))); !eq(got, []Type{Online}) {
		t.Fatalf("online: %v", got)
	}
}

func TestMilestonesAndCooling(t *testing.T) {
	d := New()
	d.Observe(st("idle"))
	d.Observe(st("printing"))
	p := st("printing")
	p.Layer = 1
	if got := d.Observe(p); len(got) != 0 {
		t.Fatalf("layer 1: %v", got)
	}
	p.Layer = 2
	if got := types(d.Observe(p)); !eq(got, []Type{FirstLayer}) {
		t.Fatalf("first layer: %v", got)
	}
	if got := d.Observe(p); len(got) != 0 {
		t.Fatalf("first layer repeated: %v", got)
	}
	p.Percent = 96
	if got := types(d.Observe(p)); !eq(got, []Type{Nearly}) {
		t.Fatalf("nearly: %v", got)
	}
	if got := d.Observe(p); len(got) != 0 {
		t.Fatalf("nearly repeated: %v", got)
	}
	done := st("done")
	done.Bed.Now = 60
	if got := types(d.Observe(done)); !eq(got, []Type{Done}) {
		t.Fatalf("done: %v", got)
	}
	done.Bed.Now = 40
	if got := d.Observe(done); len(got) != 0 {
		t.Fatalf("too warm to remove: %v", got)
	}
	done.Bed.Now = 34
	if got := types(d.Observe(done)); !eq(got, []Type{Cooled}) {
		t.Fatalf("cooled: %v", got)
	}
	done.Bed.Now = 30
	if got := d.Observe(done); len(got) != 0 {
		t.Fatalf("cooled repeated: %v", got)
	}
}

func TestNearlyByMinutesNeedsHalfDone(t *testing.T) {
	d := New()
	d.Observe(st("idle"))
	d.Observe(st("printing"))
	p := st("printing")
	p.Percent, p.Minutes = 20, 4 // a very short print: not "nearly" at 20 percent
	if got := d.Observe(p); len(got) != 0 {
		t.Fatalf("%v", got)
	}
	p.Percent = 60
	if got := types(d.Observe(p)); !eq(got, []Type{Nearly}) {
		t.Fatalf("%v", got)
	}
}

func TestOnlyARunoutSaysFilamentRanOut(t *testing.T) {
	if !RanOut("The AMS filament has run out. Please load new filament.") {
		t.Fatal("a runout message was not seen")
	}
	if RanOut("The nozzle is clogged with filament.") {
		t.Fatal("a clog is not a runout")
	}
}
