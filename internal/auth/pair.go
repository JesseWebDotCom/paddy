package auth

import (
	"crypto/rand"
	"encoding/hex"
	"encoding/json"
	"net/http"
	"sort"
	"strings"
	"time"
)

// Pairing lets a new screen join without typing the PIN, the way a TV app
// signs in. The new screen asks and shows a short code. A screen that is
// already signed in sees the code, checks it matches, and taps Approve.
// The code only helps the approver match the right screen; the secret is the
// long id that only the asking screen holds.

const (
	pairTTL     = 5 * time.Minute
	pairMaxOpen = 12 // in all; each address has its own two (see PairRequest), so a few screens cannot block everyone
)

type pairing struct {
	id, code, name, ip string
	created            time.Time
	status             string // pending, approved, denied
	token              string // raw token, held until the asking screen collects it
}

func (a *Auth) expire() { // caller holds a.mu
	for id, p := range a.pairs {
		if a.Now().Sub(p.created) > pairTTL {
			delete(a.pairs, id)
		}
	}
}

// PairRequest starts a pairing and returns its id and the code to show.
func (a *Auth) PairRequest(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost || r.Header.Get("X-Paddy") == "" {
		http.Error(w, "POST only", 405)
		return
	}
	var q struct{ Name string }
	json.NewDecoder(http.MaxBytesReader(w, r.Body, 1024)).Decode(&q)
	ip := clientIP(r)
	a.mu.Lock()
	defer a.mu.Unlock()
	a.expire()
	// A lockout from wrong PINs is not checked here: asking to be approved guesses nothing, and behind a shared address (Docker
	// on a Mac) one wrong-PIN loop would otherwise keep every new screen out. The per-address limit below still applies.
	open, mine := 0, 0
	for _, p := range a.pairs {
		if p.status == "pending" {
			open++
			if p.ip == ip {
				mine++
			}
		}
	}
	if open >= pairMaxOpen || mine >= 2 {
		http.Error(w, "Too many screens are waiting. Try again in a few minutes.", http.StatusTooManyRequests)
		return
	}
	raw := make([]byte, 16)
	rand.Read(raw)
	name := strings.TrimSpace(q.Name)
	if name == "" || len(name) > 40 {
		name = "Screen"
	}
	p := &pairing{id: hex.EncodeToString(raw), code: randomDigits(4), name: name, ip: ip, created: a.Now(), status: "pending"}
	a.pairs[p.id] = p
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(map[string]string{"id": p.id, "code": p.code})
}

// PairPoll lets the asking screen learn the answer. An approval hands over the
// token once.
func (a *Auth) PairPoll(w http.ResponseWriter, r *http.Request) {
	a.mu.Lock()
	defer a.mu.Unlock()
	a.expire()
	p := a.pairs[r.URL.Query().Get("id")]
	w.Header().Set("Content-Type", "application/json")
	if p == nil {
		json.NewEncoder(w).Encode(map[string]string{"status": "expired"})
		return
	}
	out := map[string]string{"status": p.status}
	if p.status == "approved" && p.token != "" {
		out["token"] = p.token
		setCookie(w, r, p.token)
		delete(a.pairs, p.id)
	} else if p.status == "denied" {
		delete(a.pairs, p.id)
	}
	json.NewEncoder(w).Encode(out)
}

// PairPending lists screens waiting for approval (signed-in screens only).
func (a *Auth) PairPending(w http.ResponseWriter, r *http.Request) {
	a.mu.Lock()
	defer a.mu.Unlock()
	a.expire()
	type row struct {
		ID   string `json:"id"`
		Code string `json:"code"`
		Name string `json:"name"`
		IP   string `json:"ip"`
		Age  int    `json:"age"`
	}
	out := []row{}
	for _, p := range a.pairs {
		if p.status == "pending" {
			out = append(out, row{p.id, p.code, p.name, p.ip, int(a.Now().Sub(p.created).Seconds())})
		}
	}
	sort.Slice(out, func(i, j int) bool { return out[i].Age < out[j].Age })
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(out)
}

// PairDecide approves or denies a waiting screen (signed-in screens only).
func (a *Auth) PairDecide(approve bool) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodPost {
			http.Error(w, "POST only", 405)
			return
		}
		var q struct{ ID, Role string }
		json.NewDecoder(http.MaxBytesReader(w, r.Body, 1024)).Decode(&q)
		a.mu.Lock()
		defer a.mu.Unlock()
		a.expire()
		p := a.pairs[q.ID]
		if p == nil || p.status != "pending" {
			http.Error(w, "That request is gone. The screen can ask again.", http.StatusNotFound)
			return
		}
		if approve {
			p.status = "approved"
			p.token = a.issue(p.name, q.Role)
		} else {
			p.status = "denied"
		}
		w.WriteHeader(204)
	}
}
