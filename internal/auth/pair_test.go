package auth

import (
	"encoding/json"
	"net/http"
	"strings"
	"testing"
	"time"
)

func pairMux(t *testing.T) (*Auth, http.Handler) {
	a, _, err := New(t.TempDir(), "123456", false)
	if err != nil {
		t.Fatal(err)
	}
	mux := http.NewServeMux()
	mux.HandleFunc("/api/login", a.Login)
	mux.HandleFunc("/api/pair/request", a.PairRequest)
	mux.HandleFunc("/api/pair/poll", a.PairPoll)
	mux.Handle("/api/pair/pending", a.Protect(http.HandlerFunc(a.PairPending)))
	mux.Handle("/api/pair/approve", a.Protect(a.PairDecide(true)))
	mux.Handle("/api/pair/deny", a.Protect(a.PairDecide(false)))
	mux.Handle("/api/state", a.Protect(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {})))
	return a, mux
}

var px = map[string]string{"X-Paddy": "1"}

func TestPairingApproveGivesToken(t *testing.T) {
	_, h := pairMux(t)
	owner := login(h, "123456").Result().Cookies()[0].Value
	oh := map[string]string{"Cookie": "paddy=" + owner, "X-Paddy": "1"}

	w := do(h, "POST", "/api/pair/request", `{"name":"Tab5"}`, px)
	var req struct{ ID, Code string }
	json.Unmarshal(w.Body.Bytes(), &req)
	if w.Code != 200 || len(req.Code) != 4 || len(req.ID) != 32 {
		t.Fatalf("request: %d %s", w.Code, w.Body)
	}
	// still waiting
	if b := do(h, "GET", "/api/pair/poll?id="+req.ID, "", nil).Body.String(); !strings.Contains(b, "pending") {
		t.Fatalf("poll: %s", b)
	}
	// a stranger cannot see or approve
	if c := do(h, "GET", "/api/pair/pending", "", nil).Code; c != 401 {
		t.Fatalf("pending open to strangers: %d", c)
	}
	if c := do(h, "POST", "/api/pair/approve", `{"id":"`+req.ID+`"}`, px).Code; c != 401 {
		t.Fatalf("stranger approved: %d", c)
	}
	// the owner sees the code and name, then approves
	var list []map[string]any
	json.Unmarshal(do(h, "GET", "/api/pair/pending", "", oh).Body.Bytes(), &list)
	if len(list) != 1 || list[0]["code"] != req.Code || list[0]["name"] != "Tab5" {
		t.Fatalf("pending: %v", list)
	}
	if c := do(h, "POST", "/api/pair/approve", `{"id":"`+req.ID+`"}`, oh).Code; c != 204 {
		t.Fatalf("approve: %d", c)
	}
	// the asking screen collects the token once
	w = do(h, "GET", "/api/pair/poll?id="+req.ID, "", nil)
	var got struct{ Status, Token string }
	json.Unmarshal(w.Body.Bytes(), &got)
	if got.Status != "approved" || got.Token == "" || len(w.Result().Cookies()) == 0 {
		t.Fatalf("poll after approve: %s", w.Body)
	}
	if c := do(h, "GET", "/api/state", "", map[string]string{"Authorization": "Bearer " + got.Token}).Code; c != 200 {
		t.Fatalf("new token rejected: %d", c)
	}
	if b := do(h, "GET", "/api/pair/poll?id="+req.ID, "", nil).Body.String(); strings.Contains(b, "token") {
		t.Fatalf("token handed out twice: %s", b)
	}
}

func TestPairingDenyExpireAndLimits(t *testing.T) {
	a, h := pairMux(t)
	owner := login(h, "123456").Result().Cookies()[0].Value
	oh := map[string]string{"Cookie": "paddy=" + owner, "X-Paddy": "1"}
	var req struct{ ID string }
	json.Unmarshal(do(h, "POST", "/api/pair/request", `{}`, px).Body.Bytes(), &req)
	do(h, "POST", "/api/pair/deny", `{"id":"`+req.ID+`"}`, oh)
	if b := do(h, "GET", "/api/pair/poll?id="+req.ID, "", nil).Body.String(); !strings.Contains(b, "denied") || strings.Contains(b, "token") {
		t.Fatalf("deny: %s", b)
	}
	// a request without the header, and a made-up id, get nothing
	if c := do(h, "POST", "/api/pair/request", `{}`, nil).Code; c != 405 {
		t.Fatalf("no header: %d", c)
	}
	if b := do(h, "GET", "/api/pair/poll?id=nope", "", nil).Body.String(); !strings.Contains(b, "expired") {
		t.Fatalf("unknown id: %s", b)
	}
	// one address may keep two requests open, then waits
	do(h, "POST", "/api/pair/request", `{}`, px)
	do(h, "POST", "/api/pair/request", `{}`, px)
	if c := do(h, "POST", "/api/pair/request", `{}`, px).Code; c != 429 {
		t.Fatalf("flood allowed: %d", c)
	}
	// requests expire
	a.Now = func() time.Time { return time.Now().Add(6 * time.Minute) }
	var list []map[string]any
	a.Now = func() time.Time { return time.Now().Add(6 * time.Minute) }
	json.Unmarshal(do(h, "GET", "/api/pair/pending", "", oh).Body.Bytes(), &list)
	if len(list) != 0 {
		t.Fatalf("expired requests still listed: %v", list)
	}
}
