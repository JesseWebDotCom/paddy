package server

import (
	"bytes"
	"context"
	"encoding/json"
	"image"
	"image/color"
	"image/jpeg"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"sync"
	"sync/atomic"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/notify"
	"github.com/JesseWebDotCom/paddy/internal/people"
	"github.com/JesseWebDotCom/paddy/internal/watch"
	"testing/fstest"
)

type vis struct {
	srv   *httptest.Server
	reply atomic.Value // string: the model's text, or "!401", "!500"
	calls atomic.Int32
	key   atomic.Value
}

func newVis(t *testing.T) *vis {
	v := &vis{}
	v.reply.Store(`{"status":"ok","problem":"none","confidence":0.9,"reason":"Looks normal."}`)
	v.srv = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		v.calls.Add(1)
		v.key.Store(r.Header.Get("Authorization"))
		io.Copy(io.Discard, r.Body)
		switch rp := v.reply.Load().(string); rp {
		case "!401":
			w.WriteHeader(401)
		case "!500":
			w.WriteHeader(500)
		default:
			b, _ := json.Marshal(map[string]any{"choices": []any{map[string]any{"message": map[string]any{"content": rp}}}})
			w.Write(b)
		}
	}))
	t.Cleanup(v.srv.Close)
	return v
}

// watchEnv is a server with AI Watch pointed at a fake vision server, a camera that gives one picture, and a webhook that hears alerts.
type heardLog struct {
	mu sync.Mutex
	l  []string
}

func (h *heardLog) add(s string) { h.mu.Lock(); h.l = append(h.l, s); h.mu.Unlock() }
func (h *heardLog) all() []string {
	h.mu.Lock()
	defer h.mu.Unlock()
	return append([]string(nil), h.l...)
}

func watchEnv(t *testing.T) (*env, *vis, *heardLog) {
	e := newEnv(t)
	e.s.Camera = func(stop <-chan struct{}, on func([]byte)) error {
		on([]byte{0xff, 0xd8, 0xff, 0xd9})
		<-stop
		return nil
	}
	ws, _ := watch.Open(t.TempDir())
	e.s.EnableWatch(ws)
	vs := newVis(t)
	c := watch.Default()
	c.On, c.Provider, c.URL, c.Model = true, watch.OpenAI, vs.srv.URL, "vl"
	if err := ws.SetConfig(c); err != nil {
		t.Fatal(err)
	}
	heard := &heardLog{}
	hook := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := io.ReadAll(r.Body)
		heard.add(string(b))
	}))
	t.Cleanup(hook.Close)
	e.s.Alerts = notify.New("", hook.URL, "P1S")
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","subtask_name":"Benchy","mc_percent":40,"layer_num":20,"total_layer_num":50}}`))
	return e, vs, heard
}

func (e *env) get(path, hdr string) (int, string) {
	r := httptest.NewRequest("GET", path, nil)
	if hdr != "" {
		r.Header.Set("Authorization", hdr)
	}
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, r)
	return w.Code, w.Body.String()
}

func TestWatchSettingsKeepTheKeyPrivateAndNeedConfirmationForAutoPause(t *testing.T) {
	e, _, _ := watchEnv(t)
	if code, b := e.post("/api/watch", `{"key":"sk-secret-123","minutes":5}`); code != 204 {
		t.Fatalf("save: %d %s", code, b)
	}
	code, b := e.get("/api/watch", "")
	if code != 200 || strings.Contains(b, "sk-secret-123") || !strings.Contains(b, `"hasKey":true`) || !strings.Contains(b, `"minutes":5`) {
		t.Fatalf("GET: %d %s", code, b)
	}
	if e.s.pw.store.Key() != "sk-secret-123" {
		t.Fatal("key not stored")
	}
	if code, _ := e.post("/api/watch", `{"autoPause":true}`); code != 400 {
		t.Fatalf("auto-pause turned on without the confirmation text: %d", code)
	}
	if e.s.pw.store.Config().AutoPause {
		t.Fatal("auto-pause is on")
	}
	if code, _ := e.post("/api/watch", `{"autoPause":true,"confirm":"Pause my prints"}`); code != 204 || !e.s.pw.store.Config().AutoPause {
		t.Fatalf("auto-pause did not turn on with the text: %d", code)
	}
	if code, _ := e.post("/api/watch", `{"autoPause":true}`); code != 204 {
		t.Fatal("saving other settings while it is already on should not ask again")
	}
	if code, _ := e.post("/api/watch", `{"url":"ftp://x"}`); code != 400 {
		t.Fatal("a bad address was accepted")
	}
	if code, _ := e.post("/api/watch", `{"key":""}`); code != 204 || e.s.pw.store.Key() != "" {
		t.Fatal("key not removed")
	}
}

func TestWatchAlertsOnlyAfterTwoFailingAnswersAndSendsFrameAndReason(t *testing.T) {
	e, vs, heard := watchEnv(t)
	e.s.pw.store.SetKey("k-1")
	vs.reply.Store(`{"status":"failing","problem":"spaghetti","confidence":0.95,"reason":"Loose filament is tangled around the nozzle."}`)
	if _, err := e.s.watchOnce(context.Background(), false); err != nil {
		t.Fatal(err)
	}
	time.Sleep(100 * time.Millisecond)
	if len(heard.all()) != 0 {
		t.Fatalf("one failing answer alerted: %v", heard.all())
	}
	if vs.key.Load() != "Bearer k-1" {
		t.Fatalf("key: %v", vs.key.Load())
	}
	e.s.watchOnce(context.Background(), false)
	time.Sleep(300 * time.Millisecond)
	if len(heard.all()) != 1 || !strings.Contains((heard.all())[0], `"event":"watch"`) || !strings.Contains((heard.all())[0], "Loose filament is tangled around the nozzle.") || !strings.Contains((heard.all())[0], "Benchy") {
		t.Fatalf("after two failing answers: %v", heard.all())
	}
	m := firstEvent(t, e)
	w := m["watch"].(map[string]any)
	if w["on"] != true || w["status"] != "failing" || w["problem"] != "spaghetti" || w["alert"] != "failing" || w["alertAt"].(float64) == 0 {
		t.Fatalf("state event watch: %v", w)
	}
	if code, b := e.get("/api/watch/frame", ""); code != 200 || len(b) != 4 {
		t.Fatalf("alert frame: %d %d", code, len(b))
	}
	_, hist := e.get("/api/watch/history", "")
	var vs2 []watch.Verdict
	json.Unmarshal([]byte(hist), &vs2)
	if len(vs2) != 2 || vs2[1].Alerted != true || vs2[0].Alerted || vs2[0].Percent != 40 || vs2[0].Layer != 20 {
		t.Fatalf("history: %+v", vs2)
	}
	if e.p.count() != 0 {
		t.Fatal("a command was sent to the printer with auto-pause off")
	}
}

func TestWatchTestRouteSaysWhatWentWrong(t *testing.T) {
	e, vs, _ := watchEnv(t)
	code, b := e.post("/api/watch/test", `{}`)
	if code != 200 || !strings.Contains(b, `"status":"ok"`) {
		t.Fatalf("ok: %d %s", code, b)
	}
	for reply, want := range map[string]string{"!401": "refused the key", "!500": "500", "just words": "did not answer in the form"} {
		vs.reply.Store(reply)
		code, b = e.post("/api/watch/test", `{}`)
		if code != 502 || !strings.Contains(b, want) {
			t.Fatalf("%s: %d %s", reply, code, b)
		}
	}
}

func TestWatchTickLooksOnlyWhenDue(t *testing.T) {
	e, vs, _ := watchEnv(t)
	now := time.Now()
	e.s.watchTick(now)
	waitFor(t, func() bool { return vs.calls.Load() == 1 })
	e.s.watchTick(now.Add(time.Minute)) // not due yet: the default is every 3 minutes
	time.Sleep(200 * time.Millisecond)
	if vs.calls.Load() != 1 {
		t.Fatal("looked again too soon")
	}
	e.s.watchTick(now.Add(4 * time.Minute))
	waitFor(t, func() bool { return vs.calls.Load() == 2 })
	e.st.Apply([]byte(`{"print":{"gcode_state":"FINISH"}}`))
	e.s.watchTick(now.Add(5 * time.Minute)) // the print just ended: one last look, even though it is not due
	waitFor(t, func() bool { return vs.calls.Load() == 3 })
	e.s.watchTick(now.Add(20 * time.Minute))
	time.Sleep(200 * time.Millisecond)
	if vs.calls.Load() != 3 {
		t.Fatal("kept looking after the last look")
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"IDLE"}}`))
	e.s.watchTick(now.Add(30 * time.Minute))
	c := e.s.pw.store.Config()
	c.On = false
	e.s.pw.store.SetConfig(c)
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING"}}`))
	e.s.watchTick(now.Add(60 * time.Minute))
	time.Sleep(200 * time.Millisecond)
	if vs.calls.Load() != 3 {
		t.Fatal("looked while switched off or idle")
	}
}

func waitFor(t *testing.T, f func() bool) {
	t.Helper()
	for i := 0; i < 100; i++ {
		if f() {
			return
		}
		time.Sleep(30 * time.Millisecond)
	}
	t.Fatal("timed out")
}

func TestAutoPauseSendsOnlyPauseAndOnlyWhenOn(t *testing.T) {
	e, vs, _ := watchEnv(t)
	vs.reply.Store(`{"status":"failing","problem":"detached","confidence":0.9,"reason":"The part came off the plate."}`)
	c := e.s.pw.store.Config()
	c.AutoPause = true
	e.s.pw.store.SetConfig(c)
	e.s.watchOnce(context.Background(), false)
	if e.p.count() != 0 {
		t.Fatal("paused after one failing answer")
	}
	e.s.watchOnce(context.Background(), false)
	if e.p.count() != 1 || !strings.Contains(string(e.p.got[0]), "pause") {
		t.Fatalf("expected one pause command, got %d", e.p.count())
	}
}

func TestMissingPlatePausesOnlyAtTheStartOfAPrint(t *testing.T) {
	reply := `{"status":"warning","problem":"plate-missing","confidence":0.8,"reason":"The bare bed shows."}`
	start := `{"print":{"gcode_state":"RUNNING","subtask_name":"Benchy","mc_percent":0,"layer_num":1,"total_layer_num":50}}`
	look := func(e *env, vs *vis) {
		vs.reply.Store(reply)
		e.s.watchOnce(context.Background(), false)
		e.s.watchOnce(context.Background(), false)
	}
	e, vs, _ := watchEnv(t)
	e.st.Apply([]byte(start))
	vs.reply.Store(reply)
	e.s.watchOnce(context.Background(), false)
	if e.p.count() != 0 {
		t.Fatal("paused after one look")
	}
	e.s.watchOnce(context.Background(), false)
	if e.p.count() != 1 || !strings.Contains(string(e.p.got[0]), "pause") {
		t.Fatalf("a missing plate at the start must pause the print: %d commands", e.p.count())
	}
	mid, vs2, _ := watchEnv(t) // layer 20 of 50: not the start
	look(mid, vs2)
	if mid.p.count() != 0 {
		t.Fatal("a missing plate mid-print only alerts; it never pauses")
	}
	off, vs3, _ := watchEnv(t)
	off.st.Apply([]byte(start))
	c := off.s.pw.store.Config()
	c.NoPlateGuard = true
	off.s.pw.store.SetConfig(c)
	look(off, vs3)
	if off.p.count() != 0 {
		t.Fatal("the guard is off: no pause")
	}
}

func (r *rec) count() int { r.mu.Lock(); defer r.mu.Unlock(); return len(r.got) }

func (e *env) rpc(token, body string) (int, map[string]any) {
	r := httptest.NewRequest("POST", "/mcp", strings.NewReader(body))
	if token != "" {
		r.Header.Set("Authorization", "Bearer "+token)
	}
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, r)
	var m map[string]any
	json.Unmarshal(w.Body.Bytes(), &m)
	return w.Code, m
}

func TestMCPTools(t *testing.T) {
	e, _, heard := watchEnv(t)
	tok := e.s.pw.store.Token()
	if code, _ := e.rpc("pdy_wrong", `{"jsonrpc":"2.0","id":1,"method":"ping"}`); code != 401 {
		t.Fatalf("a wrong token: %d", code)
	}
	code, m := e.rpc(tok, `{"jsonrpc":"2.0","id":1,"method":"initialize","params":{}}`)
	if code != 200 || m["result"].(map[string]any)["serverInfo"].(map[string]any)["name"] != "paddy" {
		t.Fatalf("initialize: %d %v", code, m)
	}
	if code, _ := e.rpc(tok, `{"jsonrpc":"2.0","method":"notifications/initialized"}`); code != 202 {
		t.Fatalf("a notification should be accepted with 202: %d", code)
	}
	names := func() string {
		_, m := e.rpc(tok, `{"jsonrpc":"2.0","id":2,"method":"tools/list"}`)
		var n []string
		for _, x := range m["result"].(map[string]any)["tools"].([]any) {
			n = append(n, x.(map[string]any)["name"].(string))
		}
		return strings.Join(n, ",")
	}
	if got := names(); got != "get_status,get_camera_frame,get_model_picture,get_print_watch_history,report_verdict" {
		t.Fatalf("tools with auto-pause off: %s", got)
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"pause_print","arguments":{"reason":"x"}}}`)
	if m["error"] == nil {
		t.Fatalf("pause_print is callable while it is not listed: %v", m)
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"get_camera_frame"}}`)
	c := m["result"].(map[string]any)["content"].([]any)[0].(map[string]any)
	if c["type"] != "image" || c["mimeType"] != "image/jpeg" || c["data"] == "" {
		t.Fatalf("camera frame: %v", c)
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"get_status"}}`)
	if s := m["result"].(map[string]any)["content"].([]any)[0].(map[string]any)["text"].(string); !strings.Contains(s, "Benchy") || !strings.Contains(s, `"phase": "printing"`) {
		t.Fatalf("status: %s", s)
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"get_model_picture"}}`)
	if m["result"].(map[string]any)["isError"] != true {
		t.Fatalf("no print file: should be a tool error: %v", m)
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"report_verdict","arguments":{"status":"failing","problem":"blob","confidence":0.86,"reason":"A lump of filament is on the nozzle."}}}`)
	time.Sleep(300 * time.Millisecond)
	if len(heard.all()) != 0 {
		t.Fatalf("one outside verdict must not alert: %v", heard.all())
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"report_verdict","arguments":{"status":"failing","problem":"blob","confidence":0.86,"reason":"A lump of filament is on the nozzle."}}}`)
	time.Sleep(300 * time.Millisecond)
	if m["result"].(map[string]any)["isError"] == true || len(heard.all()) != 1 || !strings.Contains((heard.all())[0], "A lump of filament is on the nozzle.") {
		t.Fatalf("two agreeing outside verdicts should alert: %v %v", m, heard.all())
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"report_verdict","arguments":{"status":"great","reason":"x"}}}`)
	if m["result"].(map[string]any)["isError"] != true {
		t.Fatal("a bad status was accepted")
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"get_print_watch_history"}}`)
	if s := m["result"].(map[string]any)["content"].([]any)[0].(map[string]any)["text"].(string); !strings.Contains(s, `"source": "agent"`) {
		t.Fatalf("history: %s", s)
	}
	// With auto-pause on the tool is listed and sends exactly one pause.
	cfg := e.s.pw.store.Config()
	cfg.AutoPause = true
	e.s.pw.store.SetConfig(cfg)
	if !strings.HasSuffix(names(), ",pause_print") {
		t.Fatal("pause_print not listed with auto-pause on")
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"pause_print","arguments":{"reason":"spaghetti"}}}`)
	if m["result"].(map[string]any)["isError"] == true || e.p.count() != 1 {
		t.Fatalf("pause: %v %d", m, e.p.count())
	}
	// Another site cannot drive it from a browser, even with a token.
	r := httptest.NewRequest("POST", "/mcp", strings.NewReader(`{"jsonrpc":"2.0","id":1,"method":"ping"}`))
	r.Header.Set("Authorization", "Bearer "+tok)
	r.Header.Set("Origin", "https://evil.example")
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, r)
	if w.Code != 403 {
		t.Fatalf("foreign Origin: %d", w.Code)
	}
	if code, _ := e.get("/mcp", tok); code != 405 {
		t.Fatalf("GET /mcp: %d", code)
	}
}

func TestOneSuspiciousPictureIsNeverAnAlert(t *testing.T) {
	e, vs, heard := watchEnv(t)
	vs.reply.Store(`{"status":"warning","problem":"blob","confidence":0.86,"reason":"A lump on the nozzle."}`)
	if _, err := e.s.watchOnce(context.Background(), false); err != nil {
		t.Fatal(err)
	}
	time.Sleep(200 * time.Millisecond)
	if len(heard.all()) != 0 {
		t.Fatalf("one picture raised an alert: %v", heard.all())
	}
	if w := e.s.watchInfo(); w.Status != "ok" || w.Problem != "none" || !w.Checking || w.AlertAt != 0 {
		t.Fatalf("the screens show only the quiet checking state: %+v", w)
	}
	if h := e.s.pw.store.History(); len(h) == 0 || h[len(h)-1].Confirmed || h[len(h)-1].Frames != 1 || h[len(h)-1].Votes != 1 {
		t.Fatalf("the history keeps it as unconfirmed evidence: %+v", h)
	}
	// the re-check sends both pictures; a second agreeing verdict is a warning
	if _, err := e.s.watchOnce(context.Background(), false); err != nil {
		t.Fatal(err)
	}
	waitFor(t, func() bool { return len(heard.all()) == 1 })
	w := e.s.watchInfo()
	if w.Status != "warning" || w.Alert != "warning" || w.Checking || w.Votes != 2 {
		t.Fatalf("two agreeing pictures make a warning: %+v", w)
	}
	if h := e.s.pw.store.History(); !h[len(h)-1].Confirmed || h[len(h)-1].Frames != 2 {
		t.Fatalf("the second look compared two pictures: %+v", h[len(h)-1])
	}
	// a verdict that flips back to ok clears everything
	vs.reply.Store(`{"status":"ok","problem":"none","confidence":0.9,"reason":"Looks normal."}`)
	if _, err := e.s.watchOnce(context.Background(), false); err != nil {
		t.Fatal(err)
	}
	if w = e.s.watchInfo(); w.Status != "ok" || w.Checking {
		t.Fatalf("an ok clears the pending state: %+v", w)
	}
}

func testJPEG(t *testing.T, f func(x, y int) uint8) []byte {
	t.Helper()
	img := image.NewGray(image.Rect(0, 0, 160, 90))
	for y := 0; y < 90; y++ {
		for x := 0; x < 160; x++ {
			img.SetGray(x, y, color.Gray{Y: f(x, y)})
		}
	}
	var b bytes.Buffer
	if err := jpeg.Encode(&b, img, &jpeg.Options{Quality: 90}); err != nil {
		t.Fatal(err)
	}
	return b.Bytes()
}

func detail(x, y int) uint8 {
	if (x/2+y/2)%2 == 0 {
		return 200
	}
	return 60
}

func TestSmearedAndDarkPicturesAreCameraAndLightFindingsNotPrintAlerts(t *testing.T) {
	watchRetakeWait = time.Millisecond
	e, vs, heard := watchEnv(t)
	frame := testJPEG(t, func(x, y int) uint8 { return 128 }) // smeared all over
	e.s.Camera = func(stop <-chan struct{}, on func([]byte)) error { on(frame); <-stop; return nil }
	calls := vs.calls.Load()
	for i := 0; i < 3; i++ {
		v, err := e.s.watchOnce(context.Background(), false)
		if err != nil || v.Class != watch.ClassCamera || v.Problem != "blur" || v.Source != "check" {
			t.Fatalf("a smeared picture is a camera look: %+v %v", v, err)
		}
	}
	if vs.calls.Load() != calls {
		t.Fatal("a picture that cannot be judged must not be sent to the model")
	}
	time.Sleep(150 * time.Millisecond)
	if len(heard.all()) != 0 {
		t.Fatalf("a camera problem is never a print alert: %v", heard.all())
	}
	if cam, _ := e.s.pw.tr.Findings(); !cam {
		t.Fatal("three smeared looks in a row make a camera finding")
	}
	rows := e.s.healthRows(time.Now())
	found := false
	for _, r := range rows {
		if r.ID == "ai" && r.Title == "Can't see the part" {
			found = true
		}
	}
	if !found {
		t.Fatalf("the Health page needs its amber row: %+v", rows)
	}
	dark := testJPEG(t, func(x, y int) uint8 { return 3 })
	e.s.Camera = func(stop <-chan struct{}, on func([]byte)) error { on(dark); <-stop; return nil }
	e.s.mu.Lock()
	e.s.frame = dark
	e.s.mu.Unlock()
	e.s.pw.tr = watch.Tracker{}
	for i := 0; i < 3; i++ {
		if v, _ := e.s.watchOnce(context.Background(), false); v.Class != watch.ClassLight {
			t.Fatalf("a dark picture is a light look: %+v", v)
		}
	}
	if _, light := e.s.pw.tr.Findings(); !light {
		t.Fatal("three dark looks in a row make a light finding")
	}
}

func TestABlurredToolheadOverASharpPartIsJudgedNormally(t *testing.T) {
	watchRetakeWait = time.Millisecond
	e, vs, heard := watchEnv(t)
	head := testJPEG(t, func(x, y int) uint8 { // the top third (the moving toolhead) smeared, the part sharp
		if y < 30 {
			return 128
		}
		return detail(x, y)
	})
	e.s.Camera = func(stop <-chan struct{}, on func([]byte)) error { on(head); <-stop; return nil }
	e.s.mu.Lock()
	e.s.frame = head
	e.s.mu.Unlock()
	vs.reply.Store(`{"status":"ok","class":"print","problem":"none","confidence":0.9,"reason":"The part is intact."}`)
	calls := vs.calls.Load()
	v, err := e.s.watchOnce(context.Background(), false)
	if err != nil || v.Status != "ok" || vs.calls.Load() != calls+1 {
		t.Fatalf("a blurred toolhead must not cause a retake or an unclear look: %+v %v", v, err)
	}
	// the live false positive: the model says warning while its own words say the part is fine
	vs.reply.Store(`{"status":"warning","class":"print","problem":"other","confidence":0.7,"reason":"Motion blur makes it hard to confirm, but the object appears mostly intact and not detached."}`)
	for i := 0; i < 3; i++ {
		v, _ = e.s.watchOnce(context.Background(), false)
		if v.Status != "ok" || v.Class != watch.ClassUnclear {
			t.Fatalf("a warning that contradicts itself is downgraded to unclear: %+v", v)
		}
	}
	time.Sleep(150 * time.Millisecond)
	if len(heard.all()) != 0 {
		t.Fatalf("nothing may be raised: %v", heard.all())
	}
	if w := e.s.watchInfo(); w.Status != "ok" {
		t.Fatalf("the icon stays on the last real state: %+v", w)
	}
}

func (e *env) lightCmds() (on, off int) {
	e.p.mu.Lock()
	defer e.p.mu.Unlock()
	for _, b := range e.p.got {
		if strings.Contains(string(b), `"led_mode":"on"`) {
			on++
		}
		if strings.Contains(string(b), `"led_mode":"off"`) {
			off++
		}
	}
	return
}

func TestAIWatchManagesTheLightAndRestoresItOnlyIfItTurnedItOn(t *testing.T) {
	watchRetakeWait = time.Millisecond
	e, _, _ := watchEnv(t) // a recording printer: nothing here reaches a real one
	dark := testJPEG(t, func(x, y int) uint8 { return 3 })
	e.s.Camera = func(stop <-chan struct{}, on func([]byte)) error { on(dark); <-stop; return nil }
	e.s.mu.Lock()
	e.s.frame = dark
	e.s.mu.Unlock()
	now := time.Now()
	// too dark and the light is off: AI Watch turns it on, once
	if _, err := e.s.watchOnce(context.Background(), false); err != nil {
		t.Fatal(err)
	}
	e.s.watchLight(now)
	e.s.watchLight(now.Add(time.Second))
	if on, _ := e.lightCmds(); on != 1 {
		t.Fatalf("the light must be turned on once: %d", on)
	}
	if w := e.s.watchInfo(); !w.LightAuto {
		t.Fatal("the light chip needs its auto mark while AI Watch owns the light")
	}
	// the print ends: AI Watch lets go; the usual idle timeout (lightoff.go) turns the light off, the same as for a light a person turned on
	e.st.Apply([]byte(`{"print":{"gcode_state":"FINISH","lights_report":[{"node":"chamber_light","mode":"on"}]}}`))
	e.s.watchLight(now.Add(time.Minute))
	if _, off := e.lightCmds(); off != 0 {
		t.Fatalf("AI Watch itself sends no off command: %d", off)
	}
	if w := e.s.watchInfo(); w.LightAuto {
		t.Fatal("the auto mark goes when the print ends")
	}
}

func TestAIWatchNeverTouchesALightThatWasAlreadyOnOrIsTurnedOffByAPerson(t *testing.T) {
	watchRetakeWait = time.Millisecond
	e, _, _ := watchEnv(t)
	dark := testJPEG(t, func(x, y int) uint8 { return 3 })
	e.s.Camera = func(stop <-chan struct{}, on func([]byte)) error { on(dark); <-stop; return nil }
	e.s.mu.Lock()
	e.s.frame = dark
	e.s.mu.Unlock()
	now := time.Now()
	// the light is already on: nothing is sent, and nothing is turned off afterward
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","lights_report":[{"node":"chamber_light","mode":"on"}]}}`))
	e.s.watchOnce(context.Background(), false)
	e.s.watchLight(now)
	e.st.Apply([]byte(`{"print":{"gcode_state":"FINISH"}}`))
	e.s.watchLight(now.Add(time.Minute))
	if on, off := e.lightCmds(); on != 0 || off != 0 {
		t.Fatalf("a light that was already on is left alone: on %d off %d", on, off)
	}
	// a person turns it off after AI Watch turned it on: AI Watch stops for this print and Health says so
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","lights_report":[{"node":"chamber_light","mode":"off"}]}}`))
	e.s.watchOnce(context.Background(), false)
	e.s.watchLight(now.Add(2 * time.Minute))
	if on, _ := e.lightCmds(); on != 1 {
		t.Fatalf("turned on once: %d", on)
	}
	e.s.watchLight(now.Add(3 * time.Minute)) // still off after 20 s: a person did it
	e.s.watchLight(now.Add(4 * time.Minute))
	if on, _ := e.lightCmds(); on != 1 {
		t.Fatalf("after a person turned it off AI Watch must not turn it on again: %d", on)
	}
	found := false
	for _, r := range e.s.healthRows(now) {
		if r.Title == "Light is off" {
			found = true
		}
	}
	if !found {
		t.Fatal("Health needs the amber row Light is off, AI Watch cannot see")
	}
}

func TestSharedAlertDestinationCanBeTested(t *testing.T) {
	var got string
	hook := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := io.ReadAll(r.Body)
		got = string(b)
	}))
	t.Cleanup(hook.Close)
	ps, _ := people.Open(t.TempDir(), "")
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.People, s.Alerts = ps, notify.New("", "", "P1S")
	post := func() int {
		w := httptest.NewRecorder()
		s.Handler().ServeHTTP(w, httptest.NewRequest("POST", "/api/alerts/test-shared", strings.NewReader("{}")))
		return w.Code
	}
	if c := post(); c != 400 {
		t.Fatalf("with no shared address the test must say so, got %d", c)
	}
	s.Alerts.BarkURL = hook.URL + "/notify"
	if c := post(); c != 204 || !strings.Contains(got, "Paddy") || !strings.Contains(got, `"level":"passive"`) {
		t.Fatalf("test alert: %d %q", c, got)
	}
	if d := s.Alerts.Destination(); d != "Bark" {
		t.Fatalf("destination %q", d)
	}
}
