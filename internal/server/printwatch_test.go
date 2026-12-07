package server

import (
	"context"
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"sync"
	"sync/atomic"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/notify"
	"github.com/JesseWebDotCom/paddy/internal/watch"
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

// watchEnv is a server with Print watch pointed at a fake vision server, a camera that gives one picture, and a webhook that hears alerts.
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
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"report_verdict","arguments":{"status":"failing","problem":"blob","confidence":0.8,"reason":"A lump of filament is on the nozzle."}}}`)
	time.Sleep(300 * time.Millisecond)
	if len(heard.all()) != 0 {
		t.Fatalf("one outside verdict must not alert: %v", heard.all())
	}
	_, m = e.rpc(tok, `{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"report_verdict","arguments":{"status":"failing","problem":"blob","confidence":0.8,"reason":"A lump of filament is on the nozzle."}}}`)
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
	vs.reply.Store(`{"status":"warning","problem":"blob","confidence":0.7,"reason":"A lump on the nozzle."}`)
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
