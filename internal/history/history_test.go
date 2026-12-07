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

func learnedOn(s *Store) { s.Learned = func() bool { return true } }

func TestDefaultIsThePrintersOwnEstimate(t *testing.T) {
	s, _ := Open(t.TempDir())
	for i := 0; i < 8; i++ {
		printWithEstimate(s, float64(i*10), 2, 3) // every print took 1.5 times its estimate
	}
	v := s.View()
	if v.Ratio != 1 || v.Learned || v.Samples != 8 {
		t.Fatalf("with the setting off the ratio is exactly 1: %+v", v)
	}
}

func TestLearnsHowLongPrintsReallyTake(t *testing.T) {
	s, _ := Open(t.TempDir())
	learnedOn(s)
	if r := s.View().Ratio; r != 1 {
		t.Fatalf("no prints yet: %v", r)
	}
	for i, act := range []float64{2.2, 2.4, 2.6, 2.2} {
		printWithEstimate(s, float64(i*10), 2, act)
	}
	if v := s.View(); v.Ratio != 1 || v.Samples != 4 {
		t.Fatalf("four prints are too few to trust (5 needed): %+v", v)
	}
	printWithEstimate(s, 50, 2, 2.4)
	v := s.View()
	if v.Samples != 5 || v.Ratio < 1.15 || v.Ratio > 1.25 || !v.Learned {
		t.Fatalf("median of 1.1, 1.2, 1.3, 1.1, 1.2 should be 1.2: %+v", v)
	}
}

func TestRatioIsClamped(t *testing.T) {
	s, _ := Open(t.TempDir())
	learnedOn(s)
	for i := 0; i < 5; i++ {
		printWithEstimate(s, float64(i*10), 2, 3.6) // 1.8 times
	}
	if v := s.View(); v.Ratio != 1.25 {
		t.Fatalf("clamped to 1.25: %+v", v)
	}
	s2, _ := Open(t.TempDir())
	learnedOn(s2)
	for i := 0; i < 5; i++ {
		printWithEstimate(s2, float64(i*10), 2, 1.1) // 0.55 times
	}
	if v := s2.View(); v.Ratio != 1 && v.Ratio != 0.85 {
		t.Fatalf("0.55 is a cut-off print, not a sample (1 with no samples), never below 0.85: %+v", v)
	}
}

func TestShortPrintsAndCutOffPrintsAreIgnored(t *testing.T) {
	s, _ := Open(t.TempDir())
	learnedOn(s)
	for i := 0; i < 8; i++ {
		printWithEstimate(s, float64(i*10), 0.25, 0.4) // 15 minute estimate: too short to learn from
	}
	if v := s.View(); v.Samples != 0 || v.Ratio != 1 {
		t.Fatalf("prints under 20 minutes are not samples: %+v", v)
	}
	// a print that "finished" after 11696 s of 42180 s was cut off
	s.list = append(s.list, Print{Name: "x", Result: "done", Est: 42180, Seconds: 11696})
	if v := s.View(); v.Samples != 0 {
		t.Fatalf("a cut-off print is not a sample: %+v", v)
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
	learnedOn(s)
	if v := s.View(); v.Samples != 0 || v.Ratio != 1 {
		t.Fatalf("%+v", v)
	}
}

func TestRecentUseCountsTheLastWeekAndMonth(t *testing.T) {
	s, _ := Open(t.TempDir())
	now := time.Date(2026, 12, 5, 12, 0, 0, 0, time.UTC)
	s.Now = func() time.Time { return now }
	add := func(daysAgo float64, secs int, result string) {
		end := now.Add(-time.Duration(daysAgo * 24 * float64(time.Hour)))
		s.list = append(s.list, Print{Name: "x", Start: end.Add(-time.Duration(secs) * time.Second), End: end, Seconds: secs, Result: result})
	}
	add(0.5, 3600, "done")
	add(6.9, 7200, "failed")
	add(7.1, 1800, "done") // just outside the week
	add(29, 3600, "done")
	add(31, 3600, "done") // outside the month
	add(-1, 3600, "done") // a clock that was wrong: ignored
	v := s.View()
	if v.Week.Prints != 2 || v.Week.Hours != 3 {
		t.Fatalf("week: %+v", v.Week)
	}
	if v.Month.Prints != 4 || v.Month.Hours != 4.5 {
		t.Fatalf("month: %+v", v.Month)
	}
	if v.Totals.Prints != 6 {
		t.Fatalf("totals still count everything: %+v", v.Totals)
	}
}
