package auth

import (
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"sort"
	"strconv"
	"strings"
	"testing"
	"time"
)

// A damaged devices.json (a hash shorter than 8 characters) used to panic the server at start.
func TestDamagedDevicesFileDoesNotPanic(t *testing.T) {
	dir := t.TempDir()
	os.WriteFile(filepath.Join(dir, "devices.json"), []byte(`[{"hash":"abc","name":"x","role":"control"},{"hash":"","name":"y"},{"hash":"0123456789abcdef","name":"ok","role":"view"}]`), 0o600)
	a, _, err := New(dir, "123456", false)
	if err != nil {
		t.Fatal(err)
	}
	if n := a.DeviceCount(); n != 1 {
		t.Fatalf("kept %d devices, want only the intact one", n)
	}
}

// The list of wrong-PIN counters used to grow with every address that ever guessed.
func TestOldWrongPINCountersAreForgotten(t *testing.T) {
	a, h := newAuth(t)
	now := time.Unix(1000, 0)
	a.Now = func() time.Time { return now }
	for i := 0; i < 50; i++ {
		a.fails["10.0.0."+strconv.Itoa(i)] = &fail{n: 1, last: now}
	}
	now = now.Add(2 * time.Hour)
	login(h, "000000") // any later attempt tidies up
	if n := len(a.fails); n > 2 {
		t.Fatalf("%d counters kept after two hours", n)
	}
}

// Being locked out of PIN guessing must not stop a screen from asking to be approved by a signed-in one: behind a shared address
// (Docker on a Mac) one wrong-PIN loop would otherwise lock every new screen out.
func TestPairingStillWorksWhileThePINIsLocked(t *testing.T) {
	a, h := pairMux(t)
	a.Now = func() time.Time { return time.Unix(1000, 0) }
	for i := 0; i < 5; i++ {
		login(h, "000000")
	}
	if c := login(h, "123456").Code; c != 429 {
		t.Fatalf("not locked: %d", c)
	}
	if c := do(h, "POST", "/api/pair/request", `{}`, px).Code; c != 200 {
		t.Fatalf("pairing was refused while the PIN was locked: %d", c)
	}
}

// Every screen that is open used to rewrite devices.json once a minute. "Last seen" is kept in memory and saved every ten minutes.
func TestLastSeenIsNotWrittenEveryMinute(t *testing.T) {
	dir := t.TempDir()
	a, _, _ := New(dir, "123456", false)
	mux := http.NewServeMux()
	mux.HandleFunc("/api/login", a.Login)
	mux.Handle("/api/state", a.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {})))
	t0 := time.Unix(1_000_000, 0)
	a.Now = func() time.Time { return t0 }
	ck := map[string]string{"Cookie": "paddy=" + login(mux, "123456").Result().Cookies()[0].Value}
	saved := func() time.Time {
		var l []stored
		b, _ := os.ReadFile(filepath.Join(dir, "devices.json"))
		json.Unmarshal(b, &l)
		return l[0].LastSeen
	}
	for m := 1; m <= 6; m++ {
		a.Now = func() time.Time { return t0.Add(time.Duration(m) * 90 * time.Second) } // every 1.5 minutes, up to 9 minutes
		do(mux, "GET", "/api/state", "", ck)
	}
	if !saved().Equal(t0) {
		t.Fatalf("devices.json was rewritten before ten minutes passed (last seen on disk %v)", saved())
	}
	a.Now = func() time.Time { return t0.Add(11 * time.Minute) }
	do(mux, "GET", "/api/state", "", ck)
	if !saved().Equal(t0.Add(11 * time.Minute)) {
		t.Fatalf("devices.json was not updated after ten minutes (%v)", saved())
	}
}

// With sign-in off, a web page on another site could point its own name at this server (DNS rebinding) and drive the printer
// from the visitor's browser. Open mode only answers to this machine's own kinds of names.
func TestOpenModeRefusesForeignHostNames(t *testing.T) {
	a, _, _ := New(t.TempDir(), "123456", true)
	a.AllowHosts = []string{"paddy.example.com"}
	h := http.NewServeMux()
	h.Handle("/api/state", a.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write([]byte("state")) })))
	get := func(host string) int {
		r := httptest.NewRequest("GET", "/api/state", nil)
		r.Host = host
		w := httptest.NewRecorder()
		h.ServeHTTP(w, r)
		return w.Code
	}
	for _, ok := range []string{"192.168.1.20:8080", "localhost:8080", "127.0.0.1:8080", "[::1]:8080", "raspberrypi.local:8080", "paddy", "paddy:8080",
		"host.tail1234.ts.net", "paddy.example.com", "PADDY.example.com:443"} {
		if c := get(ok); c != 200 {
			t.Errorf("Host %q was refused (%d)", ok, c)
		}
	}
	for _, bad := range []string{"evil.example.com", "evil.example.com:8080", "attacker.io", "paddy.example.com.evil.io"} {
		if c := get(bad); c != 403 {
			t.Errorf("Host %q was accepted (%d)", bad, c)
		}
	}
	// With sign-in on, the cookie already keeps another site out, so any name is fine.
	b, _, _ := New(t.TempDir(), "123456", false)
	m := http.NewServeMux()
	m.Handle("/api/state", b.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {})))
	r := httptest.NewRequest("GET", "/api/state", nil)
	r.Host = "evil.example.com"
	w := httptest.NewRecorder()
	m.ServeHTTP(w, r)
	if w.Code != 401 {
		t.Errorf("signed-in mode answered a foreign host name with %d, wanted the normal 401", w.Code)
	}
}

// A view-only screen may do exactly these writes (each one is about the screen itself or the alerts it asked for). Adding a route
// to the list is a decision about what a guest may do, so it has to show up in this test.
func TestViewOnlyMayWriteOnlyTheseRoutes(t *testing.T) {
	want := []string{"/api/alerts/dismiss", "/api/logout", "/api/people/create", "/api/people/subscribe", "/api/people/test",
		"/api/tab5/boot", "/api/tab5/screen"}
	var got []string
	for k := range viewMay {
		got = append(got, k)
	}
	sort.Strings(got)
	if strings.Join(got, " ") != strings.Join(want, " ") {
		t.Fatalf("viewMay is now %v, want %v", got, want)
	}
}
