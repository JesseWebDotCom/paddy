package server

import (
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
)

func TestTab5BootReport(t *testing.T) {
	dir := t.TempDir()
	s := &Server{FirmwareDir: dir + "/firmware"}
	mux := http.NewServeMux()
	s.tab5BootRoutes(mux, func(h http.Handler) http.Handler { return h })
	do := func(method, path, body string) *httptest.ResponseRecorder {
		w := httptest.NewRecorder()
		mux.ServeHTTP(w, httptest.NewRequest(method, path, strings.NewReader(body)))
		return w
	}
	if w := do("POST", "/api/tab5/boot", "nope"); w.Code != 400 {
		t.Fatalf("garbage must be refused, got %d", w.Code)
	}
	if w := do("GET", "/api/tab5/boot", ""); w.Code != 405 {
		t.Fatalf("GET on boot: %d", w.Code)
	}
	if w := do("POST", "/api/tab5/boot", `{"version":"abc","reset":"software restart","expected":true,"stage":"ota_restart"}`); w.Code != 204 {
		t.Fatalf("post: %d", w.Code)
	}
	w := do("GET", "/api/tab5/boots", "")
	if w.Code != 200 || !strings.Contains(w.Body.String(), `"software restart"`) || !strings.Contains(w.Body.String(), `"at"`) {
		t.Fatalf("list: %d %s", w.Code, w.Body.String())
	}
	s2 := &Server{FirmwareDir: dir + "/firmware"} // a restarted server still has the history
	mux2 := http.NewServeMux()
	s2.tab5BootRoutes(mux2, func(h http.Handler) http.Handler { return h })
	w = httptest.NewRecorder()
	mux2.ServeHTTP(w, httptest.NewRequest("GET", "/api/tab5/boots", nil))
	if !strings.Contains(w.Body.String(), `"abc"`) {
		t.Fatalf("history lost across restart: %s", w.Body.String())
	}
	for i := 0; i < maxBoots+5; i++ {
		do("POST", "/api/tab5/boot", `{"version":"x"}`)
	}
	if len(s.tab5Boot_.list) != maxBoots {
		t.Fatalf("history not capped: %d", len(s.tab5Boot_.list))
	}
}
