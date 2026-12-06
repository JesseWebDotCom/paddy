package auth

import (
	"crypto/hmac"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

func newAuth(t *testing.T) (*Auth, http.Handler) {
	a, _, err := New(t.TempDir(), "123456", false)
	if err != nil {
		t.Fatal(err)
	}
	mux := http.NewServeMux()
	mux.HandleFunc("/api/login", a.Login)
	mux.Handle("/api/state", a.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write([]byte("secret")) })))
	mux.Handle("/api/cmd", a.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.WriteHeader(204) })))
	mux.Handle("/api/devices", a.Protect(http.HandlerFunc(a.Devices)))
	return a, mux
}

func do(h http.Handler, method, path, body string, hdr map[string]string) *httptest.ResponseRecorder {
	r := httptest.NewRequest(method, path, strings.NewReader(body))
	r.RemoteAddr = "192.0.2.5:1234"
	for k, v := range hdr {
		r.Header.Set(k, v)
	}
	w := httptest.NewRecorder()
	h.ServeHTTP(w, r)
	return w
}

func login(h http.Handler, pin string) *httptest.ResponseRecorder {
	return do(h, "POST", "/api/login", `{"pin":"`+pin+`","name":"Test phone"}`, map[string]string{"X-Paddy": "1"})
}

func TestStrangersAreRefused(t *testing.T) {
	_, h := newAuth(t)
	if c := do(h, "GET", "/api/state", "", nil).Code; c != 401 {
		t.Fatalf("no token: %d", c)
	}
	if c := do(h, "GET", "/api/state", "", map[string]string{"Authorization": "Bearer nope"}).Code; c != 401 {
		t.Fatalf("bad token: %d", c)
	}
	if c := login(h, "000000").Code; c != 401 {
		t.Fatalf("wrong pin: %d", c)
	}
}

func TestSignInThenCookieAndBearerWork(t *testing.T) {
	_, h := newAuth(t)
	w := login(h, "123456")
	if w.Code != 200 {
		t.Fatalf("login: %d %s", w.Code, w.Body)
	}
	var tok struct{ Token string }
	json.Unmarshal(w.Body.Bytes(), &tok)
	ck := w.Result().Cookies()[0]
	if !ck.HttpOnly || ck.SameSite != http.SameSiteStrictMode {
		t.Fatalf("cookie not locked down: %+v", ck)
	}
	if r := do(h, "GET", "/api/state", "", map[string]string{"Cookie": "paddy=" + ck.Value}); r.Code != 200 {
		t.Fatalf("cookie: %d", r.Code)
	}
	if r := do(h, "GET", "/api/state", "", map[string]string{"Authorization": "Bearer " + tok.Token}); r.Code != 200 {
		t.Fatalf("bearer: %d", r.Code)
	}
}

func TestOtherSitesCannotSendCommands(t *testing.T) {
	_, h := newAuth(t)
	tok := login(h, "123456").Result().Cookies()[0].Value
	ck := map[string]string{"Cookie": "paddy=" + tok}
	if c := do(h, "POST", "/api/cmd", "{}", ck).Code; c != 403 {
		t.Fatalf("no X-Paddy header: %d", c)
	}
	bad := map[string]string{"Cookie": "paddy=" + tok, "X-Paddy": "1", "Origin": "https://evil.example"}
	if c := do(h, "POST", "/api/cmd", "{}", bad).Code; c != 403 {
		t.Fatalf("foreign origin: %d", c)
	}
	good := map[string]string{"Cookie": "paddy=" + tok, "X-Paddy": "1", "Origin": "http://example.com"}
	if c := do(h, "POST", "/api/cmd", "{}", good).Code; c != 204 {
		t.Fatalf("same origin: %d", c)
	}
}

func TestGuessingLocksOut(t *testing.T) {
	a, h := newAuth(t)
	a.Now = func() time.Time { return time.Unix(1000, 0) }
	for i := 0; i < 5; i++ {
		login(h, "000000")
	}
	if c := login(h, "123456").Code; c != 429 {
		t.Fatalf("right pin while locked should wait, got %d", c)
	}
	a.Now = func() time.Time { return time.Unix(1000+31, 0) }
	if c := login(h, "123456").Code; c != 200 {
		t.Fatalf("after wait: %d", c)
	}
}

func TestRevokeAndPersistence(t *testing.T) {
	dir := t.TempDir()
	a, _, _ := New(dir, "123456", false)
	mux := http.NewServeMux()
	mux.HandleFunc("/api/login", a.Login)
	mux.Handle("/api/devices", a.Protect(http.HandlerFunc(a.Devices)))
	mux.Handle("/api/state", a.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {})))
	tok := login(mux, "123456").Result().Cookies()[0].Value
	ck := map[string]string{"Cookie": "paddy=" + tok, "X-Paddy": "1"}

	b, _, _ := New(dir, "", false) // restart: PIN and devices come back from disk
	m2 := http.NewServeMux()
	m2.Handle("/api/state", b.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {})))
	if c := do(m2, "GET", "/api/state", "", ck).Code; c != 200 {
		t.Fatalf("after restart: %d", c)
	}
	var list []map[string]any
	json.Unmarshal(do(mux, "GET", "/api/devices", "", ck).Body.Bytes(), &list)
	if len(list) != 1 || list[0]["current"] != true {
		t.Fatalf("devices: %v", list)
	}
	if c := do(mux, "DELETE", "/api/devices?id="+list[0]["id"].(string), "", ck).Code; c != 204 {
		t.Fatalf("revoke: %d", c)
	}
	if c := do(mux, "GET", "/api/state", "", ck).Code; c != 401 {
		t.Fatalf("revoked token still works: %d", c)
	}
}

func TestPinRules(t *testing.T) {
	if _, _, err := New(t.TempDir(), "abc", false); err == nil {
		t.Fatal("non-numeric PIN accepted")
	}
	a, gen, err := New(t.TempDir(), "", false)
	if err != nil || len(gen) != 8 || a == nil {
		t.Fatalf("generated: %q %v", gen, err)
	}
}

func TestOpenModeSkipsSignIn(t *testing.T) {
	a, _, _ := New(t.TempDir(), "123456", true)
	h := a.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {}))
	r := httptest.NewRequest("GET", "/api/state", nil)
	r.Host = "localhost:8080"
	w := httptest.NewRecorder()
	h.ServeHTTP(w, r)
	if c := w.Code; c != 200 {
		t.Fatalf("open mode: %d", c)
	}
}

func TestLockoutIsPerClientBehindALocalProxy(t *testing.T) {
	_, h := newAuth(t)
	post := func(remote, xff, pin string) int {
		r := httptest.NewRequest("POST", "/api/login", strings.NewReader(`{"pin":"`+pin+`"}`))
		r.RemoteAddr = remote
		r.Header.Set("X-Paddy", "1")
		if xff != "" {
			r.Header.Set("X-Forwarded-For", xff)
		}
		w := httptest.NewRecorder()
		h.ServeHTTP(w, r)
		return w.Code
	}
	for i := 0; i < 5; i++ {
		post("127.0.0.1:5000", "198.51.100.7", "000000")
	}
	if c := post("127.0.0.1:5000", "198.51.100.7", "123456"); c != 429 {
		t.Fatalf("the guesser should be locked out, got %d", c)
	}
	if c := post("127.0.0.1:5000", "198.51.100.8", "123456"); c != 200 {
		t.Fatalf("another person behind the same proxy must still get in, got %d", c)
	}
	// A remote caller cannot pretend to be someone else with the header.
	for i := 0; i < 5; i++ {
		post("203.0.113.9:4000", "198.51.100.8", "000000")
	}
	if c := post("203.0.113.9:4000", "198.51.100.99", "123456"); c != 429 {
		t.Fatalf("spoofed header must not reset the lockout, got %d", c)
	}
}

func TestViewOnlyPINCanLookButNotControl(t *testing.T) {
	a, h := newAuth(t)
	if err := a.SetViewPIN("123456"); err == nil {
		t.Fatal("view PIN equal to the main PIN accepted")
	}
	if err := a.SetViewPIN("98x"); err == nil {
		t.Fatal("bad view PIN accepted")
	}
	if err := a.SetViewPIN("987654"); err != nil {
		t.Fatal(err)
	}
	v := login(h, "987654")
	if v.Code != 200 {
		t.Fatalf("view login: %d", v.Code)
	}
	ck := map[string]string{"Cookie": "paddy=" + v.Result().Cookies()[0].Value, "X-Paddy": "1"}
	if c := do(h, "GET", "/api/state", "", ck).Code; c != 200 {
		t.Fatalf("a view screen should see the state: %d", c)
	}
	if c := do(h, "POST", "/api/cmd", "{}", ck).Code; c != 403 {
		t.Fatalf("a view screen controlled the printer: %d", c)
	}
	full := login(h, "123456").Result().Cookies()[0].Value
	if c := do(h, "POST", "/api/cmd", "{}", map[string]string{"Cookie": "paddy=" + full, "X-Paddy": "1"}).Code; c != 204 {
		t.Fatalf("full control refused: %d", c)
	}
}

func TestOwnerCanChangeAScreensRole(t *testing.T) {
	a, h := newAuth(t)
	mux := http.NewServeMux()
	mux.Handle("/api/", h)
	mux.Handle("/api/devices/role", a.Protect(http.HandlerFunc(a.SetRole)))
	owner := login(mux, "123456").Result().Cookies()[0].Value
	other := login(mux, "123456").Result().Cookies()[0].Value
	oh := map[string]string{"Cookie": "paddy=" + owner, "X-Paddy": "1"}
	var list []map[string]any
	json.Unmarshal(do(mux, "GET", "/api/devices", "", oh).Body.Bytes(), &list)
	var otherID string
	for _, d := range list {
		if d["current"] != true {
			otherID = d["id"].(string)
		}
	}
	if c := do(mux, "POST", "/api/devices/role", `{"id":"`+otherID+`","role":"view"}`, oh).Code; c != 204 {
		t.Fatalf("set role: %d", c)
	}
	if c := do(mux, "POST", "/api/cmd", "{}", map[string]string{"Cookie": "paddy=" + other, "X-Paddy": "1"}).Code; c != 403 {
		t.Fatalf("demoted screen still controls: %d", c)
	}
	// a view-only screen cannot promote itself
	var self string
	json.Unmarshal(do(mux, "GET", "/api/devices", "", map[string]string{"Cookie": "paddy=" + other}).Body.Bytes(), &list)
	for _, d := range list {
		if d["current"] == true {
			self = d["id"].(string)
		}
	}
	if c := do(mux, "POST", "/api/devices/role", `{"id":"`+self+`","role":"control"}`, map[string]string{"Cookie": "paddy=" + other, "X-Paddy": "1"}).Code; c != 403 {
		t.Fatalf("a view screen promoted itself: %d", c)
	}
}

func TestProofOnlyTheRealServerCanAnswer(t *testing.T) {
	a, mux := newAuth(t)
	mux.(*http.ServeMux).HandleFunc("/api/proof", a.Proof)
	w := do(mux, "POST", "/api/login", `{"pin":"123456","name":"Tab5"}`, map[string]string{"X-Paddy": "1"})
	var lr struct{ Token string }
	json.Unmarshal(w.Body.Bytes(), &lr)
	if lr.Token == "" {
		t.Fatalf("no token: %s", w.Body.String())
	}
	sum := sha256.Sum256([]byte(lr.Token))
	hexHash := hex.EncodeToString(sum[:])
	nonce := "00112233445566778899aabbccddeeff"
	w = do(mux, "GET", "/api/proof?id="+hexHash[:8]+"&nonce="+nonce, "", nil)
	if w.Code != 200 {
		t.Fatalf("proof: %d %s", w.Code, w.Body.String())
	}
	m := hmac.New(sha256.New, []byte(hexHash))
	m.Write([]byte(nonce))
	want := hex.EncodeToString(m.Sum(nil))
	if !strings.Contains(w.Body.String(), want) {
		t.Fatalf("mac mismatch: %s want %s", w.Body.String(), want)
	}
	if w := do(mux, "GET", "/api/proof?id=deadbeef&nonce="+nonce, "", nil); w.Code != 404 {
		t.Fatalf("unknown id must be 404, got %d", w.Code)
	}
	if w := do(mux, "GET", "/api/proof?id=abc&nonce=1", "", nil); w.Code != 400 {
		t.Fatalf("bad input must be 400, got %d", w.Code)
	}
}
