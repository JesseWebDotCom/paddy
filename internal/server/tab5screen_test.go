package server

import (
	"bytes"
	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestTab5Mirror(t *testing.T) {
	s := &Server{TestHooks: true}
	mux := http.NewServeMux()
	s.tab5Routes(mux, func(h http.Handler) http.Handler { return h })
	do := func(method, path string, body []byte) *httptest.ResponseRecorder {
		w := httptest.NewRecorder()
		mux.ServeHTTP(w, httptest.NewRequest(method, path, bytes.NewReader(body)))
		return w
	}
	if w := do("GET", "/api/tab5/want", nil); w.Body.String() != "0" {
		t.Fatalf("nobody is watching yet, want 0, got %q", w.Body.String())
	}
	if w := do("GET", "/api/tab5/screen", nil); w.Code != 404 { // the page asks before any picture exists, which also counts as watching
		t.Fatalf("no picture yet should be 404, got %d", w.Code)
	}
	if w := do("GET", "/api/tab5/want", nil); w.Body.String() != "1" {
		t.Fatalf("a viewer asked, want 1, got %q", w.Body.String())
	}
	if w := do("POST", "/api/tab5/screen", []byte("not a jpeg")); w.Code != 400 {
		t.Fatalf("garbage must be refused, got %d", w.Code)
	}
	jpg := []byte{0xFF, 0xD8, 0xFF, 0xE0, 1, 2, 3}
	if w := do("POST", "/api/tab5/screen", jpg); w.Code != 204 {
		t.Fatalf("post: %d", w.Code)
	}
	w := do("GET", "/api/tab5/screen", nil)
	if w.Code != 200 || !bytes.Equal(w.Body.Bytes(), jpg) || w.Header().Get("Content-Type") != "image/jpeg" || w.Header().Get("X-Updated") == "" {
		t.Fatalf("get: %d %v", w.Code, w.Header())
	}
	if w := do("POST", "/api/tab5/screen", bytes.Repeat([]byte{0xFF, 0xD8}, maxScreenBytes)); w.Code != 400 {
		t.Fatalf("an oversize picture must be refused, got %d", w.Code)
	}
	s.tab5.mu.Lock()
	s.tab5.watched = time.Now().Add(-2 * watchWindow)
	s.tab5.mu.Unlock()
	if w := do("GET", "/api/tab5/want", nil); w.Body.String() != "0" {
		t.Fatalf("an old viewer must not count, got %q", w.Body.String())
	}
}

func TestTab5NavTestHook(t *testing.T) {
	s := &Server{TestHooks: true}
	mux := http.NewServeMux()
	s.tab5Routes(mux, func(h http.Handler) http.Handler { return h })
	do := func(method, path, body string) *httptest.ResponseRecorder {
		w := httptest.NewRecorder()
		mux.ServeHTTP(w, httptest.NewRequest(method, path, strings.NewReader(body)))
		return w
	}
	if w := do("POST", "/api/tab5/nav", `{"screen":"nope"}`); w.Code != 400 {
		t.Fatalf("unknown screen: %d", w.Code)
	}
	if w := do("GET", "/api/tab5/nav", ""); w.Code != 405 {
		t.Fatalf("GET: %d", w.Code)
	}
	if w := do("POST", "/api/tab5/nav", `{"screen":"find"}`); w.Code != 204 {
		t.Fatalf("nav: %d", w.Code)
	}
	if w := do("GET", "/api/tab5/want", ""); w.Body.String() != "1|1|find" {
		t.Fatalf("want after nav: %q", w.Body.String())
	}
	if w := do("POST", "/api/tab5/nav", `{"screen":"home"}`); w.Code != 204 {
		t.Fatal("second nav")
	}
	if w := do("GET", "/api/tab5/want", ""); w.Body.String() != "1|2|home" {
		t.Fatalf("seq must advance: %q", w.Body.String())
	}
}

func TestTab5InstallHookRefusesWrongVersionAndBusyPrinter(t *testing.T) {
	dir := filepath.Join(t.TempDir(), "firmware")
	st := bambu.NewStore("P1S")
	s := &Server{FirmwareDir: dir, Store: st, TestHooks: true}
	mux := http.NewServeMux()
	s.tab5Routes(mux, func(h http.Handler) http.Handler { return h })
	publish(t, dir, []byte("image"), "abc1234")
	post := func(body string) int {
		w := httptest.NewRecorder()
		mux.ServeHTTP(w, httptest.NewRequest("POST", "/api/tab5/nav", strings.NewReader(body)))
		return w.Code
	}
	if c := post(`{"screen":"install","version":"zzz"}`); c != 409 {
		t.Fatalf("wrong version: %d", c)
	}
	if c := post(`{"screen":"install","version":"abc1234"}`); c != 409 {
		t.Fatalf("offline printer must refuse: %d", c)
	}
	st.SetOnline(true)
	if c := post(`{"screen":"install","version":"abc1234"}`); c != 204 {
		t.Fatalf("idle printer, right version: %d", c)
	}
}

func TestTab5NavIsOffUnlessTheTestHooksAreOn(t *testing.T) {
	s := &Server{}
	mux := http.NewServeMux()
	s.tab5Routes(mux, func(h http.Handler) http.Handler { return h })
	w := httptest.NewRecorder()
	mux.ServeHTTP(w, httptest.NewRequest("POST", "/api/tab5/nav", strings.NewReader(`{"screen":"find"}`)))
	if w.Code != 404 {
		t.Fatalf("the test hook must not exist in a normal server: %d", w.Code)
	}
}
