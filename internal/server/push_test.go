package server

import (
	"crypto/ecdh"
	"crypto/rand"
	"encoding/base64"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"testing/fstest"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/people"
)

func pushServer(t *testing.T, key string) (*Server, *people.Store) {
	ps, _ := people.Open(t.TempDir(), "")
	ps.PushKey = key
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.People = ps
	return s, ps
}

func subJSON(t *testing.T, endpoint string) string {
	ua, _ := ecdh.P256().GenerateKey(rand.Reader)
	auth := make([]byte, 16)
	rand.Read(auth)
	b64 := base64.RawURLEncoding.EncodeToString
	return `{"endpoint":"` + endpoint + `","expirationTime":null,"keys":{"p256dh":"` + b64(ua.PublicKey().Bytes()) + `","auth":"` + b64(auth) + `"}}`
}

func TestPushKeyRoute(t *testing.T) {
	s, _ := pushServer(t, "BKEY")
	w := httptest.NewRecorder()
	s.Handler().ServeHTTP(w, httptest.NewRequest("GET", "/api/push/key", nil))
	if w.Code != 200 || w.Body.String() != "BKEY" {
		t.Fatalf("key: %d %q", w.Code, w.Body)
	}
	s, _ = pushServer(t, "")
	w = httptest.NewRecorder()
	s.Handler().ServeHTTP(w, httptest.NewRequest("GET", "/api/push/key", nil))
	if w.Code != 404 {
		t.Fatalf("no key set should be 404, got %d", w.Code)
	}
}

func TestPeoplePushChecksPINAndAddsMethod(t *testing.T) {
	s, ps := pushServer(t, "BKEY")
	p, _, _ := ps.Create("Sage", "1234", "", "")
	post := func(body string) (int, string) {
		w := httptest.NewRecorder()
		s.Handler().ServeHTTP(w, httptest.NewRequest("POST", "/api/people/push", strings.NewReader(body)))
		return w.Code, w.Body.String()
	}
	sub := subJSON(t, "https://push.example.com/abc")
	if c, _ := post(`{"id":"` + p.ID + `","pin":"0000","subscription":` + sub + `}`); c != 403 {
		t.Fatalf("wrong pin should be 403, got %d", c)
	}
	if len(ps.List()[0].Methods) != 0 {
		t.Fatal("a wrong PIN added a method")
	}
	if c, b := post(`{"id":"` + p.ID + `","pin":"1234","subscription":` + sub + `}`); c != 200 {
		t.Fatalf("add: %d %s", c, b)
	}
	if m := ps.List()[0].Methods; len(m) != 1 || !strings.HasPrefix(m[0], "push (push.example.com") {
		t.Fatalf("methods: %v", m)
	}
	// The same phone again replaces its entry instead of adding a second.
	post(`{"id":"` + p.ID + `","pin":"1234","subscription":` + sub + `}`)
	if len(ps.List()[0].Methods) != 1 {
		t.Fatalf("duplicate subscription added: %v", ps.List()[0].Methods)
	}
	// The listing never shows the endpoint path or the keys.
	w := httptest.NewRecorder()
	s.Handler().ServeHTTP(w, httptest.NewRequest("GET", "/api/people", nil))
	if strings.Contains(w.Body.String(), "/abc") || strings.Contains(w.Body.String(), "p256dh") {
		t.Fatalf("subscription secrets in the list: %s", w.Body)
	}
	// The push target is used for an alert and carries the subscription.
	ps.Subscribe(p.ID, "1234", true, false)
	tg := ps.Targets(events.Done)
	if len(tg) != 1 || tg[0].Type != "push" || !strings.Contains(tg[0].URL, "push.example.com") {
		t.Fatalf("targets: %v", tg)
	}
	// Bad input.
	if c, _ := post(`{"id":"` + p.ID + `","pin":"1234","subscription":{"endpoint":"http://evil.example/x","keys":{}}}`); c != 400 {
		t.Fatalf("bad subscription: %d", c)
	}
	if c, _ := post(`{"id":"` + p.ID + `","pin":"1234"}`); c != 400 {
		t.Fatalf("missing subscription: %d", c)
	}
	var out map[string]any
	_, b := post(`{"id":"` + p.ID + `","pin":"1234","subscription":` + sub + `}`)
	if json.Unmarshal([]byte(b), &out) != nil {
		t.Fatalf("response is not JSON: %s", b)
	}
}

func TestPushRoutesNeedSignInAndPushOff(t *testing.T) {
	s, ps := pushServer(t, "")
	p, _, _ := ps.Create("Sage", "1234", "", "")
	w := httptest.NewRecorder()
	s.Handler().ServeHTTP(w, httptest.NewRequest("POST", "/api/people/push",
		strings.NewReader(`{"id":"`+p.ID+`","pin":"1234","subscription":`+subJSON(t, "https://push.example.com/a")+`}`)))
	if w.Code != http.StatusBadRequest || !strings.Contains(w.Body.String(), "not set up") {
		t.Fatalf("push off: %d %s", w.Code, w.Body)
	}
}
