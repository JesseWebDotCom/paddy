package safety

import (
	"strings"
	"testing"
	"time"
	"unicode/utf8"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

var t0 = time.Date(2026, 12, 6, 10, 0, 0, 0, time.UTC)

// run feeds states every 5 seconds for d, calling mk with the seconds elapsed, and returns the last result.
func run(m *Monitor, from time.Time, d time.Duration, mk func(sec int) bambu.State) (Result, time.Time) {
	var r Result
	now := from
	for e := 0; e <= int(d.Seconds()); e += 5 {
		now = from.Add(time.Duration(e) * time.Second)
		r = m.Observe(mk(e), now)
	}
	return r, now
}

func st(phase string, nozzle, nt, bed, bt float64) bambu.State {
	return bambu.State{Online: true, Phase: phase, Percent: 40, Layer: 20, Layers: 50,
		Nozzle: bambu.Temp{Now: nozzle, Target: nt}, Bed: bambu.Temp{Now: bed, Target: bt}}
}

func ids(r Result) string {
	var o []string
	for _, i := range r.Issues {
		o = append(o, i.ID)
	}
	return strings.Join(o, ",")
}

func TestNormalPrintAndCooldownRaiseNothing(t *testing.T) {
	m := New(DefaultConfig())
	r, now := run(m, t0, 20*time.Minute, func(int) bambu.State { return st("printing", 220, 220, 60, 60) })
	if len(r.Issues) != 0 {
		t.Fatalf("a healthy print raised %v", ids(r))
	}
	// the print ends: both heaters off and falling slowly for an hour
	r, _ = run(m, now.Add(5*time.Second), 60*time.Minute, func(sec int) bambu.State {
		return st("done", 220-float64(sec)/20, 0, 60-float64(sec)/90, 0)
	})
	if len(r.Issues) != 0 {
		t.Fatalf("a normal cooldown raised %v", ids(r))
	}
}

func TestNozzleWayAboveTargetForThirtySecondsIsAnError(t *testing.T) {
	m := New(DefaultConfig())
	r, now := run(m, t0, 20*time.Second, func(int) bambu.State { return st("printing", 285, 220, 60, 60) })
	if len(r.Issues) != 0 {
		t.Fatal("raised before 30 seconds")
	}
	r, _ = run(m, now.Add(5*time.Second), 5*time.Second, func(int) bambu.State { return st("printing", 285, 220, 60, 60) })
	if len(r.Issues) != 1 || r.Issues[0].Level != Error || r.Issues[0].Title != "Check the printer now" || r.Issues[0].Sub != "Nozzle 285° is 65° above target" {
		t.Fatalf("got %+v", r.Issues)
	}
	if len(r.New) != 1 {
		t.Fatal("the first time must be new")
	}
	r2 := m.Observe(st("printing", 285, 220, 60, 60), now.Add(time.Minute))
	if len(r2.New) != 0 || len(r2.Issues) != 1 {
		t.Fatal("a standing issue must alert only once")
	}
	r3 := m.Observe(st("printing", 221, 220, 60, 60), now.Add(70*time.Second))
	if len(r3.Issues) != 0 {
		t.Fatal("the issue must clear when the heat comes back")
	}
}

func TestBedAboveTargetAndAFallingNozzleAfterATargetDrop(t *testing.T) {
	m := New(DefaultConfig())
	r, _ := run(m, t0, time.Minute, func(int) bambu.State { return st("printing", 220, 220, 120, 100) })
	if ids(r) != "over-bed" || r.Issues[0].Sub != "Bed 120° is 20° above target" {
		t.Fatalf("got %+v", r.Issues)
	}
	// the target drops from 250 to 200 for a filament change: the nozzle is 50 above for a while but is falling fast
	m = New(DefaultConfig())
	r, _ = run(m, t0, 2*time.Minute, func(sec int) bambu.State {
		n := 250 - float64(sec)*0.5
		if n < 200 {
			n = 200
		}
		return st("printing", n, 200, 60, 60)
	})
	if len(r.Issues) != 0 {
		t.Fatalf("a nozzle cooling to a new target raised %v", ids(r))
	}
}

func TestHeaterHotWithTargetZeroNeedsTenMinutesWithoutCooling(t *testing.T) {
	m := New(DefaultConfig())
	r, now := run(m, t0, 9*time.Minute, func(int) bambu.State { return st("idle", 90, 0, 25, 0) })
	if len(r.Issues) != 0 {
		t.Fatal("raised before ten minutes")
	}
	r, _ = run(m, now.Add(5*time.Second), 90*time.Second, func(int) bambu.State { return st("idle", 90, 0, 25, 0) })
	if ids(r) != "hot-off-nozzle" || r.Issues[0].Sub != "Nozzle 90° with the heater off" {
		t.Fatalf("got %+v", r.Issues)
	}
	// 59 degrees is not hot
	m = New(DefaultConfig())
	if r, _ = run(m, t0, 15*time.Minute, func(int) bambu.State { return st("idle", 59, 0, 25, 0) }); len(r.Issues) != 0 {
		t.Fatal("59 degrees must not count as hot")
	}
}

func TestATargetThatIsNeverReachedAfterFarTooLongIsAnError(t *testing.T) {
	m := New(DefaultConfig())
	r, _ := run(m, t0, 11*time.Minute, func(sec int) bambu.State { return st("prepare", 100+float64(sec)/60, 250, 25, 0) })
	if ids(r) != "slow-nozzle" || !strings.HasPrefix(r.Issues[0].Sub, "Nozzle still at ") {
		t.Fatalf("got %+v", r.Issues)
	}
	// a bed that takes 12 minutes to warm is normal
	m = New(DefaultConfig())
	if r, _ = run(m, t0, 12*time.Minute, func(sec int) bambu.State { return st("idle", 25, 0, 30+float64(sec)/12, 110) }); len(r.Issues) != 0 {
		t.Fatalf("a slow bed raised %v", ids(r))
	}
	// a changed target starts the clock again
	m = New(DefaultConfig())
	run(m, t0, 9*time.Minute, func(int) bambu.State { return st("prepare", 100, 0, 25, 0) })
	m.Observe(st("prepare", 100, 250, 25, 0), t0.Add(9*time.Minute+5*time.Second))
	if r := m.Observe(st("prepare", 105, 250, 25, 0), t0.Add(11*time.Minute)); len(r.Issues) != 0 {
		t.Fatal("raised only 2 minutes after the target was set")
	}
}

func TestOfflinePrinterRaisesNothingAndForgets(t *testing.T) {
	m := New(DefaultConfig())
	run(m, t0, 40*time.Second, func(int) bambu.State { return st("printing", 285, 220, 60, 60) })
	off := bambu.State{Online: false, Phase: "offline"}
	if r := m.Observe(off, t0.Add(time.Minute)); len(r.Issues) != 0 {
		t.Fatal("an offline printer must raise nothing")
	}
	if r := m.Observe(st("printing", 285, 220, 60, 60), t0.Add(70*time.Second)); len(r.Issues) != 0 {
		t.Fatal("the timers must start again after the printer comes back")
	}
}

func hmsState(phase string, codes ...string) bambu.State {
	s := st(phase, 220, 220, 60, 60)
	for _, c := range codes {
		s.Alerts = append(s.Alerts, bambu.Alert{Code: c, Text: "x"})
	}
	return s
}

func TestPrinterHeaterFaultIsAnErrorAndSeriousUnknownCodesAreAWarning(t *testing.T) {
	m := New(DefaultConfig())
	r := m.Observe(hmsState("printing", "0300 0200 0001 0003"), t0)
	if len(r.Issues) != 1 || r.Issues[0].Level != Error || r.Issues[0].Title != "Check the printer now" || r.Issues[0].Sub != "The nozzle heater reported a fault" {
		t.Fatalf("got %+v", r.Issues)
	}
	if r.Issues[0].Code != "0300 0200 0001 0003" || !strings.Contains(r.Issues[0].Link, "0300_0200_0001_0003") {
		t.Fatalf("code or link missing: %+v", r.Issues[0])
	}
	// a heater note (severity 3) is not a fault
	if r := m.Observe(hmsState("printing", "0300 0100 0003 0008"), t0.Add(5*time.Second)); len(r.Issues) != 0 {
		t.Fatalf("a note raised %v", ids(r))
	}
	// an unknown serious code shows as a plain warning with the raw code
	r = m.Observe(hmsState("printing", "1234 5678 0002 0009"), t0.Add(10*time.Second))
	if len(r.Issues) != 1 || r.Issues[0].Level != Warning || r.Issues[0].Title != "Printer reported a problem" || r.Issues[0].Sub != "Code 1234 5678 0002 0009" {
		t.Fatalf("got %+v", r.Issues)
	}
	// an unknown 8 digit error left by a cancelled print is not a problem
	s := st("idle", 25, 0, 25, 0)
	s.Error, s.ErrorCode = "The print was cancelled.", "0500 400E"
	if r := m.Observe(s, t0.Add(15*time.Second)); len(r.Issues) != 0 {
		t.Fatalf("a cancelled print raised %v", ids(r))
	}
}

func TestEveryIssueLineFitsTheCard(t *testing.T) {
	// the card's lines are 26 px on 880 px; 44 characters is a safe upper bound
	check := func(s string) {
		if utf8.RuneCountInString(s) > 44 {
			t.Errorf("%q is too long for one line", s)
		}
	}
	for _, r := range Rules() {
		check(r.Title)
		check(r.Sub)
		check(r.Word)
		if r.Level != Error && r.Level != Warning {
			t.Errorf("%s: level %q", r.Prefix, r.Level)
		}
		if strings.ContainsAny(r.Title+r.Sub, "—") || strings.Contains(strings.ToLower(r.Title+r.Sub), "power off") || strings.Contains(strings.ToLower(r.Title+r.Sub), "unplug") {
			t.Errorf("%s: plain words only, and never tell the person to cut power", r.Prefix)
		}
	}
	check(hmsData.Unknown.Sub + " 0300 0100 0001 0001")
	m := New(DefaultConfig())
	for _, d := range []bambu.State{st("printing", 285, 220, 60, 60), st("printing", 220, 220, 130, 60)} {
		r, _ := run(m, t0, time.Minute, func(int) bambu.State { return d })
		for _, i := range r.Issues {
			check(i.Title)
			check(i.Sub)
			check(i.Word)
		}
	}
}
