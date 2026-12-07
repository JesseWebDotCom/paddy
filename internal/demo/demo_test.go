package demo

import (
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

// rig connects a fake printer to a real state store, the way main does in demo mode.
func rig() (*Sim, *bambu.Store) {
	st := bambu.NewStore("X1C")
	st.SetOnline(true)
	s := New(func(b []byte) { st.Apply(b) })
	s.Reset = st.ResetTrays
	s.Online = func(on bool, problem string) {
		st.SetOnline(on)
		if !on {
			st.SetProblem(problem)
		}
	}
	return s, st
}

func TestEveryScenarioReachesTheRightPhase(t *testing.T) {
	want := map[string]string{
		"idle": "idle", "preparing": "prepare", "printing": "printing", "paused": "paused", "finished": "done",
		"failed": "failed", "unknown-error": "failed", "long-error": "paused", "runout": "paused", "lowfilament": "printing",
		"ams-many": "printing", "no-ams": "printing", "door-open": "paused", "plate-clear": "printing", "queue-running": "printing",
		"firmware-update": "idle", "offline": "offline", "offline-code": "offline", "short-spool": "printing", "external-spool": "printing",
		"ai-watching": "printing", "ai-warning": "printing", "ai-error": "printing", "ai-down": "printing", "safety-heat": "printing", "safety-warning": "printing", "heating-bed": "idle", "heating-both": "idle", "heated": "idle", "hot-bed": "idle", "hot-both": "idle", "warming": "prepare", "printing-abs": "printing", "warm-plate": "idle", "ready-hot": "idle", "finished-cool": "done", "finished-hot": "done",
	}
	if len(want) != len(scenarios) {
		t.Fatalf("test lists %d scenarios, code has %d", len(want), len(scenarios))
	}
	s, st := rig()
	for _, n := range Names() {
		if err := s.Set(n); err != nil {
			t.Fatalf("%s: %v", n, err)
		}
		if got := st.Snapshot().Phase; got != want[n] {
			t.Errorf("%s: phase %q, want %q", n, got, want[n])
		}
	}
}

func TestScenarioDetails(t *testing.T) {
	s, st := rig()
	check := func(n string, f func(bambu.State) bool, why string) {
		t.Helper()
		if err := s.Set(n); err != nil {
			t.Fatal(err)
		}
		if !f(st.Snapshot()) {
			t.Errorf("%s: %s: %+v", n, why, st.Snapshot())
		}
	}
	check("short-spool", func(x bambu.State) bool {
		for _, t := range x.Trays {
			if t.Active && t.Remain == 60 && t.Type == "PLA" {
				return x.Job == "Big vase (needs 900 g)"
			}
		}
		return false
	}, "the active spool has 60% and the print needs 900 g")
	check("external-spool", func(x bambu.State) bool {
		for _, t := range x.Trays {
			if t.Active {
				return false
			}
		}
		return len(x.Trays) > 0
	}, "an AMS is present but no slot is active (the spool holder)")
	check("failed", func(x bambu.State) bool { return x.ErrorCode == "0300 4006" && strings.Contains(x.Error, "clogged") }, "failed print needs its error")
	check("unknown-error", func(x bambu.State) bool { return strings.Contains(x.Error, "1234 5678") }, "unknown code is still shown")
	check("runout", func(x bambu.State) bool {
		return x.ErrorCode == "0700 8011" && x.Trays[0].Remain == 0 && x.Trays[0].Active
	}, "runout empties the active slot")
	check("lowfilament", func(x bambu.State) bool { return x.Trays[0].Active && x.Trays[0].Remain == 8 }, "low spool is active")
	check("ams-many", func(x bambu.State) bool { return len(x.Trays) == 8 && x.Trays[5].Active }, "eight slots, slot 6 active")
	check("no-ams", func(x bambu.State) bool { return len(x.Trays) == 0 }, "no slots")
	check("door-open", func(x bambu.State) bool { return x.Door && x.ErrorCode == "0300 800F" && len(x.Alerts) == 1 }, "door open pauses the print")
	check("firmware-update", func(x bambu.State) bool { return x.FirmwareNew == "01.09.00.00" && !x.Door }, "update offered")
	check("printing", func(x bambu.State) bool { return x.FirmwareNew == "" && !x.Door && x.Error == "" && len(x.Trays) == 4 }, "back to normal clears everything")
	check("offline-code", func(x bambu.State) bool { return !x.Online && x.Problem == "code" }, "wrong code")
	check("offline", func(x bambu.State) bool { return !x.Online && x.Problem == "network" }, "network")
	check("printing", func(x bambu.State) bool { return x.Online && x.Problem == "" }, "comes back online")
}

func TestOfflinePrinterRefusesCommands(t *testing.T) {
	s, _ := rig()
	s.Set("offline")
	if err := s.Send(bambu.Pause()); err == nil {
		t.Fatal("an offline printer accepted a command")
	}
	s.Set("printing")
	if err := s.Send(bambu.Pause()); err != nil {
		t.Fatal(err)
	}
}

func TestCommandsChangeTheFakePrinter(t *testing.T) {
	s, st := rig()
	s.Set("printing")
	s.Send(bambu.Pause())
	if st.Snapshot().Phase != "paused" {
		t.Fatal("pause")
	}
	s.Send(bambu.Resume())
	if st.Snapshot().Phase != "printing" {
		t.Fatal("resume")
	}
	s.Send(bambu.Stop())
	if x := st.Snapshot(); x.Phase != "failed" || x.ErrorCode != "0300 400C" {
		t.Fatalf("stop: %+v", x)
	}
	s.Set("door-open")
	s.Send(bambu.Resume())
	if x := st.Snapshot(); x.Phase != "printing" || x.Door || x.Error != "" {
		t.Fatalf("resume clears the door error: %+v", x)
	}
}

func TestScenarioHandler(t *testing.T) {
	s, st := rig()
	var asked string
	s.OnScenario = func(n string) { asked = n }
	h := Handler(s, http.NotFoundHandler())
	w := httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("POST", "/demo/scenario?name=runout", nil))
	if w.Code != 200 || st.Snapshot().ErrorCode != "0700 8011" || asked != "runout" {
		t.Fatalf("%d %s %+v", w.Code, asked, st.Snapshot())
	}
	w = httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("POST", "/demo/scenario?name=nope", nil))
	if w.Code != 400 {
		t.Fatalf("unknown scenario: %d", w.Code)
	}
	w = httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("GET", "/other", nil))
	if w.Code != 404 {
		t.Fatal("other paths must pass through")
	}
}

func TestPlateClearScenarioFinishesOnItsOwn(t *testing.T) {
	s, st := rig()
	s.Set("plate-clear")
	for i := 0; i < 5; i++ {
		s.mu.Lock()
		if s.state == "RUNNING" && s.percent < 100 {
			s.percent++
		}
		if s.percent >= 100 {
			s.state = "FINISH"
		}
		s.report()
		s.mu.Unlock()
	}
	if st.Snapshot().Phase != "done" {
		t.Fatalf("%+v", st.Snapshot())
	}
}
