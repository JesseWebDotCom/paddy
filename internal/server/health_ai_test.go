package server

import (
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/health"
	"github.com/JesseWebDotCom/paddy/internal/watch"
)

func aiRowOf(rows []health.Row, id string) health.Row {
	for _, r := range rows {
		if r.ID == id {
			return r
		}
	}
	return health.Row{}
}

func TestFirstLayerFindingNeedsTwoLooksAndGoesStale(t *testing.T) {
	now := time.Unix(10000, 0)
	fl := func(at int64, st string) watch.Verdict {
		return watch.Verdict{At: at, Job: "J", Stage: watch.StageFirstLayer, Status: st}
	}
	reg := func(at int64, st string) watch.Verdict { return watch.Verdict{At: at, Job: "J", Status: st} }
	// one bad look is never a finding
	r := aiRowOf(healthAIRows([]watch.Verdict{fl(9000, "warning")}, "J", 8900, "printing", false, now), "firstlayer")
	if r.Status == health.Warn {
		t.Fatalf("one frame must not raise it: %+v", r)
	}
	// two agreeing bad looks do
	r = aiRowOf(healthAIRows([]watch.Verdict{fl(9000, "warning"), fl(9100, "warning")}, "J", 8900, "printing", false, now), "firstlayer")
	if r.Status != health.Warn || r.Title != "First layer needs a look" {
		t.Fatalf("two looks: %+v", r)
	}
	// two later fine looks clear it (the live case: layers 8 and later were all ok)
	r = aiRowOf(healthAIRows([]watch.Verdict{fl(9000, "warning"), fl(9100, "warning"), reg(9300, "ok"), reg(9400, "ok")}, "J", 8900, "printing", false, now), "firstlayer")
	if r.Status != health.OK {
		t.Fatalf("later ok looks must clear it: %+v", r)
	}
	// a finding from an earlier print never shows in this one
	r = aiRowOf(healthAIRows([]watch.Verdict{fl(5000, "warning"), fl(5100, "warning")}, "J", 8900, "printing", false, now), "firstlayer")
	if r.Status != health.Gray {
		t.Fatalf("an old print's finding: %+v", r)
	}
	// and it goes when the print ends
	r = aiRowOf(healthAIRows([]watch.Verdict{fl(9000, "warning"), fl(9100, "warning")}, "J", 8900, "done", true, now), "firstlayer")
	if r.Status != health.Gray {
		t.Fatalf("after the print: %+v", r)
	}
}

func TestContextRowsOnlyAtTheirOwnTime(t *testing.T) {
	now := time.Unix(10000, 0)
	hist := []watch.Verdict{
		{At: 9000, Job: "J", Stage: watch.StageStart, Status: "ok"},
		{At: 9900, Job: "J", Stage: watch.StageEnd, Status: "ok"},
	}
	// while printing: gray, never "Part looks ready to take off" or "Plate looked clear"
	rows := healthAIRows(hist, "J", 8900, "printing", false, now)
	if r := aiRowOf(rows, "partready"); r.Status != health.Gray || r.Sub != "Checked after a print" {
		t.Fatalf("part ready while printing: %+v", r)
	}
	if r := aiRowOf(rows, "plateclear"); r.Status != health.Gray || r.Sub != "Checked before a print" {
		t.Fatalf("plate clear while printing: %+v", r)
	}
	// before the print starts: the plate check shows
	if r := aiRowOf(healthAIRows(hist, "J", 8900, "prepare", false, now), "plateclear"); r.Status != health.OK || r.Title != "Plate looked clear" {
		t.Fatalf("before a print: %+v", r)
	}
	// after the print: only once the plate is cool
	if r := aiRowOf(healthAIRows(hist, "J", 8900, "done", false, now), "partready"); r.Status != health.Gray {
		t.Fatalf("hot plate: %+v", r)
	}
	if r := aiRowOf(healthAIRows(hist, "J", 8900, "done", true, now), "partready"); r.Status != health.OK {
		t.Fatalf("cool plate: %+v", r)
	}
	// the kind of plate is never green: the camera cannot tell
	for _, ph := range []string{"prepare", "printing", "done"} {
		if r := aiRowOf(healthAIRows(hist, "J", 8900, ph, true, now), "platetype"); r.Status == health.OK || r.Sub != "The camera cannot tell which kind it is" {
			t.Fatalf("plate type in %s: %+v", ph, r)
		}
	}
}

func TestLightOffHealthRowOffersOneTapTurnOn(t *testing.T) {
	e, _, _ := watchEnv(t)
	e.st.Apply([]byte(`{"print":{"gcode_state":"IDLE","lights_report":[{"node":"chamber_light","mode":"off"}]}}`))
	e.s.healthInit()
	e.s.hl.mu.Lock()
	e.s.hl.lightRow = health.Row{ID: "light", Group: "camera", Name: "Light", Status: health.Gray, Title: "Light is off", Sub: "Checked when the printer's light is on"}
	e.s.hl.mu.Unlock()
	if r := aiRowOf(e.s.healthRows(time.Now()), "light"); r.Action != "light-on" {
		t.Fatalf("the light row must offer Turn on: %+v", r)
	}
}
