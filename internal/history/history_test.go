package history

import (
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
)

func at(h float64) time.Time {
	return time.Unix(1_000_000, 0).Add(time.Duration(h * float64(time.Hour)))
}

func run(s *Store, name string, start, end float64, res events.Type) {
	s.Handle(events.Event{Type: events.Started, Job: name, At: at(start)})
	s.Handle(events.Event{Type: res, Job: name, At: at(end)})
}

func TestRecordsPrintsAndTotals(t *testing.T) {
	s, _ := Open(t.TempDir())
	run(s, "Benchy", 0, 2, events.Done)
	run(s, "Vase", 3, 4, events.Failed)
	run(s, "Clip", 5, 5.5, events.Stopped)
	v := s.View()
	if len(v.Prints) != 3 || v.Prints[0].Name != "Clip" {
		t.Fatalf("order: %+v", v.Prints)
	}
	if v.Totals.Prints != 3 || v.Totals.Done != 1 || v.Totals.Failed != 2 || v.Totals.SuccessPct != 33 {
		t.Fatalf("totals: %+v", v.Totals)
	}
	if v.Totals.Hours < 3.49 || v.Totals.Hours > 3.51 {
		t.Fatalf("hours: %v", v.Totals.Hours)
	}
}

func TestEndWithoutStartIsIgnored(t *testing.T) {
	s, _ := Open(t.TempDir())
	s.Handle(events.Event{Type: events.Done, Job: "x", At: at(1)})
	if len(s.View().Prints) != 0 {
		t.Fatal("recorded a print that never started")
	}
}

func TestSurvivesRestart(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	run(s, "Benchy", 0, 2, events.Done)
	s.MarkDone("plate")
	s2, _ := Open(dir)
	v := s2.View()
	if v.Totals.Prints != 1 {
		t.Fatalf("history lost: %+v", v.Totals)
	}
	for _, m := range v.Maintenance {
		if m.ID == "plate" && m.SinceHours > 0.01 {
			t.Fatalf("maintenance reset lost: %+v", m)
		}
	}
}

func TestMaintenanceDueAndReset(t *testing.T) {
	s, _ := Open(t.TempDir())
	run(s, "Long", 0, 25, events.Done) // 25 hours: plate (20 h) is due
	var plate Maint
	for _, m := range s.View().Maintenance {
		if m.ID == "plate" {
			plate = m
		}
	}
	if !plate.Due {
		t.Fatalf("plate should be due: %+v", plate)
	}
	if s.View().Maintenance[0].ID != "plate" {
		t.Fatal("the most overdue task should be first")
	}
	if !s.MarkDone("plate") || s.MarkDone("nope") {
		t.Fatal("MarkDone known/unknown")
	}
	for _, m := range s.View().Maintenance {
		if m.ID == "plate" && m.Due {
			t.Fatal("plate still due after reset")
		}
	}
}

func printWithEstimate(s *Store, start, estHours, actualHours float64) {
	s.Now = func() time.Time { return at(start) }
	s.Handle(events.Event{Type: events.Started, Job: "x", At: at(start)})
	s.Now = func() time.Time { return at(start) }
	s.Tick(bambu.State{Percent: 5, Minutes: int(estHours * 60)})
	s.Handle(events.Event{Type: events.Done, Job: "x", At: at(start + actualHours)})
}

func TestLearnsHowLongPrintsReallyTake(t *testing.T) {
	s, _ := Open(t.TempDir())
	if r := s.View().Ratio; r != 1 {
		t.Fatalf("no prints yet: %v", r)
	}
	printWithEstimate(s, 0, 2, 2.4)
	printWithEstimate(s, 10, 2, 2.2)
	if v := s.View(); v.Ratio != 1 || v.Samples != 2 {
		t.Fatalf("two prints are too few to trust: %+v", v)
	}
	printWithEstimate(s, 20, 2, 2.6)
	v := s.View()
	if v.Samples != 3 || v.Ratio < 1.15 || v.Ratio > 1.25 {
		t.Fatalf("median of 1.2, 1.1, 1.3 should be about 1.2: %+v", v)
	}
}

func TestFailedPrintsDoNotTeachEstimates(t *testing.T) {
	s, _ := Open(t.TempDir())
	for i := 0; i < 4; i++ {
		s.Now = func() time.Time { return at(float64(i * 10)) }
		s.Handle(events.Event{Type: events.Started, Job: "x", At: at(float64(i * 10))})
		s.Tick(bambu.State{Percent: 5, Minutes: 120})
		s.Handle(events.Event{Type: events.Failed, Job: "x", At: at(float64(i*10) + 0.3)})
	}
	if v := s.View(); v.Samples != 0 || v.Ratio != 1 {
		t.Fatalf("%+v", v)
	}
}
