package server

import (
	"net/http/httptest"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/printjob"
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
