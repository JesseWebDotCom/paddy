package server

import (
	"errors"
	"net/http/httptest"
	"strconv"
	"sync"
	"sync/atomic"
	"testing"
	"time"
)

// A file the printer could not be asked about (it was offline for a moment) must not stay "none" for six hours, and several screens
// asking at once must cost one trip to the printer.
func TestPrintInfoMissIsRetriedSoonAndAskedOnce(t *testing.T) {
	e := newEnv(t)
	var calls atomic.Int32
	e.s.jobs.OpenFiles = func() (PrinterFiles, error) {
		calls.Add(1)
		time.Sleep(30 * time.Millisecond)
		return nil, errors.New("offline")
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","subtask_name":"FlightTest","gcode_file":"FlightTest.gcode.3mf"}}`))
	get := func() {
		e.h.ServeHTTP(httptest.NewRecorder(), httptest.NewRequest("GET", "/api/print/info", nil))
	}
	var wg sync.WaitGroup
	for i := 0; i < 6; i++ {
		wg.Add(1)
		go func() { defer wg.Done(); get() }()
	}
	wg.Wait()
	if n := calls.Load(); n != 1 {
		t.Fatalf("six screens at once asked the printer %d times, want 1", n)
	}
	get()
	if n := calls.Load(); n != 1 {
		t.Fatalf("a repeat within a minute asked again (%d)", n)
	}
	// a minute and a bit later the miss is tried again
	piMu.Lock()
	for k, v := range piCache {
		v.at = time.Now().Add(-2 * time.Minute)
		piCache[k] = v
	}
	piMu.Unlock()
	get()
	if n := calls.Load(); n != 2 {
		t.Fatalf("a miss older than a minute was not retried (%d)", n)
	}
}

func TestPrintInfoCacheIsTrimmed(t *testing.T) {
	for i := 0; i < 300; i++ {
		piPut("job"+strconv.Itoa(i), printInfoOut{Source: "library"})
	}
	piMu.Lock()
	n := len(piCache)
	piMu.Unlock()
	if n > piMax {
		t.Fatalf("%d entries kept, limit %d", n, piMax)
	}
}
