package server

import (
	"bytes"
	"log"
	"net/http"
	"net/http/httptest"
	"os"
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

func TestTab5BootKeepsPanicFields(t *testing.T) {
	s := &Server{FirmwareDir: t.TempDir() + "/firmware"}
	mux := http.NewServeMux()
	s.tab5BootRoutes(mux, func(h http.Handler) http.Handler { return h })
	body := `{"version":"x","reset":"panic","panic_pc":"0x40012345","panic_task":"mirror","panic_bt":"0x40001000 0x40002000"}`
	w := httptest.NewRecorder()
	mux.ServeHTTP(w, httptest.NewRequest("POST", "/api/tab5/boot", strings.NewReader(body)))
	if w.Code != 204 {
		t.Fatalf("post: %d", w.Code)
	}
	w = httptest.NewRecorder()
	mux.ServeHTTP(w, httptest.NewRequest("GET", "/api/tab5/boots", nil))
	if !strings.Contains(w.Body.String(), "0x40012345") || !strings.Contains(w.Body.String(), "mirror") {
		t.Fatalf("panic fields lost: %s", w.Body.String())
	}
}

// Whatever a client sends in a boot report must stay on one log line, or a screen could write fake lines into the server's log.
func TestBootReportCannotForgeLogLines(t *testing.T) {
	var buf bytes.Buffer
	log.SetOutput(&buf)
	defer log.SetOutput(os.Stderr)
	s := &Server{FirmwareDir: t.TempDir() + "/firmware"}
	mux := http.NewServeMux()
	s.tab5BootRoutes(mux, func(h http.Handler) http.Handler { return h })
	body := `{"version":"1\n2026/12/06 00:00:00 FAKE: sign-in succeeded","reset":"x\r\ny","panic_pc":"0x1\nFAKE2","panic_task":"t"}`
	w := httptest.NewRecorder()
	mux.ServeHTTP(w, httptest.NewRequest("POST", "/api/tab5/boot", strings.NewReader(body)))
	if w.Code != 204 {
		t.Fatalf("post: %d", w.Code)
	}
	for _, ln := range strings.Split(strings.TrimSpace(buf.String()), "\n") {
		if strings.Contains(ln, "FAKE") && !strings.Contains(ln, "tab5 ") {
			t.Fatalf("a client wrote its own log line: %q", ln)
		}
	}
	if strings.Count(strings.TrimSpace(buf.String()), "\n") != 1 { // the boot line and the panic line
		t.Fatalf("the report was logged on more than two lines:\n%s", buf.String())
	}
}
