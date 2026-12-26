package server

import (
	"context"
	"github.com/JesseWebDotCom/paddy/internal/safety"
	"strconv"
	"strings"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/watch"
)

func hot(e *env, nozzle int) {
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","nozzle_temper":` + strconv.Itoa(nozzle) + `,"nozzle_target_temper":220,"bed_temper":60,"bed_target_temper":60}}`))
}

func TestHeatWatchdogRaisesOneErrorAlertAndShowsInState(t *testing.T) {
	e, _, heard := watchEnv(t)
	hot(e, 285)
	t0 := time.Now()
	for i := 0; i <= 12; i++ {
		e.s.safetyTick(t0.Add(time.Duration(i) * 5 * time.Second))
	}
	is := e.s.safetyIssues()
	if len(is) != 1 || is[0].Level != "error" || is[0].Sub != "Nozzle 285°C is 65°C above target" {
		t.Fatalf("issues: %+v", is)
	}
	waitFor(t, func() bool { return len(heard.all()) == 1 })
	if got := heard.all()[0]; !strings.Contains(got, "Paddy: check the printer") || !strings.Contains(got, "safety") {
		t.Fatalf("alert: %s", got)
	}
	for i := 13; i < 20; i++ {
		e.s.safetyTick(t0.Add(time.Duration(i) * 5 * time.Second))
	}
	time.Sleep(100 * time.Millisecond)
	if len(heard.all()) != 1 {
		t.Fatal("the same problem alerted twice")
	}
	hot(e, 220)
	e.s.safetyTick(t0.Add(2 * time.Minute))
	if len(e.s.safetyIssues()) != 0 {
		t.Fatal("the issue must clear")
	}
}

func TestSmokeVerdictAlertsAtOnceAndLooksEvery30Seconds(t *testing.T) {
	e, vs, heard := watchEnv(t)
	vs.reply.Store(`{"status":"warning","problem":"smoke","confidence":0.8,"reason":"Smoke is rising from the nozzle."}`)
	v, err := e.s.watchOnce(context.Background(), false)
	if err != nil || v.Status != "failing" || v.Problem != "smoke" {
		t.Fatalf("verdict %+v err %v", v, err)
	}
	time.Sleep(200 * time.Millisecond)
	if len(heard.all()) != 0 {
		t.Fatal("one picture of smoke must not alert")
	}
	e.s.pw.mu.Lock()
	pending, redo := e.s.pw.pending, !e.s.pw.recheckAt.IsZero()
	e.s.pw.mu.Unlock()
	if !pending || !redo {
		t.Fatal("one picture of smoke is unconfirmed and asks for a re-check in 10 seconds")
	}
	if w := e.s.watchInfo(); w.Status != "ok" || !w.Checking {
		t.Fatalf("the screens must show only the quiet checking state: %+v", w)
	}
	if _, err := e.s.watchOnce(context.Background(), false); err != nil { // the re-check
		t.Fatal(err)
	}
	waitFor(t, func() bool { return len(heard.all()) == 1 })
	if w := e.s.watchInfo(); w.Status != "failing" || w.Alert != "failing" {
		t.Fatalf("two agreeing pictures confirm it: %+v", w)
	}
	now := time.Now()
	e.s.pw.mu.Lock()
	e.s.pw.lastRun = now
	e.s.pw.recheckAt = time.Time{}
	e.s.pw.mu.Unlock()
	calls := vs.calls.Load()
	e.s.watchTick(now.Add(10 * time.Second))
	time.Sleep(100 * time.Millisecond)
	if vs.calls.Load() != calls {
		t.Fatal("looked too soon")
	}
	e.s.watchTick(now.Add(31 * time.Second))
	waitFor(t, func() bool { return vs.calls.Load() == calls+1 })
	_ = watch.EmergencyEvery
}

func TestRegionAndUnitsReachEveryScreen(t *testing.T) {
	defer safety.Fahrenheit.Store(false) // the unit is process-wide: leave it as other tests expect
	e := newEnv(t)
	if code, _ := e.post("/api/settings", `{"zone":"America/New_York","watts":100,"lightOffMin":5,"presenceLevel":2,"darkFrom":19,"darkTo":7}`); code != 204 {
		t.Fatalf("settings: %d", code)
	}
	code, body := e.get("/api/region", "")
	if code != 200 || !strings.Contains(body, `"temp":"F"`) || !strings.Contains(body, `"clock24":false`) || !strings.Contains(body, "United States") || !strings.Contains(body, "Germany") {
		t.Fatalf("US zone: %d %s", code, body[:200])
	}
	if code, _ := e.post("/api/settings", `{"zone":"Europe/Berlin","watts":100,"lightOffMin":5,"presenceLevel":2,"darkFrom":19,"darkTo":7}`); code != 204 {
		t.Fatal("settings")
	}
	if _, body := e.get("/api/region", ""); !strings.Contains(body, `"temp":"C"`) || !strings.Contains(body, `"clock24":true`) {
		t.Fatalf("Berlin: %s", body[:160])
	}
	// an override wins and is kept
	if code, _ := e.post("/api/settings", `{"zone":"Europe/Berlin","tempUnit":"F","watts":100,"lightOffMin":5,"presenceLevel":2,"darkFrom":19,"darkTo":7}`); code != 204 {
		t.Fatal("override")
	}
	if _, body := e.get("/api/region", ""); !strings.Contains(body, `"temp":"F"`) {
		t.Fatalf("override: %s", body[:160])
	}
	if code, _ := e.post("/api/settings", `{"tempUnit":"K"}`); code != 400 {
		t.Fatalf("a bad unit is refused: %d", code)
	}
}
