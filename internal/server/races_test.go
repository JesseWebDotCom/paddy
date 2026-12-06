package server

import (
	"encoding/json"
	"net/http/httptest"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/audit"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/printjob"
	"github.com/JesseWebDotCom/paddy/internal/queue"
)

// The printer's goroutine reports events and ticks while screens read and dismiss the "is the plate clear?" question.
// Run with -race: these fields have one lock.
func TestPrintEventsAndQueueRoutesDoNotRace(t *testing.T) {
	e := newEnv(t)
	e.s.jobs.Queue.Add(printjob.Request{Name: "a.gcode.3mf", Plate: 1}, "test")
	st := e.st.Snapshot()
	var wg sync.WaitGroup
	stop := make(chan struct{})
	run := func(f func()) {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for {
				select {
				case <-stop:
					return
				default:
					f()
				}
			}
		}()
	}
	run(func() {
		e.s.PrintEvent(events.Event{Type: events.Started, Job: "a"}, st)
		e.s.PrintEvent(events.Event{Type: events.Done, Job: "a"}, st)
	})
	run(func() { e.s.PrintTick(st) })
	run(func() { e.h.ServeHTTP(httptest.NewRecorder(), httptest.NewRequest("GET", "/api/queue", nil)) })
	run(func() {
		r := httptest.NewRequest("POST", "/api/queue/dismiss", strings.NewReader("{}"))
		e.h.ServeHTTP(httptest.NewRecorder(), r)
	})
	time.Sleep(150 * time.Millisecond)
	close(stop)
	wg.Wait()
}

// The activity log says when a print is scheduled in the zone chosen in Settings, not in the zone of the machine the server runs on.
func TestScheduledTimeInTheLogUsesTheChosenZone(t *testing.T) {
	e := newEnv(t)
	cfg := e.s.jobs.Settings.Get()
	cfg.Zone = "Pacific/Kiritimati" // UTC+14, which no machine zone is likely to equal
	if err := e.s.jobs.Settings.Set(cfg); err != nil {
		t.Fatal(err)
	}
	lg, _ := audit.Open(t.TempDir())
	e.s.Audit = lg
	e.upload(t, "a.gcode.3mf", sliced3mf())
	_, body := e.post("/api/queue/add", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`)
	var it queue.Item
	json.Unmarshal([]byte(body), &it)
	start := time.Now().Add(3 * time.Hour).Unix()
	if code, _ := e.post("/api/queue/schedule", `{"id":"`+it.ID+`","startAt":`+itoa(start)+`,"plateClear":true}`); code != 200 {
		t.Fatalf("schedule: %d", code)
	}
	loc, _ := time.LoadLocation("Pacific/Kiritimati")
	want := time.Unix(start, 0).In(loc).Format("Mon 3:04 PM")
	got := lg.Recent(1)
	if len(got) != 1 || !strings.Contains(got[0].What, want) {
		t.Fatalf("log %+v, want the time %q", got, want)
	}
}
