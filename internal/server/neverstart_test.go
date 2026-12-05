package server

import (
	"strings"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
)

func sawProjectFile(e *env) bool {
	for _, b := range e.p.got {
		if strings.Contains(string(b), "project_file") {
			return true
		}
	}
	return false
}

// Paddy never starts a print on its own. A finished print with files waiting in the queue only raises the question
// "is the plate clear?"; nothing reaches the printer until a person answers it.
func TestAFinishedPrintNeverStartsTheNextOne(t *testing.T) {
	e := newEnv(t)
	e.upload(t, "a.gcode.3mf", sliced3mf())
	e.post("/api/queue/add", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`)
	for _, ev := range []events.Type{events.Done, events.Failed, events.Stopped, events.Runout, events.Cooled, events.Online} {
		e.s.PrintEvent(events.Event{Type: ev}, bambu.State{})
	}
	e.s.schedulerTick(time.Now().Add(48 * time.Hour)) // a very late scheduler tick with nothing scheduled
	if sawProjectFile(e) || len(e.ff.stored) > 0 {
		t.Fatalf("a print was started without a person: %d commands, %d files", len(e.p.got), len(e.ff.stored))
	}
	// The question is waiting, and "not yet" clears it without starting anything.
	if !e.s.jobs.awaitingClear {
		t.Fatal("the plate-clear question was not raised")
	}
	e.post("/api/queue/dismiss", `{}`)
	if sawProjectFile(e) {
		t.Fatal("dismissing the question started a print")
	}
}

// A queued print that was never scheduled is not started by the scheduler, however late it is. A scheduled one
// whose time passed while the printer was busy is dropped, not started later.
func TestSchedulerOnlyStartsWhatAPersonScheduledWithAClearPlate(t *testing.T) {
	e := newEnv(t)
	e.upload(t, "a.gcode.3mf", sliced3mf())
	_, out := e.post("/api/queue/add", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`)
	e.s.schedulerTick(time.Now().Add(time.Hour))
	if sawProjectFile(e) {
		t.Fatal("an unscheduled queue item was started")
	}
	_ = out
	// The printer is busy: even a scheduled, plate-confirmed item waits, and is dropped when it is too late.
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING"}}`))
	soon := time.Now().Add(2 * time.Minute).Unix()
	var id string
	for _, it := range e.s.jobs.Queue.List() {
		id = it.ID
	}
	if err := e.s.jobs.Queue.Schedule(id, soon, true, time.Now()); err != nil {
		t.Fatal(err)
	}
	e.s.schedulerTick(time.Now().Add(3 * time.Minute))
	if sawProjectFile(e) {
		t.Fatal("a print was started while the printer was busy")
	}
	e.s.schedulerTick(time.Now().Add(2 * time.Hour))
	if len(e.s.jobs.Queue.List()) != 0 {
		t.Fatal("a missed scheduled print was kept instead of dropped")
	}
	if sawProjectFile(e) {
		t.Fatal("a missed scheduled print was started late")
	}
}
