package server

import (
	"context"
	"log"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

// lightOff decides when the printer's light should go off by itself: the printer has been idle (idle, done or failed) for the
// chosen time, the light is on, and nobody turned it on during that time. A person who switches it on while the printer is idle
// gets the whole delay again, so the light is never fought.
type lightOff struct {
	freeAt time.Time // when the printer last became free (or when we first saw it)
	litAt  time.Time // when we last saw the light go on
	wasLit bool
	seen   bool
}

// freeNow says whether nothing is going on in the printer: idle, done or failed, with no heater target (so nothing is heating). Paddy cannot see motion
// inside the printer, so "no motion" is this.
func freeNow(st bambu.State) bool {
	return st.Online && (st.Phase == "idle" || st.Phase == "done" || st.Phase == "failed") && st.Nozzle.Target == 0 && st.Bed.Target == 0
}

// step looks at one state and says whether to turn the light off now.
func (l *lightOff) step(now time.Time, st bambu.State, enabled bool, delay time.Duration) bool {
	return l.stepHeld(now, st, enabled, delay, false, false)
}

// stepHeld is step with two reasons to wait: someone is looking at the camera (the delay starts over when they leave), and AI Watch is about to take
// its last look after a print ended (wait until it is done).
func (l *lightOff) stepHeld(now time.Time, st bambu.State, enabled bool, delay time.Duration, watching, finalPending bool) bool {
	free := freeNow(st)
	if !l.seen || !free {
		l.freeAt = now
	}
	l.seen = true
	if st.Light && !l.wasLit {
		l.litAt = now
	}
	l.wasLit = st.Light
	if watching && st.Light {
		l.litAt = now // nobody is fought while they look: the whole delay starts again once they leave
	}
	if !enabled || delay <= 0 || !free || !st.Light || watching || finalPending {
		return false
	}
	since := l.freeAt
	if l.litAt.After(since) {
		since = l.litAt
	}
	if now.Sub(since) < delay {
		return false
	}
	l.litAt = now // if the printer ignores it, try again after another delay
	return true
}

// left is how long until the light goes off, for the small "Light off in 4 min" line; 0 unless the light is on, the printer is free and the
// setting is on.
func (l *lightOff) left(now time.Time, st bambu.State, enabled bool, delay time.Duration) time.Duration {
	if !enabled || delay <= 0 || !freeNow(st) || !st.Light || !l.seen {
		return 0
	}
	since := l.freeAt
	if l.litAt.After(since) {
		since = l.litAt
	}
	if r := delay - now.Sub(since); r > 0 {
		return r
	}
	return 0
}

// someoneIsLooking says whether a person has the camera open or the Tab5's screen is being watched, other than AI Watch's own picture.
func (s *Server) someoneIsLooking(now time.Time) bool {
	s.mu.Lock()
	v := s.viewers
	s.mu.Unlock()
	if s.pw != nil && s.pw.busy.Load() && v > 0 {
		v-- // AI Watch holds the camera for its own look
	}
	return v > 0 || s.tab5.wanted(now)
}

// watchFinalPending says whether AI Watch still owes a last look at the print that just ended (it waits at most 2 minutes for it).
func (s *Server) watchFinalPending(st bambu.State, now time.Time) bool {
	pw := s.pw
	if pw == nil || !pw.store.Config().On || (st.Phase != "done" && st.Phase != "failed") || st.EndedAt <= 0 {
		return false
	}
	if now.Unix()-st.EndedAt > 120 {
		return false
	}
	key := st.PrintID + "|" + st.Phase + "|" + st.Job
	pw.mu.Lock()
	defer pw.mu.Unlock()
	return pw.finalKey != key || pw.busy.Load()
}

// RunLightOff turns the light off when the printer has been idle long enough (the "Turn light off when not printing" setting).
func (s *Server) RunLightOff(ctx context.Context) {
	var l lightOff
	t := time.NewTicker(15 * time.Second)
	defer t.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-t.C:
		}
		if s.jobs.Settings == nil {
			continue
		}
		v := s.jobs.Settings.Get()
		now := time.Now()
		st := s.Store.Snapshot()
		delay := time.Duration(v.LightOffMin) * time.Minute
		s.lightLeft.Store(int64(l.left(now, st, v.LightOff, delay).Seconds()))
		if l.stepHeld(now, st, v.LightOff, delay, s.someoneIsLooking(now), s.watchFinalPending(st, now)) {
			if err := s.Printer.Send(bambu.Light(false)); err != nil {
				continue
			}
			go s.Printer.Send(bambu.PushAll())
			log.Printf("light: turned off after %d min of the printer being idle", v.LightOffMin)
			if s.Audit != nil {
				s.Audit.Add("Paddy", "turned the light off because the printer was idle")
			}
		}
	}
}
