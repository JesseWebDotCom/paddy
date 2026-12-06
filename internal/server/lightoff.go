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

// step looks at one state and says whether to turn the light off now.
func (l *lightOff) step(now time.Time, st bambu.State, enabled bool, delay time.Duration) bool {
	free := st.Online && (st.Phase == "idle" || st.Phase == "done" || st.Phase == "failed")
	if !l.seen || !free {
		l.freeAt = now
	}
	l.seen = true
	if st.Light && !l.wasLit {
		l.litAt = now
	}
	l.wasLit = st.Light
	if !enabled || delay <= 0 || !free || !st.Light {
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
		if l.step(time.Now(), s.Store.Snapshot(), v.LightOff, time.Duration(v.LightOffMin)*time.Minute) {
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
