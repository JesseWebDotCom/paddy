package server

import (
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

func TestLightOff(t *testing.T) {
	var l lightOff
	t0 := time.Date(2026, 12, 6, 10, 0, 0, 0, time.UTC)
	min := func(n int) time.Time { return t0.Add(time.Duration(n) * time.Minute) }
	idleLit := bambu.State{Online: true, Phase: "idle", Light: true}
	d := 5 * time.Minute
	if l.step(t0, idleLit, true, d) {
		t.Fatal("not at once")
	}
	if l.step(min(4), idleLit, true, d) {
		t.Fatal("not before the delay")
	}
	if !l.step(min(5), idleLit, true, d) {
		t.Fatal("after the delay")
	}
	if l.step(min(6), idleLit, true, d) {
		t.Fatal("it waits another delay before asking again")
	}
	// a person turns it on while idle: they get the whole delay again
	dark := bambu.State{Online: true, Phase: "idle", Light: false}
	l.step(min(7), dark, true, d)
	l.step(min(20), idleLit, true, d)
	if l.step(min(24), idleLit, true, d) {
		t.Fatal("a manual turn-on is not fought for the delay")
	}
	if !l.step(min(25), idleLit, true, d) {
		t.Fatal("then it goes off")
	}
	// printing: never
	pr := bambu.State{Online: true, Phase: "printing", Light: true}
	if l.step(min(60), pr, true, d) || l.step(min(90), pr, true, d) {
		t.Fatal("never during a print")
	}
	if l.step(min(91), idleLit, true, d) {
		t.Fatal("the delay starts when the print ends")
	}
	if !l.step(min(96), idleLit, true, d) {
		t.Fatal("five minutes after the print ended")
	}
	// turned off in settings
	if l.step(min(200), idleLit, false, d) {
		t.Fatal("setting off")
	}
}
