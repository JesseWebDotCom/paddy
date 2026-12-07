package watch

import (
	"bytes"
	"context"
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"strings"
	"testing"
	"time"
)

var jpg = []byte{0xff, 0xd8, 0xff, 0xd9}

func in() Input {
	return Input{Frame: jpg, Plate: []byte{0x89, 'P', 'N', 'G'}, Job: "Benchy", Filaments: []string{"PLA #E24B4B"}, Layer: 10, Layers: 100, Percent: 10}
}

// fake is a vision server: it answers what reply says, and records what it was sent.
func fake(t *testing.T, status int, reply string, got *map[string]any, auth *string) *httptest.Server {
	return httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if auth != nil {
			*auth = r.Header.Get("Authorization") + r.Header.Get("x-api-key")
		}
		if got != nil {
			b, _ := io.ReadAll(r.Body)
			json.Unmarshal(b, got)
		}
		w.WriteHeader(status)
		io.WriteString(w, reply)
	}))
}

func chat(text string) string {
	b, _ := json.Marshal(map[string]any{"choices": []any{map[string]any{"message": map[string]any{"content": text}}}})
	return string(b)
}

func cfg(url string) Config {
	c := Default()
	c.Provider, c.URL, c.Model = OpenAI, url, "vl"
	return c
}

func TestOKAndFailingVerdicts(t *testing.T) {
	var sent map[string]any
	var auth string
	s := fake(t, 200, chat(`{"status":"ok","problem":"none","confidence":0.9,"reason":"The part looks normal."}`), &sent, &auth)
	defer s.Close()
	v, err := Ask(context.Background(), nil, cfg(s.URL), "k123", in())
	if err != nil || v.Status != "ok" || v.Problem != "none" || v.Job != "Benchy" || v.Source != "model" {
		t.Fatalf("ok: %+v %v", v, err)
	}
	if auth != "Bearer k123" {
		t.Fatalf("key not sent as a bearer token: %q", auth)
	}
	msgs := sent["messages"].([]any)
	user := msgs[1].(map[string]any)["content"].([]any)
	if len(user) != 3 || !strings.HasPrefix(user[1].(map[string]any)["image_url"].(map[string]any)["url"].(string), "data:image/jpeg;base64,") {
		t.Fatalf("the camera frame was not sent as an image_url data URI: %v", user)
	}
	if !strings.HasPrefix(user[2].(map[string]any)["image_url"].(map[string]any)["url"].(string), "data:image/png;base64,") {
		t.Fatal("the plate picture was not sent")
	}
	if txt := user[0].(map[string]any)["text"].(string); !strings.Contains(txt, "Benchy") || !strings.Contains(txt, "layer 10 of 100") || !strings.Contains(txt, "PLA #E24B4B") {
		t.Fatalf("job, layer or filament missing from the note: %s", txt)
	}
	if !strings.Contains(msgs[0].(map[string]any)["content"].(string), "spaghetti") {
		t.Fatal("the fixed prompt was not sent")
	}

	f := fake(t, 200, chat("```json\n{\"status\":\"FAILING\",\"problem\":\"spaghetti\",\"confidence\":7,\"reason\":\"Loose  filament\\nis tangled.\"}\n```"), nil, nil)
	defer f.Close()
	v, err = Ask(context.Background(), nil, cfg(f.URL+"/v1"), "", in())
	if err != nil || v.Status != "failing" || v.Problem != "spaghetti" || v.Confidence != 1 || v.Reason != "Loose filament is tangled." {
		t.Fatalf("failing in a fence: %+v %v", v, err)
	}
}

func TestBadAnswers(t *testing.T) {
	for name, tc := range map[string]struct {
		status int
		body   string
		want   error
	}{
		"malformed":    {200, chat("I think the print looks fine."), ErrForm},
		"badjson":      {200, chat(`{"status": ok`), ErrForm},
		"badstatus":    {200, chat(`{"status":"great","problem":"none"}`), ErrForm},
		"notopenai":    {200, `{"nope":1}`, ErrForm},
		"unauthorised": {401, `{"error":"no"}`, ErrAuth},
		"forbidden":    {403, ``, ErrAuth},
	} {
		s := fake(t, tc.status, tc.body, nil, nil)
		_, err := Ask(context.Background(), nil, cfg(s.URL), "secret-key-xyz", in())
		s.Close()
		if err != tc.want {
			t.Errorf("%s: got %v, want %v", name, err, tc.want)
		}
		if err != nil && strings.Contains(err.Error(), "secret-key-xyz") {
			t.Errorf("%s: the key is in the error", name)
		}
	}
	s := fake(t, 500, "boom", nil, nil)
	defer s.Close()
	if _, err := Ask(context.Background(), nil, cfg(s.URL), "", in()); err == nil || !strings.Contains(err.Error(), "500") {
		t.Fatalf("a 500 should say so: %v", err)
	}
	if _, err := Ask(context.Background(), nil, cfg(s.URL), "", Input{}); err == nil {
		t.Fatal("no frame should be an error")
	}
	if _, err := Ask(context.Background(), nil, cfg("http://127.0.0.1:1"), "", in()); err == nil || !strings.Contains(err.Error(), "Could not reach") {
		t.Fatalf("unreachable: %v", err)
	}
}

func TestTimeout(t *testing.T) {
	old := Timeout
	Timeout = 150 * time.Millisecond
	defer func() { Timeout = old }()
	s := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { time.Sleep(2 * time.Second) }))
	defer s.Close()
	if _, err := Ask(context.Background(), nil, cfg(s.URL), "", in()); err != ErrTimeout {
		t.Fatalf("a slow server should time out: %v", err)
	}
}

func TestAnthropicShape(t *testing.T) {
	var sent map[string]any
	var auth string
	body := `{"content":[{"type":"text","text":"{\"status\":\"warning\",\"problem\":\"blob\",\"confidence\":0.6,\"reason\":\"A lump on the nozzle.\"}"}]}`
	s := fake(t, 200, body, &sent, &auth)
	defer s.Close()
	c := Default()
	c.Provider, c.URL, c.Model = Anthropic, s.URL, "claude-x"
	v, err := Ask(context.Background(), nil, c, "ak", in())
	if err != nil || v.Status != "warning" || v.Problem != "blob" {
		t.Fatalf("%+v %v", v, err)
	}
	if auth != "ak" {
		t.Fatalf("x-api-key not sent: %q", auth)
	}
	p := sent["messages"].([]any)[0].(map[string]any)["content"].([]any)
	if p[0].(map[string]any)["type"] != "image" || p[0].(map[string]any)["source"].(map[string]any)["media_type"] != "image/jpeg" || sent["system"] == nil {
		t.Fatalf("not the Messages shape: %v", sent)
	}
}

func TestEndpointAndConfig(t *testing.T) {
	for in, want := range map[string]string{
		"http://h:8770":                "http://h:8770/v1/chat/completions",
		"http://h:11434/v1/":           "http://h:11434/v1/chat/completions",
		"http://h/v1/chat/completions": "http://h/v1/chat/completions",
	} {
		c := Default()
		c.URL = in
		if got := c.Endpoint(); got != want {
			t.Errorf("%s: %s", in, got)
		}
	}
	for _, bad := range []Config{{Provider: "x", URL: "http://a", Model: "m", Minutes: 3}, {Provider: OpenAI, URL: "ftp://a", Model: "m", Minutes: 3}, {Provider: OpenAI, URL: "http://a", Model: "", Minutes: 3}, {Provider: OpenAI, URL: "http://a", Model: "m", Minutes: 0}, {Provider: OpenAI, URL: "http://u:p@a", Model: "m", Minutes: 3}} {
		if _, err := bad.Clean(); err == nil {
			t.Errorf("accepted %+v", bad)
		}
	}
	d := Default()
	if d.On || d.URL != "http://127.0.0.1:8770" || d.Model != "vision" || d.Minutes != 3 || d.AutoPause {
		t.Fatalf("first run: %+v", d)
	}
}

func TestTrackerNeedsAgreement(t *testing.T) {
	var tr Tracker
	at := int64(1000)
	v := func(s, p string) Verdict {
		at += 12
		return Verdict{Job: "J", Status: s, Problem: p, Source: "model", At: at}
	}
	d := tr.Observe(v("failing", "spaghetti"), "warning")
	if d.Alert || !d.Pending || d.Level != 0 || d.Recheck != RecheckAfter || d.Votes != 1 {
		t.Fatalf("a single suspicious picture must stay unconfirmed and ask for a re-check: %+v", d)
	}
	if tr.Confirmed() != 0 {
		t.Fatal("nothing is confirmed after one picture")
	}
	d = tr.Observe(v("warning", "spaghetti"), "warning")
	if !d.Alert || d.Level != 1 || d.Pending {
		t.Fatalf("two agreeing verdicts make a warning: %+v", d)
	}
	if d = tr.Observe(v("warning", "spaghetti"), "warning"); d.Alert {
		t.Fatal("the same trouble alerted again")
	}
	if tr.Observe(v("ok", "none"), "warning"); tr.Confirmed() != 0 {
		t.Fatal("an ok clears the state")
	}
	if d = tr.Observe(v("warning", "blob"), "warning"); d.Alert || !d.Pending {
		t.Fatalf("a first verdict after an ok is unconfirmed again: %+v", d)
	}
	if d = tr.Observe(v("warning", "detached"), "warning"); d.Alert || d.Votes != 1 {
		t.Fatalf("two different kinds of problem do not agree: %+v", d)
	}
}

func TestFlipBackToOKClearsThePendingState(t *testing.T) {
	var tr Tracker
	tr.Observe(Verdict{Job: "J", Status: "warning", Problem: "blob", At: 1000}, "warning")
	d := tr.Observe(Verdict{Job: "J", Status: "ok", Problem: "none", At: 1012}, "warning")
	if d.Pending || d.Alert || d.Votes != 0 {
		t.Fatalf("%+v", d)
	}
	if d = tr.Observe(Verdict{Job: "J", Status: "warning", Problem: "blob", At: 1100}, "warning"); d.Alert {
		t.Fatal("after the flip back the count starts over")
	}
}

func TestErrorNeedsThreeOrTwoSure(t *testing.T) {
	var tr Tracker
	f := func(at int64, conf float64) Verdict {
		return Verdict{Job: "J", Status: "failing", Problem: "spaghetti", Confidence: conf, At: at}
	}
	tr.Observe(f(1000, 0.7), "warning")
	d := tr.Observe(f(1100, 0.7), "warning")
	if d.Level != 1 || !d.Alert || d.Need != ErrorVerdicts || d.Recheck == 0 {
		t.Fatalf("two failing verdicts are a warning, with a re-check to settle it: %+v", d)
	}
	if d = tr.Observe(f(1200, 0.7), "warning"); d.Level != 2 || !d.Alert {
		t.Fatalf("three agreeing failing verdicts within 10 minutes are an error: %+v", d)
	}
	var t2 Tracker
	t2.Observe(f(1000, 0.95), "warning")
	if d = t2.Observe(f(1012, 0.92), "warning"); d.Level != 2 {
		t.Fatalf("two failing verdicts, both at least 90 percent sure, are an error: %+v", d)
	}
	var t3 Tracker
	t3.Observe(f(1000, 0.7), "warning")
	t3.Observe(f(1100, 0.7), "warning")
	if d = t3.Observe(f(1000+601+100, 0.7), "warning"); d.Level == 2 {
		t.Fatal("verdicts more than 10 minutes apart do not add up to an error")
	}
	var t4 Tracker
	if d = t4.Observe(Verdict{Job: "J", Status: "warning", Problem: "blob", At: 1}, "failing"); d.Alert {
		t.Fatal("a warning alerted with the threshold at failing")
	}
	if d = t4.Observe(Verdict{Job: "K", Status: "warning", Problem: "blob", At: 2}, "warning"); d.Alert || !d.Pending {
		t.Fatal("a new job starts clean, with one unconfirmed verdict")
	}
}

func TestOutsideVerdictsCountAsOneEach(t *testing.T) {
	var tr Tracker
	a := Verdict{Job: "J", Status: "failing", Problem: "spaghetti", Source: "agent", At: 1000}
	if d := tr.Observe(a, "failing"); d.Alert || !d.Pending {
		t.Fatalf("an outside program's single failing verdict must not alert: %+v", d)
	}
	a.At = 1100
	if d := tr.Observe(a, "failing"); d.Alert && d.Level == 2 {
		t.Fatalf("two outside verdicts are a warning at most: %+v", d)
	}
}

func TestStoreSecretsAndHistory(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	if s.Config().On {
		t.Fatal("on by default")
	}
	c := Default()
	c.On, c.Minutes = true, 5
	if err := s.SetConfig(c); err != nil {
		t.Fatal(err)
	}
	s.SetKey("abc")
	tok := s.Token()
	if !strings.HasPrefix(tok, "pdy_") || !s.TokenOK(tok) || s.TokenOK("") || s.TokenOK("pdy_x") {
		t.Fatal("token check")
	}
	if tok2 := s.RotateToken(); tok2 == tok || s.TokenOK(tok) {
		t.Fatal("rotate did not replace the token")
	}
	for i := 0; i < 60; i++ {
		s.Add(Verdict{At: int64(i), Status: "ok"})
	}
	s2, _ := Open(dir)
	if !s2.Config().On || s2.Config().Minutes != 5 || s2.Key() != "abc" || len(s2.History()) != 50 {
		t.Fatalf("not kept: %+v %d", s2.Config(), len(s2.History()))
	}
	if l, _ := s2.Last(); l.At != 59 {
		t.Fatal("last")
	}
	if b, _ := json.Marshal(s2.Config()); bytes.Contains(b, []byte("abc")) {
		t.Fatal("the key is in the config JSON")
	}
	s2.SetKey("")
	if s2.Key() != "" {
		t.Fatal("key not removed")
	}
}

func TestStdio(t *testing.T) {
	var gotAuth, gotBody string
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := io.ReadAll(r.Body)
		gotAuth, gotBody = r.Header.Get("Authorization"), string(b)
		if strings.Contains(gotBody, "notifications/") {
			w.WriteHeader(202)
			return
		}
		io.WriteString(w, `{"jsonrpc":"2.0","id":1,"result":{}}`)
	}))
	defer srv.Close()
	var out bytes.Buffer
	err := ServeStdio(strings.NewReader(`{"jsonrpc":"2.0","method":"notifications/initialized"}`+"\n"+`{"jsonrpc":"2.0","id":1,"method":"ping"}`+"\n"), &out, srv.URL, "tok", nil)
	if err != nil || gotAuth != "Bearer tok" || strings.Count(out.String(), "\n") != 1 || !strings.Contains(out.String(), `"id":1`) {
		t.Fatalf("%v %q %q", err, gotAuth, out.String())
	}
}

// TestRealFrame asks a real vision model about a real camera picture. It runs only when asked:
//
//	PADDY_REAL_URL=http://127.0.0.1:18777 PADDY_REAL_MODEL=vision PADDY_REAL_FRAME=/path/frame.jpg [PADDY_REAL_KEY=...] go test ./internal/watch -run RealFrame -v
func TestRealFrame(t *testing.T) {
	url, frame := os.Getenv("PADDY_REAL_URL"), os.Getenv("PADDY_REAL_FRAME")
	if url == "" || frame == "" {
		t.Skip("set PADDY_REAL_URL and PADDY_REAL_FRAME to run this")
	}
	b, err := os.ReadFile(frame)
	if err != nil {
		t.Fatal(err)
	}
	c := Default()
	c.Provider, c.URL, c.Model = OpenAI, url, os.Getenv("PADDY_REAL_MODEL")
	start := time.Now()
	v, err := Ask(context.Background(), nil, c, os.Getenv("PADDY_REAL_KEY"), Input{Frame: b, Job: os.Getenv("PADDY_REAL_JOB"), Percent: 63, Layer: 120, Layers: 190})
	if err != nil {
		t.Fatal(err)
	}
	t.Logf("%.1fs: %+v", time.Since(start).Seconds(), v)
}

func TestSmokeAndFlameAreFailingButNeedTwoLooksInThirtySeconds(t *testing.T) {
	for _, p := range []string{"smoke", "flame"} {
		v, err := ParseVerdict(`{"status":"warning","problem":"` + p + `","confidence":0.7,"reason":"Something is burning."}`)
		if err != nil || v.Status != "failing" || v.Problem != p {
			t.Fatalf("%s: %+v %v", p, v, err)
		}
		var tr Tracker
		v.Job, v.At = "Benchy", 1000
		d := tr.Observe(v, "failing")
		if d.Alert || !d.Pending || d.Recheck != RecheckEmerg {
			t.Fatalf("%s: one look is unconfirmed and asks for a re-check in 10 seconds: %+v", p, d)
		}
		v.At = 1010
		if d = tr.Observe(v, "failing"); !d.Alert || d.Level != 2 {
			t.Fatalf("%s: two agreeing looks within 30 seconds alert, even with the threshold at failing: %+v", p, d)
		}
		v.At = 1020
		if d = tr.Observe(v, "failing"); d.Alert {
			t.Fatal("the same emergency must not alert again at every look")
		}
		var slow Tracker
		v.At = 2000
		slow.Observe(v, "failing")
		v.At = 2045
		if d = slow.Observe(v, "failing"); d.Level == 2 {
			t.Fatalf("%s: looks 45 seconds apart are not the fast path", p)
		}
	}
}

func TestPrinterProblemsAreKnownWords(t *testing.T) {
	for _, p := range []string{"toolhead-off", "plate-off", "knocked-loose", "toolhead-hit"} {
		v, err := ParseVerdict(`{"status":"warning","problem":"` + p + `","confidence":0.6,"reason":"Look."}`)
		if err != nil || v.Problem != p || v.Status != "warning" {
			t.Fatalf("%s: %+v %v", p, v, err)
		}
		if !strings.Contains(Prompt, p) {
			t.Fatalf("the prompt must offer %s", p)
		}
	}
}

func TestPromptOffersSmokeAndFlame(t *testing.T) {
	if !strings.Contains(Prompt, "smoke|flame") {
		t.Fatal("the prompt must offer smoke and flame")
	}
}

func TestAReCheckSendsBothPictures(t *testing.T) {
	var sent map[string]any
	s := fake(t, 200, chat(`{"status":"warning","problem":"blob","confidence":0.6,"reason":"A lump on the nozzle."}`), &sent, nil)
	defer s.Close()
	i := in()
	i.Prev, i.PrevAgo = []byte{0xff, 0xd8, 0x01, 0xff, 0xd9}, 12
	v, err := Ask(context.Background(), nil, cfg(s.URL), "", i)
	if err != nil || v.Frames != 2 {
		t.Fatalf("%+v %v", v, err)
	}
	parts := sent["messages"].([]any)[1].(map[string]any)["content"].([]any)
	images := 0
	for _, p := range parts {
		if p.(map[string]any)["type"] == "image_url" {
			images++
		}
	}
	if images != 3 { // the older picture, the newer one, the plate
		t.Fatalf("a re-check sends the older and the newer picture (and the plate): %d images", images)
	}
	if note := parts[0].(map[string]any)["text"].(string); !strings.Contains(note, "12 seconds older") {
		t.Fatalf("the note must say how old the first picture is: %q", note)
	}
	if one, _ := Ask(context.Background(), nil, cfg(s.URL), "", in()); one.Frames != 1 {
		t.Fatal("a regular look compares one picture")
	}
}
