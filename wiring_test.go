package main

import (
	"github.com/JesseWebDotCom/paddy/internal/spools"
	"sync"
	"testing"
	"testing/fstest"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/history"
	"github.com/JesseWebDotCom/paddy/internal/notify"
	"github.com/JesseWebDotCom/paddy/internal/people"
	"github.com/JesseWebDotCom/paddy/internal/server"
)

// The printer connection starts before the server and the Home Assistant bridge exist, and reports changes from its own goroutine
// while main is still setting those up. Run with -race: publishing them must not be a data race, and a report that arrives
// before they exist must be handled (skipped), not crash.
func TestChangedIsSafeWhileTheServerIsStillBeingBuilt(t *testing.T) {
	dir := t.TempDir()
	hist, err := history.Open(dir)
	if err != nil {
		t.Fatal(err)
	}
	pp, _ := people.Open(dir, "")
	store := bambu.NewStore("P1S")
	var lk links
	changed := makeChanged(&lk, spools.Open(t.TempDir()), store, events.New(), hist, notify.New("", "", "x"), pp)

	var wg sync.WaitGroup
	stop := make(chan struct{})
	wg.Add(1)
	go func() { // the printer connection
		defer wg.Done()
		for {
			select {
			case <-stop:
				return
			default:
				store.Apply([]byte(`{"print":{"gcode_state":"RUNNING","mc_percent":5}}`))
				changed()
			}
		}
	}()
	time.Sleep(20 * time.Millisecond)
	srv := server.New(store, nil, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	lk.publish(srv, nil) // main: everything is set up, now make it visible
	time.Sleep(20 * time.Millisecond)
	close(stop)
	wg.Wait()
	if lk.srv.Load() != srv {
		t.Fatal("the server was not published")
	}
}
