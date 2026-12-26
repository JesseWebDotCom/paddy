// Package events turns a stream of printer states into things that happened:
// a print started, finished, failed, ran out of filament, and so on. History
// and alerts both listen to these, so they always agree.
package events

import (
	"regexp"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

type Type string

const (
	Started Type = "started"
	Done    Type = "done"
	Failed  Type = "failed"
	Stopped Type = "stopped" // went from printing or paused back to idle
	Runout  Type = "runout"  // paused with an error; Detail is the printer's own message
	LowFil  Type = "lowfil"
	Offline Type = "offline"
	Online  Type = "online"
	// Milestones during a print, and the plate cooling after it.
	FirstLayer Type = "firstlayer"
	Nearly     Type = "nearly"
	Cooled     Type = "cooled"
	// Watch is an alert from AI Watch: the camera picture (or an outside agent) says the print looks wrong. Detail says what.
	Watch Type = "watch"
	// Safety is an alert from the heat and mechanical watchdogs (internal/safety). Detail says what; Level is "error" or "warning".
	Safety Type = "safety"
)

// RanOut says whether the printer's own message about a pause is about filament running out.
func RanOut(detail string) bool { return runoutRe.MatchString(detail) }

var runoutRe = regexp.MustCompile(`(?i)run out|ran out|runs out|used up|no filament`)

type Event struct {
	Type    Type
	Job     string
	Layers  int
	Resumed bool   // Paddy started while a print was already running
	Detail  string // Watch: the status and the reason, in a sentence
	Level   string // Safety: error or warning
	At      time.Time
}

type Detector struct {
	mu                             sync.Mutex
	seen                           bool
	prev                           bambu.State // last state seen
	last                           bambu.State // last state seen while online
	lowSent                        bool
	firstSent, nearSent, awaitCool bool
	Now                            func() time.Time
}

func New() *Detector { return &Detector{Now: time.Now} }

// CoolBed is the bed temperature, in Celsius, below which a print is safe to remove.
const CoolBed = 35

func active(p string) bool { return p == "printing" || p == "prepare" || p == "paused" }

// Observe compares a new state with the last one and returns what changed.
func (d *Detector) Observe(s bambu.State) []Event {
	d.mu.Lock()
	defer d.mu.Unlock()
	now := d.Now()
	ev := func(t Type) Event { return Event{Type: t, Job: s.Job, Layers: s.Layers, At: now} }
	var out []Event
	if !d.seen {
		d.seen, d.prev = true, s
		if s.Online {
			d.last = s
		}
		if s.Online && active(s.Phase) {
			e := ev(Started)
			e.Resumed = true
			out = append(out, e)
		}
		return out
	}
	p := d.prev
	d.prev = s
	l := d.last // a blip offline must not look like a new print
	if s.Online {
		d.last = s
	}
	if p.Online && !s.Online {
		return append(out, ev(Offline))
	}
	if !p.Online && s.Online {
		out = append(out, ev(Online))
	}
	if !s.Online {
		return out
	}
	switch {
	case !active(l.Phase) && (s.Phase == "printing" || s.Phase == "prepare"):
		d.lowSent, d.firstSent, d.nearSent, d.awaitCool = false, false, false, false
		out = append(out, ev(Started))
	case active(l.Phase) && s.Phase == "done":
		d.awaitCool = true
		out = append(out, ev(Done))
	case active(l.Phase) && s.Phase == "failed":
		out = append(out, ev(Failed))
	case active(l.Phase) && s.Phase == "idle":
		out = append(out, ev(Stopped))
	}
	if s.Phase == "paused" && s.Error != "" && (l.Phase != "paused" || l.Error == "") {
		e := ev(Runout)
		e.Detail = s.Error
		if s.ErrorCode != "" {
			e.Detail += " (code " + s.ErrorCode + ")"
		}
		out = append(out, e)
	}
	if s.Phase == "printing" && !d.lowSent {
		for _, t := range s.Trays {
			if t.Active && t.Remain >= 0 && t.Remain <= 12 {
				d.lowSent = true
				out = append(out, ev(LowFil))
				break
			}
		}
	}
	if s.Phase == "printing" && !d.firstSent && s.Layer >= 2 {
		d.firstSent = true
		out = append(out, ev(FirstLayer))
	}
	if s.Phase == "printing" && !d.nearSent && (s.Percent >= 95 || (s.Percent >= 50 && s.Minutes > 0 && s.Minutes <= 5)) {
		d.nearSent = true
		out = append(out, ev(Nearly))
	}
	if d.awaitCool && (s.Phase == "done" || s.Phase == "idle") && s.Bed.Now > 0 && s.Bed.Now <= CoolBed {
		d.awaitCool = false
		out = append(out, ev(Cooled))
	}
	return out
}
