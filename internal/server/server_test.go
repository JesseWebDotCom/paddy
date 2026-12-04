package server

import (
	"net/http/httptest"
	"strings"
	"testing"
	"testing/fstest"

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
