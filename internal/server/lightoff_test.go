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

func TestLightOffRulesWithAFakeClock(t *testing.T) {
	t0 := time.Date(2026, 12, 7, 10, 0, 0, 0, time.UTC)
	at := func(m float64) time.Time { return t0.Add(time.Duration(m * float64(time.Minute))) }
	idle := bambu.State{Online: true, Phase: "idle", Light: true}
	d := 10 * time.Minute
	var l lightOff
	l.stepHeld(t0, idle, true, d, false, false)
	if l.stepHeld(at(9), idle, true, d, false, false) || !l.stepHeld(at(10), idle, true, d, false, false) {
		t.Fatal("a delay of 10 minutes (the new options are 1, 5, 10, 15, 30 and Never)")
	}
	// no motion means no heater target either: a heating printer is not idle
	var h lightOff
	heating := bambu.State{Online: true, Phase: "idle", Light: true, Nozzle: bambu.Temp{Now: 120, Target: 220}}
	h.stepHeld(t0, heating, true, d, false, false)
	if h.stepHeld(at(30), heating, true, d, false, false) {
		t.Fatal("never while a heater has a target")
	}
	// someone looking at the camera: not turned off, and the whole delay starts again when they leave
	var w lightOff
	w.stepHeld(t0, idle, true, d, false, false)
	if w.stepHeld(at(12), idle, true, d, true, false) {
		t.Fatal("not while someone is looking")
	}
	if w.stepHeld(at(21), idle, true, d, false, false) {
		t.Fatal("the delay starts again after they leave")
	}
	if !w.stepHeld(at(22.5), idle, true, d, false, false) {
		t.Fatal("then it goes off")
	}
	// AI Watch still owes its final look after the print: wait for it
	done := bambu.State{Online: true, Phase: "done", Light: true}
	var f lightOff
	f.stepHeld(t0, done, true, d, false, false)
	if f.stepHeld(at(11), done, true, d, false, true) {
		t.Fatal("not while the last look is pending")
	}
	if !f.stepHeld(at(11.5), done, true, d, false, false) {
		t.Fatal("once the look is done it goes off")
	}
	// the countdown line
	var c lightOff
	c.stepHeld(t0, idle, true, d, false, false)
	if got := c.left(at(6), idle, true, d); got != 4*time.Minute {
		t.Fatalf("Light off in 4 min: %v", got)
	}
	if c.left(at(6), bambu.State{Online: true, Phase: "printing", Light: true}, true, d) != 0 || c.left(at(6), idle, false, d) != 0 {
		t.Fatal("no countdown while printing or when the setting is Never")
	}
	dark := bambu.State{Online: true, Phase: "idle", Light: false}
	if c.left(at(6), dark, true, d) != 0 {
		t.Fatal("no countdown with the light off")
	}
	// a person turns the light on while idle: the full delay again
	var p lightOff
	p.stepHeld(t0, dark, true, d, false, false)
	p.stepHeld(at(30), idle, true, d, false, false)
	if p.stepHeld(at(39), idle, true, d, false, false) || !p.stepHeld(at(40), idle, true, d, false, false) {
		t.Fatal("a manual turn-on gets the full delay")
	}
}
