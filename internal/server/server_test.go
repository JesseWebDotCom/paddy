package server

import (
	"context"
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"sync"
	"testing"
	"testing/fstest"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/audit"
	"github.com/JesseWebDotCom/paddy/internal/auth"
	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/notify"
	"github.com/JesseWebDotCom/paddy/internal/people"
	"github.com/JesseWebDotCom/paddy/internal/snap"
)

type rec struct {
	mu  sync.Mutex
	got [][]byte
}

func (r *rec) Send(b []byte) error {
	r.mu.Lock()
	defer r.mu.Unlock()
	r.got = append(r.got, b)
	return nil
}

func TestCmdSendsAndRejects(t *testing.T) {
	p := &rec{}
	s := New(bambu.NewStore("P1S"), p, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	h := s.Handler()
	post := func(body string) int {
		w := httptest.NewRecorder()
		h.ServeHTTP(w, httptest.NewRequest("POST", "/api/cmd", strings.NewReader(body)))
		return w.Code
	}
	if c := post(`{"action":"pause"}`); c != 204 {
		t.Fatalf("pause: %d", c)
	}
	if c := post(`{"action":"heat","kind":"nozzle","value":999}`); c != 400 {
		t.Fatalf("unsafe heat: %d", c)
	}
	if c := post(`{"action":"nope"}`); c != 400 {
		t.Fatalf("unknown: %d", c)
	}
	time.Sleep(100 * time.Millisecond) // the full report asked for after a control command goes out on its own
	p.mu.Lock()
	n := len(p.got)
	p.mu.Unlock()
	if n < 1 || n > 2 { // the pause, and the full report asked for after it
		t.Fatalf("want the pause (and its full report) sent, got %d", n)
	}
	w := httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("GET", "/api/state", nil))
	if !strings.Contains(w.Body.String(), `"model":"P1S"`) {
		t.Fatal(w.Body.String())
	}
}

func TestManifestType(t *testing.T) {
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"manifest.webmanifest": {Data: []byte("{}")}})
	w := httptest.NewRecorder()
	s.Handler().ServeHTTP(w, httptest.NewRequest("GET", "/manifest.webmanifest", nil))
	if w.Header().Get("Content-Type") != "application/manifest+json" || w.Header().Get("Cache-Control") != "no-cache" {
		t.Fatalf("headers: %v", w.Header())
	}
}

func TestAPIRequiresSignIn(t *testing.T) {
	a, _, err := auth.New(t.TempDir(), "123456", false)
	if err != nil {
		t.Fatal(err)
	}
	p := &rec{}
	s := New(bambu.NewStore("P1S"), p, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.Auth = a
	h := s.Handler()
	for _, path := range []string{"/api/state", "/api/events", "/api/camera", "/api/devices"} {
		w := httptest.NewRecorder()
		h.ServeHTTP(w, httptest.NewRequest("GET", path, nil))
		if w.Code != 401 {
			t.Fatalf("%s open to strangers: %d", path, w.Code)
		}
	}
	w := httptest.NewRecorder()
	r := httptest.NewRequest("POST", "/api/cmd", strings.NewReader(`{"action":"stop"}`))
	r.Header.Set("X-Paddy", "1")
	h.ServeHTTP(w, r)
	if w.Code != 401 || len(p.got) != 0 {
		t.Fatalf("stranger could send a command: %d, sent %d", w.Code, len(p.got))
	}
	w = httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("GET", "/", nil)) // the app itself holds no secrets
	if w.Code != 200 {
		t.Fatalf("app shell: %d", w.Code)
	}
}

func TestHealthzAndHeaders(t *testing.T) {
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	h := s.Handler()
	w := httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("GET", "/healthz", nil))
	if w.Code != 200 || !strings.Contains(w.Body.String(), `"ok":"true"`) || strings.Contains(w.Body.String(), "P1S") {
		t.Fatalf("healthz: %d %s", w.Code, w.Body)
	}
	for _, k := range []string{"Content-Security-Policy", "X-Content-Type-Options", "X-Frame-Options", "Referrer-Policy", "Server"} {
		if w.Header().Get(k) == "" {
			t.Fatalf("missing header %s", k)
		}
	}
}

func TestServerInfoNeedsSignIn(t *testing.T) {
	a, _, _ := auth.New(t.TempDir(), "123456", false)
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.Auth = a
	w := httptest.NewRecorder()
	s.Handler().ServeHTTP(w, httptest.NewRequest("GET", "/api/server", nil))
	if w.Code != 401 {
		t.Fatalf("server info open to strangers: %d", w.Code)
	}
}

func TestMovingNeedsAnIdleHotPrinter(t *testing.T) {
	st := bambu.NewStore("P1S")
	p := &rec{}
	s := New(st, p, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	h := s.Handler()
	post := func(body string) int {
		w := httptest.NewRecorder()
		h.ServeHTTP(w, httptest.NewRequest("POST", "/api/cmd", strings.NewReader(body)))
		return w.Code
	}
	if c := post(`{"action":"move","kind":"X","value":10}`); c != 400 {
		t.Fatalf("offline printer was moved: %d", c)
	}
	st.SetOnline(true)
	st.Apply([]byte(`{"print":{"gcode_state":"RUNNING"}}`))
	if c := post(`{"action":"move","kind":"X","value":10}`); c != 400 {
		t.Fatalf("moved during a print: %d", c)
	}
	st.Apply([]byte(`{"print":{"gcode_state":"IDLE","nozzle_temper":30}}`))
	if c := post(`{"action":"move","kind":"X","value":10}`); c != 204 {
		t.Fatalf("idle move refused: %d", c)
	}
	if c := post(`{"action":"extrude","value":10}`); c != 400 {
		t.Fatalf("cold extrude allowed: %d", c)
	}
	st.Apply([]byte(`{"print":{"nozzle_temper":220}}`))
	if c := post(`{"action":"extrude","value":10}`); c != 204 {
		t.Fatalf("hot extrude refused: %d", c)
	}
	if c := post(`{"action":"home"}`); c != 204 {
		t.Fatalf("home: %d", c)
	}
	if c := post(`{"action":"move","kind":"Z","value":500}`); c != 400 {
		t.Fatalf("huge move allowed: %d", c)
	}
	if len(p.got) != 3 {
		t.Fatalf("sent %d commands, want 3", len(p.got))
	}
}

func TestAlertPromptAndSubscribeFlow(t *testing.T) {
	st := bambu.NewStore("P1S")
	ps, _ := people.Open(t.TempDir(), "")
	s := New(st, &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.People = ps
	h := s.Handler()
	post := func(path, body string) (int, string) {
		w := httptest.NewRecorder()
		h.ServeHTTP(w, httptest.NewRequest("POST", path, strings.NewReader(body)))
		return w.Code, w.Body.String()
	}
	st.SetPrint("1000", true)
	if !st.Snapshot().AskAlerts {
		t.Fatal("not asking")
	}
	code, body := post("/api/people/create", `{"name":"Sage","pin":"1234","type":"ntfy"}`)
	if code != 200 || !strings.Contains(body, "paddy-") {
		t.Fatalf("create: %d %s", code, body)
	}
	var made struct{ Person struct{ ID string } }
	json.Unmarshal([]byte(body), &made)
	if code, _ := post("/api/people/subscribe", `{"id":"`+made.Person.ID+`","pin":"0000"}`); code != 403 {
		t.Fatalf("wrong pin should be 403, got %d", code)
	}
	if !st.Snapshot().AskAlerts {
		t.Fatal("a wrong pin stopped the question")
	}
	if code, _ := post("/api/people/subscribe", `{"id":"`+made.Person.ID+`","pin":"1234"}`); code != 200 {
		t.Fatalf("subscribe: %d", code)
	}
	if st.Snapshot().AskAlerts {
		t.Fatal("still asking after someone said yes")
	}
	if len(ps.Targets(events.Done)) != 1 {
		t.Fatalf("targets: %v", ps.Targets(events.Done))
	}
	w := httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("GET", "/api/people", nil))
	if strings.Contains(w.Body.String(), "paddy-") || strings.Contains(w.Body.String(), "hash") {
		t.Fatalf("secrets in the list: %s", w.Body)
	}
	st.SetPrint("1001", true)
	if code, _ := post("/api/alerts/dismiss", `{}`); code != 204 || st.Snapshot().AskAlerts {
		t.Fatalf("dismiss: %d", code)
	}
}

func TestPeopleRoutesNeedSignIn(t *testing.T) {
	a, _, _ := auth.New(t.TempDir(), "123456", false)
	ps, _ := people.Open(t.TempDir(), "")
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.Auth, s.People = a, ps
	for _, p := range []string{"/api/people", "/api/people/create", "/api/people/subscribe", "/api/alerts/dismiss"} {
		w := httptest.NewRecorder()
		r := httptest.NewRequest("POST", p, strings.NewReader("{}"))
		r.Header.Set("X-Paddy", "1")
		s.Handler().ServeHTTP(w, r)
		if w.Code != 401 {
			t.Fatalf("%s open to strangers: %d", p, w.Code)
		}
	}
}

func TestTestAlertReachesThePersonsMethod(t *testing.T) {
	got := make(chan string, 2)
	hook := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := io.ReadAll(r.Body)
		got <- string(b)
	}))
	defer hook.Close()
	ps, _ := people.Open(t.TempDir(), "")
	ps.AllowLocal = true // the test hook is on this machine
	p, _, _ := ps.Create("Sage", "1234", "webhook", hook.URL)
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.People, s.Alerts = ps, notify.New("", "", "Garage printer")
	s.Alerts.AllowLocal = true
	post := func(body string) int {
		w := httptest.NewRecorder()
		s.Handler().ServeHTTP(w, httptest.NewRequest("POST", "/api/people/test", strings.NewReader(body)))
		return w.Code
	}
	if c := post(`{"id":"` + p.ID + `","pin":"0000"}`); c != 403 {
		t.Fatalf("test without the pin: %d", c)
	}
	if c := post(`{"id":"` + p.ID + `","pin":"1234"}`); c != 204 {
		t.Fatalf("test alert: %d", c)
	}
	if b := <-got; !strings.Contains(b, "test") {
		t.Fatalf("webhook body: %s", b)
	}
}

func TestActivityLogNamesTheScreen(t *testing.T) {
	a, _, _ := auth.New(t.TempDir(), "123456", false)
	lg, _ := audit.Open(t.TempDir())
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.Auth, s.Audit = a, lg
	h := s.Handler()
	w := httptest.NewRecorder()
	r := httptest.NewRequest("POST", "/api/login", strings.NewReader(`{"pin":"123456","name":"Kitchen tablet"}`))
	r.Header.Set("X-Paddy", "1")
	h.ServeHTTP(w, r)
	ck := w.Result().Cookies()[0]
	w = httptest.NewRecorder()
	r = httptest.NewRequest("POST", "/api/cmd", strings.NewReader(`{"action":"pause"}`))
	r.Header.Set("X-Paddy", "1")
	r.AddCookie(ck)
	h.ServeHTTP(w, r)
	if w.Code != 204 {
		t.Fatalf("cmd: %d", w.Code)
	}
	got := lg.Recent(5)
	if len(got) != 1 || got[0].Who != "Kitchen tablet" || got[0].What != "paused the print" {
		t.Fatalf("%+v", got)
	}
}

func TestPhotosNeedSignInAndSaveFromTheCamera(t *testing.T) {
	sn, _ := snap.Open(t.TempDir())
	cam := func(stop <-chan struct{}, f func([]byte)) error {
		f([]byte{0xff, 0xd8, 0xff, 1, 2, 3})
		<-stop
		return nil
	}
	a, _, _ := auth.New(t.TempDir(), "123456", false)
	s := New(bambu.NewStore("P1S"), &rec{}, cam, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.Snap, s.Auth = sn, a
	s.Capture("done", "Benchy")
	l := sn.List()
	if len(l) != 1 || l[0].Label != "done" {
		t.Fatalf("not saved: %+v", l)
	}
	for _, p := range []string{"/api/snapshots", "/api/snapshots/get?name=" + l[0].Name, "/api/audit"} {
		w := httptest.NewRecorder()
		s.Handler().ServeHTTP(w, httptest.NewRequest("GET", p, nil))
		if w.Code != 401 && w.Code != 404 {
			t.Fatalf("%s open to strangers: %d", p, w.Code)
		}
	}
}

// The Tab5 has no time zone of its own: every state event carries the server's clock and its offset.
func TestEventsCarryServerClock(t *testing.T) {
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	ctx, cancel := context.WithCancel(context.Background())
	r := httptest.NewRequest("GET", "/api/events", nil).WithContext(ctx)
	w := httptest.NewRecorder()
	done := make(chan struct{})
	go func() { s.Handler().ServeHTTP(w, r); close(done) }()
	time.Sleep(150 * time.Millisecond)
	cancel()
	<-done
	line := strings.TrimSpace(strings.TrimPrefix(strings.SplitN(w.Body.String(), "\n", 2)[0], "data: "))
	var m map[string]any
	if err := json.Unmarshal([]byte(line), &m); err != nil {
		t.Fatalf("not json: %q", line)
	}
	if n, _ := m["now"].(float64); n < 1.6e9 {
		t.Fatalf("no server time: %v", m["now"])
	}
	if _, ok := m["utcOffset"]; !ok {
		t.Fatal("no utcOffset in the event")
	}
}

func TestColorNames(t *testing.T) {
	for hex, want := range map[string]string{"#ff0000": "Red", "#FF8800": "Orange", "#22aa66": "Green", "#2266ff": "Blue", "#000000": "Black", "#ffffff": "White", "#888888": "Gray", "#7a4a1a": "Brown", "#ffee00": "Yellow", "#a020f0": "Purple"} {
		if got := colorName(hex); got != want {
			t.Errorf("%s: %q, want %q", hex, got, want)
		}
	}
	if colorName("x") != "" {
		t.Error("a bad color has no name")
	}
}

func TestPrintersRoute(t *testing.T) {
	s := &Server{Store: bambu.NewStore("P1S"), Info: Info{PrinterIP: "192.0.2.5", PrinterSerial: "01P00A123456789"}}
	w := httptest.NewRecorder()
	s.printers(w, httptest.NewRequest("GET", "/api/printers", nil))
	b := w.Body.String()
	for _, want := range []string{`"serialTail":"6789"`, `"ip":"192.0.2.5"`, `"model":"P1S"`, `"current":true`} {
		if !strings.Contains(b, want) {
			t.Fatalf("missing %s in %s", want, b)
		}
	}
	if strings.Contains(b, "01P00A123456789") {
		t.Fatal("the whole serial must not be sent")
	}
}

func TestTab5SoundRoute(t *testing.T) {
	s := &Server{Store: bambu.NewStore("P1S"), subs: map[chan struct{}]struct{}{}}
	post := func(q, body string) int {
		w := httptest.NewRecorder()
		s.tab5Sound(w, httptest.NewRequest("POST", "/api/tab5/sound"+q, strings.NewReader(body)))
		return w.Code
	}
	if post("", "nope") != 400 {
		t.Fatal("a bad report is refused")
	}
	if post("", `{"ok":false,"open":-1,"write":0,"vol":80}`) != 204 {
		t.Fatal("a speaker report is kept")
	}
	if s.soundTestAt.Load() != 0 {
		t.Fatal("no test yet")
	}
	if post("?test=1", "") != 204 || s.soundTestAt.Load() == 0 {
		t.Fatal("a test request is stamped for the screens")
	}
	w := httptest.NewRecorder()
	s.tab5Sound(w, httptest.NewRequest("GET", "/api/tab5/sound", nil))
	if !strings.Contains(w.Body.String(), `"open":-1`) {
		t.Fatalf("last report: %s", w.Body.String())
	}
}

func TestCameraAnswersBeforeTheFirstPicture(t *testing.T) {
	s := &Server{Store: bambu.NewStore("P1S"), subs: map[chan struct{}]struct{}{}}
	s.frameC = sync.NewCond(&s.mu)
	s.Camera = func(stop <-chan struct{}, on func([]byte)) error {
		select {
		case <-time.After(3 * time.Second): // a camera that is slow to wake up
		case <-stop:
			return nil
		}
		on([]byte("\xff\xd8x"))
		<-stop
		return nil
	}
	ts := httptest.NewServer(http.HandlerFunc(s.camera))
	defer ts.Close()
	c := &http.Client{Transport: &http.Transport{ResponseHeaderTimeout: 700 * time.Millisecond}}
	resp, err := c.Get(ts.URL)
	if err != nil {
		t.Fatalf("a viewer must get its answer at once, not after the first picture: %v", err)
	}
	resp.Body.Close()
	s.mu.Lock()
	grace := s.camGrace
	s.mu.Unlock()
	time.Sleep(100 * time.Millisecond)
	s.mu.Lock()
	grace = s.camGrace
	stopped := s.viewers == 0
	s.mu.Unlock()
	if !stopped || grace == nil {
		t.Fatal("after the last viewer leaves the stream is kept warm for a while")
	}
	grace.Stop()
	s.mu.Lock()
	close(s.stopCam)
	s.mu.Unlock()
}

func TestMovedHome(t *testing.T) {
	own := []string{"192.0.2.9"}
	if got := movedHome("192.0.2.50:8090", own, ":8090", "http"); got != "http://192.0.2.9:8090" {
		t.Fatalf("forwarded address: %q", got)
	}
	for _, h := range []string{"192.0.2.9:8090", "paddy.local:8090", "printer-hub.example:8090"} {
		if got := movedHome(h, own, ":8090", "http"); got != "" {
			t.Fatalf("%s must not be told to move: %q", h, got)
		}
	}
}
