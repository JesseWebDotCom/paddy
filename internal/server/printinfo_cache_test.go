package server

import (
	"errors"
	"net/http/httptest"
	"strconv"
	"sync"
	"sync/atomic"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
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

func TestPickPlateAndTheTipSource(t *testing.T) {
	// a file that only has plate 3 (the structure of the live ABS job): the printer says no plate, or plate 1, and the file's own plate is still found
	info := &threemf.Info{Plates: []threemf.Plate{{Index: 3, Filaments: []threemf.Filament{{ID: 1, Type: "ABS", Color: "#161616", UsedG: 32.6}}}}}
	for _, want := range []int{0, 1, 3, 7} {
		p, ok := pickPlate(info, want)
		if !ok || p.Index != 3 || len(p.Filaments) != 1 || p.Filaments[0].Type != "ABS" {
			t.Fatalf("plate %d: %+v %v", want, p, ok)
		}
	}
	two := &threemf.Info{Plates: []threemf.Plate{{Index: 1}, {Index: 2}}}
	if p, _ := pickPlate(two, 2); p.Index != 2 {
		t.Fatal("the named plate wins")
	}
	if p, _ := pickPlate(two, 0); p.Index != 1 {
		t.Fatal("no plate named: the first")
	}
	if _, ok := pickPlate(&threemf.Info{}, 1); ok {
		t.Fatal("no plates, no pick")
	}
	// where the tip's material comes from
	fil := printInfoOut{Filaments: []printFil{{Type: "ABS"}}}
	if ty, from, _ := tipSource(fil, bambu.State{}); ty != "ABS" || from != "the job's filaments" {
		t.Fatalf("%q %q", ty, from)
	}
	spool := bambu.State{Trays: []bambu.Tray{{Type: "PLA", Active: true}}}
	if ty, from, _ := tipSource(printInfoOut{}, spool); ty != "PLA" || from != "the spool in use" {
		t.Fatalf("%q %q", ty, from)
	}
	hot := printInfoOut{JobNozzleC: 270, JobBedC: 90}
	if ty, from, _ := tipSource(hot, bambu.State{}); ty != "ABS" || from != "the job's temperatures" {
		t.Fatalf("an ABS-like job with no list and no active spool: %q %q", ty, from)
	}
	if ty, _, _ := tipSource(printInfoOut{JobNozzleC: 215, JobBedC: 60}, bambu.State{}); ty != "" {
		t.Fatalf("PLA-like temperatures give no door tip: %q", ty)
	}
	live := bambu.State{Phase: "printing", Nozzle: bambu.Temp{Target: 260}}
	if ty, from, _ := tipSource(printInfoOut{}, live); ty != "ABS" || from != "the nozzle's temperature" {
		t.Fatalf("%q %q", ty, from)
	}
	if ty, _, _ := tipSource(printInfoOut{}, bambu.State{Phase: "idle", Nozzle: bambu.Temp{Target: 260}}); ty != "" {
		t.Fatal("a nozzle target says nothing when nothing is printing")
	}
	// the spool in use comes before the job's list; a profile id names the family when the type is blank; the stricter material wins a disagreement
	both := bambu.State{Trays: []bambu.Tray{{Type: "PETG", Active: true}}}
	if ty, from, conf := tipSource(fil, both); ty != "ABS" || from != "the job's filaments" || conf != "medium" {
		t.Fatalf("the job says ABS, the spool PETG: the stricter wins: %q %q %q", ty, from, conf)
	}
	if ty, from, conf := tipSource(printInfoOut{Filaments: []printFil{{Type: "PLA"}}}, bambu.State{Trays: []bambu.Tray{{Type: "ABS", Active: true}}}); ty != "ABS" || from != "the spool in use" || conf != "high" {
		t.Fatalf("%q %q %q", ty, from, conf)
	}
	prof := bambu.State{Trays: []bambu.Tray{{Profile: "GFB01", Active: true}}}
	if ty, _, conf := tipSource(printInfoOut{}, prof); ty != "ASA" || conf != "medium" {
		t.Fatalf("GFB01 is ASA: %q %q", ty, conf)
	}
	ext := bambu.State{Ext: &bambu.Tray{Type: "PLA", Active: true}}
	if ty, from, _ := tipSource(printInfoOut{}, ext); ty != "PLA" || from != "the external spool" {
		t.Fatalf("%q %q", ty, from)
	}
	if ty, _, conf := tipSource(printInfoOut{}, bambu.State{Trays: []bambu.Tray{{TempMax: 270, Active: true}}}); ty != "ABS" || conf != "low" {
		t.Fatalf("a hot tag range with no type is ABS-class, low confidence: %q %q", ty, conf)
	}
}
