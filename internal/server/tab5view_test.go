package server

import (
	"net/http"
	"net/http/httptest"
	"os"
	"regexp"
	"strings"
	"testing"
)

// The browser view of the Tab5 (web/tab5-view.html) runs the real Tab5 screens as WebAssembly. Its pages may compile
// WebAssembly; nothing else may.
func TestTab5ViewPolicy(t *testing.T) {
	h := secure(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {}))
	for path, want := range map[string]bool{"/tab5-view.html": true, "/tab5-view/tab5.js": true, "/": false, "/send": false, "/api/state": false} {
		rec := httptest.NewRecorder()
		h.ServeHTTP(rec, httptest.NewRequest("GET", path, nil))
		csp := rec.Header().Get("Content-Security-Policy")
		if got := strings.Contains(csp, "wasm-unsafe-eval"); got != want {
			t.Errorf("%s: wasm allowed = %v, want %v (%s)", path, got, want, csp)
		}
		if strings.Contains(csp, "'unsafe-eval'") {
			t.Errorf("%s: policy allows eval: %s", path, csp)
		}
	}
}

// The page calls functions the C side must export, and every one it calls must exist (tab5/sim/wasm_main.c).
func TestTab5ViewCallsExist(t *testing.T) {
	c, err := os.ReadFile("../../tab5/sim/wasm_main.c")
	if err != nil {
		t.Fatal(err)
	}
	js, err := os.ReadFile("../../web/tab5-view.js")
	if err != nil {
		t.Fatal(err)
	}
	have := map[string]bool{}
	for _, m := range regexp.MustCompile(`EMSCRIPTEN_KEEPALIVE[^(]*?\b(tv_[a-z0-9_]+)\(`).FindAllStringSubmatch(string(c), -1) {
		have[m[1]] = true
	}
	if len(have) < 20 {
		t.Fatalf("found only %d exported functions", len(have))
	}
	for _, re := range []string{`c\('(tv_[a-z0-9_]+)'`, `M\._(tv_[a-z0-9_]+)\(`} {
		for _, m := range regexp.MustCompile(re).FindAllStringSubmatch(string(js), -1) {
			if !have[m[1]] {
				t.Errorf("tab5-view.js calls %s, which wasm_main.c does not export", m[1])
			}
		}
	}
	for _, f := range []string{"../../web/tab5-view/tab5.wasm", "../../web/tab5-view/tab5.js", "../../web/tab5-view.html"} {
		if st, err := os.Stat(f); err != nil || st.Size() < 1000 {
			t.Errorf("%s is missing: run tools/build-tab5-view.sh", f)
		}
	}
}
