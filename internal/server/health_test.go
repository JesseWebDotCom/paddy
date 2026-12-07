package server

import (
	"bytes"
	"context"
	"encoding/json"
	"image"
	"image/color"
	"image/jpeg"
	"math/rand"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/health"
)

func jpg(level, texture int) []byte {
	img := image.NewGray(image.Rect(0, 0, 160, 120))
	r := rand.New(rand.NewSource(int64(level + texture)))
	for y := 0; y < 120; y++ {
		for x := 0; x < 160; x++ {
			v := level
			if texture > 0 {
				v += r.Intn(2*texture+1) - texture
			}
			if v < 0 {
				v = 0
			}
			if v > 255 {
				v = 255
			}
			img.SetGray(x, y, color.Gray{uint8(v)})
		}
	}
	var b bytes.Buffer
	jpeg.Encode(&b, img, nil)
	return b.Bytes()
}

func rowOf(t *testing.T, rows []health.Row, id string) health.Row {
	t.Helper()
	for _, r := range rows {
		if r.ID == id {
			return r
		}
	}
	t.Fatalf("no row %q", id)
	return health.Row{}
}

func TestHealthRouteLightAndHeaderStatus(t *testing.T) {
	e := newEnv(t)
	e.s.Camera = func(stop <-chan struct{}, on func([]byte)) error { <-stop; return nil }
	e.st.Apply([]byte(`{"print":{"gcode_state":"IDLE","lights_report":[{"node":"chamber_light","mode":"on"}]}}`))
	now := time.Now()
	lit, dark := jpg(140, 30), jpg(10, 3)
	for i := 0; i < 3; i++ {
		e.s.healthFeed(now.Add(time.Duration(i)*time.Minute), true, lit, nil)
	}
	if r := rowOf(t, e.s.healthRows(now), "light"); r.Status != health.OK {
		t.Fatalf("lit: %+v", r)
	}
	for i := 3; i < 6; i++ {
		e.s.healthFeed(now.Add(time.Duration(i)*time.Minute), true, dark, nil)
	}
	rows := e.s.healthRows(now)
	if r := rowOf(t, rows, "light"); r.Status != health.Warn || r.Title != "Light looks off" {
		t.Fatalf("dark: %+v", r)
	}
	if e.s.healthStatus() != health.Warn {
		t.Fatal("a failing row must turn the header status amber")
	}
	code, body := e.get("/api/health", "")
	var out struct {
		Status string       `json:"status"`
		Rows   []health.Row `json:"rows"`
	}
	if code != 200 || json.Unmarshal([]byte(body), &out) != nil || out.Status != "warn" || len(out.Rows) < 10 {
		t.Fatalf("route: %d %s", code, body)
	}
}

func TestHealthFilamentRowsFollowTheRunningPrint(t *testing.T) {
	e := newEnv(t)
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","subtask_name":"Benchy","mc_percent":0,"ams":{"tray_now":"0","ams":[{"id":"0","humidity":"2","tray":[{"id":"0","tray_type":"PETG","tray_color":"FF0000FF","remain":80,"tray_weight":"1000"},{"id":"1","tray_type":"","remain":-1}]}]}}}`))
	st := e.s.Store.Snapshot()
	e.s.healthInit()
	e.s.hl.mu.Lock()
	e.s.hl.needsFor = st.Job + "|" + st.PrintID
	e.s.hl.needs = []health.Need{{ID: 1, Type: "PLA", Color: "#ff0000", Grams: 20}, {ID: 2, Type: "PLA", Color: "#00ff00", Grams: 5}}
	e.s.hl.mu.Unlock()
	rows := e.s.healthRows(time.Now())
	if r := rowOf(t, rows, "filtype"); r.Status != health.Warn || r.Sub != "Slot 1 has PETG, the job wants PLA" {
		t.Fatalf("type: %+v", r)
	}
	if r := rowOf(t, rows, "filloaded"); r.Status != health.Bad {
		t.Fatalf("an empty tray the job needs must be red: %+v", r)
	}
	if r := rowOf(t, rows, "amshum"); r.Status != health.Warn {
		t.Fatalf("humid: %+v", r)
	}
	if e.s.healthStatus() != health.Bad {
		t.Fatal("a red row must show red in the header")
	}
	// the print ends: nothing to compare
	e.st.Apply([]byte(`{"print":{"gcode_state":"IDLE"}}`))
	if r := rowOf(t, e.s.healthRows(time.Now()), "filloaded"); r.Status != health.Gray {
		t.Fatalf("idle: %+v", r)
	}
}

func TestHealthCameraRowsAndPrintWatchRows(t *testing.T) {
	e, vs, _ := watchEnv(t)
	now := time.Now()
	e.s.healthFeed(now, false, nil, context.DeadlineExceeded)
	e.s.healthFeed(now.Add(70*time.Second), false, nil, context.DeadlineExceeded)
	if r := rowOf(t, e.s.healthRows(now), "camera"); r.Status != health.Warn || r.Title != "Camera is not sending pictures" {
		t.Fatalf("no frames: %+v", r)
	}
	// the plate check before the start says the plate is not the expected one: a low-confidence amber, never an alert
	e.st.Apply([]byte(`{"print":{"gcode_state":"PREPARE"}}`)) // the plate checks belong to the moment before the print starts
	vs.reply.Store(`{"status":"warning","problem":"plate-type","confidence":0.9,"reason":"I do not see the textured plate."}`)
	v, err := e.s.watchOnceStage(context.Background(), false, "start")
	if err != nil || v.Confidence > 0.5 || v.Alerted || v.Stage != "start" {
		t.Fatalf("verdict %+v %v", v, err)
	}
	rows := e.s.healthRows(now)
	if r := rowOf(t, rows, "platetype"); r.Status != health.Warn || r.Title != "Check the build plate" || r.Sub != "The camera does not see the expected plate" {
		t.Fatalf("plate type: %+v", r)
	}
	vs.reply.Store(`{"status":"warning","problem":"plate-not-clear","confidence":0.8,"reason":"A part is on the plate."}`)
	e.s.watchOnceStage(context.Background(), false, "start")
	if r := rowOf(t, e.s.healthRows(now), "plateclear"); r.Status != health.Warn {
		t.Fatalf("plate clear: %+v", r)
	}
	vs.reply.Store(`{"status":"warning","problem":"first-layer","confidence":0.8,"reason":"Gaps between lines."}`)
	e.s.watchOnceStage(context.Background(), false, "firstlayer")
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING"}}`))
	if r := rowOf(t, e.s.healthRows(now), "firstlayer"); r.Status == health.Warn {
		t.Fatalf("one look must not raise the first layer: %+v", r)
	}
	e.s.watchOnceStage(context.Background(), false, "firstlayer")
	if r := rowOf(t, e.s.healthRows(now), "firstlayer"); r.Status != health.Warn {
		t.Fatalf("two looks raise the first layer: %+v", r)
	}
}

func TestPrintWatchLooksOncePerPrintBeforeStartAndInTheFirstLayers(t *testing.T) {
	e, vs, _ := watchEnv(t)
	now := time.Now()
	e.st.Apply([]byte(`{"print":{"gcode_state":"PREPARE","subtask_name":"Benchy"}}`))
	e.s.watchTick(now)
	waitFor(t, func() bool { return vs.calls.Load() == 1 })
	e.s.watchTick(now.Add(20 * time.Second))
	time.Sleep(100 * time.Millisecond)
	if vs.calls.Load() != 1 {
		t.Fatal("the before-start look must happen once per print")
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","mc_percent":5,"layer_num":3,"total_layer_num":50}}`))
	e.s.watchTick(now.Add(40 * time.Second))
	waitFor(t, func() bool { return vs.calls.Load() == 2 })
	e.s.watchTick(now.Add(50 * time.Second))
	time.Sleep(100 * time.Millisecond)
	if vs.calls.Load() != 2 {
		t.Fatal("the first-layer look must happen once per print")
	}
}
