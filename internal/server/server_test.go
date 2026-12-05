package server

import (
	"net/http/httptest"
	"strings"
	"testing"
	"testing/fstest"

	"github.com/JesseWebDotCom/paddy/internal/auth"
	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

type rec struct{ got [][]byte }

func (r *rec) Send(b []byte) error { r.got = append(r.got, b); return nil }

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
	if len(p.got) != 1 {
		t.Fatalf("want 1 sent, got %d", len(p.got))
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
