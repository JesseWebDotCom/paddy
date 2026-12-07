package server

import (
	"context"
	"fmt"
	"github.com/JesseWebDotCom/paddy/internal/region"
	"reflect"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/safety"
)

// The watchdogs (internal/safety) read the printer's own numbers every few seconds. What they find goes to every screen in the state's
// "issues" (the top card turns orange or red) and, once per problem, out through the usual alerts. They never send the printer a command.

type safetyRun struct {
	mu     sync.Mutex
	mon    *safety.Monitor
	issues []bambu.Issue
	demo   string
}

// RunSafety starts the watchdog loop. It stops when ctx ends.
func (s *Server) RunSafety(ctx context.Context) {
	go func() {
		t := time.NewTicker(5 * time.Second)
		defer t.Stop()
		for {
			select {
			case <-ctx.Done():
				return
			case now := <-t.C:
				s.safetyTick(now)
			}
		}
	}()
}

func (s *Server) safetyMonitor() *safety.Monitor {
	s.sf.mu.Lock()
	defer s.sf.mu.Unlock()
	if s.sf.mon == nil {
		s.sf.mon = safety.New(safety.DefaultConfig())
	}
	return s.sf.mon
}

// safetyTick looks at the printer's state once and acts on what changed.
func (s *Server) safetyTick(now time.Time) {
	res := s.safetyMonitor().Observe(s.Store.Snapshot(), now)
	s.sf.mu.Lock()
	changed := !reflect.DeepEqual(s.sf.issues, res.Issues)
	s.sf.issues = res.Issues
	s.sf.mu.Unlock()
	for _, is := range res.New {
		detail := is.Title + ". " + is.Sub + "."
		if s.Audit != nil {
			s.Audit.Add("Safety watch", fmt.Sprintf("%s: %s (%s)", is.Level, detail, is.ID))
		}
		if s.Alerts != nil {
			s.Alerts.Handle(events.Event{Type: events.Safety, Job: s.Store.Snapshot().Job, Detail: detail, Level: is.Level, At: now})
		}
	}
	if changed {
		s.Notify()
	}
}

// safetyIssues is what each screen is told (nil when all is well).
func (s *Server) safetyIssues() []bambu.Issue {
	if s.jobs.Settings != nil {
		safety.Fahrenheit.Store(s.jobs.Settings.Get().Resolve(region.System()).Temp == "F") // the messages say the temperature in the unit the screens use
	}
	s.sf.mu.Lock()
	defer s.sf.mu.Unlock()
	if is := demoIssues(s.sf.demo); is != nil {
		return is
	}
	return s.sf.issues
}

// SetDemoIssues makes the demo's "safety-*" scenarios show a made-up issue so the card can be seen without a fault. Demo mode only.
func (s *Server) SetDemoIssues(name string) {
	s.sf.mu.Lock()
	s.sf.demo = name
	s.sf.mu.Unlock()
	s.Notify()
}

func demoIssues(name string) []bambu.Issue {
	now := time.Now().Unix() - 90
	switch name {
	case "safety-heat":
		return []bambu.Issue{{ID: "over-nozzle", Level: safety.Error, Word: "CHECK PRINTER", Title: "Check the printer now", Sub: "Nozzle " + region.TempText(currentUnit(), 285) + " is " + region.DeltaText(currentUnit(), 65) + " above target", Since: now}}
	case "safety-warning":
		return []bambu.Issue{{ID: "stall", Level: safety.Warning, Word: "CHECK PRINT", Title: "Print looks stuck", Sub: "No progress for 12 min", Since: now}}
	}
	return nil
}

// currentUnit is the unit the screens use, as the safety messages and the activity log say temperatures.
func currentUnit() string {
	if safety.Fahrenheit.Load() {
		return "F"
	}
	return "C"
}
