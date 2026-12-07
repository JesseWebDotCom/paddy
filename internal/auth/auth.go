// Package auth keeps strangers off the printer controls.
//
// The owner has one PIN. A screen signs in once with the PIN and gets its own
// random device token, kept in a cookie (browsers) or sent as a Bearer token
// (the Tab5 app). Tokens are stored hashed, so a stolen data folder does not
// reveal them, and each one can be revoked on its own.
package auth

import (
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"crypto/subtle"
	"encoding/hex"
	"encoding/json"
	"errors"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"sync"
	"time"
)

type Device struct {
	ID       string    `json:"id"`
	Name     string    `json:"name"`
	Created  time.Time `json:"created"`
	LastSeen time.Time `json:"lastSeen"`
	Role     string    `json:"role"` // "control" or "view"
	hash     string
}

type stored struct {
	Hash     string    `json:"hash"`
	Name     string    `json:"name"`
	Created  time.Time `json:"created"`
	LastSeen time.Time `json:"lastSeen"`
	Role     string    `json:"role"`
}

type fail struct {
	n     int
	until time.Time
	last  time.Time // the latest wrong guess, so old counters can be forgotten
}

type Auth struct {
	dir     string
	pin     string
	viewPIN string // optional second PIN: screens that use it can look but not control
	open    bool   // no sign-in at all (explicit opt-out)
	// AllowHosts are extra host names the server answers to when sign-in is off (for example a name behind a reverse proxy).
	AllowHosts []string

	mu      sync.Mutex
	devices map[string]*Device  // by token hash
	pairs   map[string]*pairing // by pairing id
	fails   map[string]*fail    // by client IP
	Now     func() time.Time

	lastSave time.Time // when devices.json was last written
}

var digits = regexp.MustCompile(`^[0-9]{6,12}$`)

// New loads (or creates) the PIN and the device list under dir.
// pin may be empty: then the saved PIN is used, or a new one is made.
// generated is true when a new PIN was just created, so the caller can show it once.
func New(dir, pin string, open bool) (a *Auth, generated string, err error) {
	if err = os.MkdirAll(dir, 0o700); err != nil {
		return nil, "", err
	}
	a = &Auth{dir: dir, open: open, devices: map[string]*Device{}, pairs: map[string]*pairing{}, fails: map[string]*fail{}, Now: time.Now}
	if pin == "" {
		if b, e := os.ReadFile(filepath.Join(dir, "pin")); e == nil {
			pin = strings.TrimSpace(string(b))
		}
	}
	if pin == "" {
		pin = randomDigits(8)
		generated = pin
		if err = os.WriteFile(filepath.Join(dir, "pin"), []byte(pin+"\n"), 0o600); err != nil {
			return nil, "", err
		}
	}
	if !digits.MatchString(pin) {
		return nil, "", errors.New("the PIN must be 6 to 12 digits (numbers only, so every screen can type it)")
	}
	a.pin = pin
	if b, e := os.ReadFile(filepath.Join(dir, "devices.json")); e == nil {
		var list []stored
		if json.Unmarshal(b, &list) == nil {
			for _, s := range list {
				if len(s.Hash) < 8 { // a damaged file must not stop the server from starting
					continue
				}
				a.devices[s.Hash] = &Device{ID: s.Hash[:8], Name: s.Name, Created: s.Created, LastSeen: s.LastSeen, Role: roleOr(s.Role), hash: s.Hash}
			}
		}
	}
	return a, generated, nil
}

func randomDigits(n int) string {
	b := make([]byte, n)
	rand.Read(b)
	out := make([]byte, n)
	for i := range b {
		out[i] = '0' + b[i]%10
	}
	return string(out)
}

func hashOf(token string) string { h := sha256.Sum256([]byte(token)); return hex.EncodeToString(h[:]) }

func (a *Auth) save() { // caller holds a.mu
	var list []stored
	for _, d := range a.devices {
		list = append(list, stored{d.hash, d.Name, d.Created, d.LastSeen, d.Role})
	}
	a.lastSave = a.Now()
	b, _ := json.Marshal(list)
	tmp := filepath.Join(a.dir, "devices.json.tmp")
	if os.WriteFile(tmp, b, 0o600) == nil {
		os.Rename(tmp, filepath.Join(a.dir, "devices.json"))
	}
}

// clientIP is the caller's address. Behind a proxy on this same machine (such
// as tailscale serve), every request arrives from loopback, so the proxy's
// X-Forwarded-For is trusted, and only then. The last entry is the one the
// proxy itself added.
func clientIP(r *http.Request) string {
	h, _, err := net.SplitHostPort(r.RemoteAddr)
	if err != nil {
		h = r.RemoteAddr
	}
	if ip := net.ParseIP(h); ip != nil && ip.IsLoopback() {
		if xff := r.Header.Get("X-Forwarded-For"); xff != "" {
			parts := strings.Split(xff, ",")
			if c := net.ParseIP(strings.TrimSpace(parts[len(parts)-1])); c != nil {
				return c.String()
			}
		}
	}
	return h
}

func token(r *http.Request) string {
	if h := r.Header.Get("Authorization"); strings.HasPrefix(h, "Bearer ") {
		return strings.TrimSpace(h[7:])
	}
	if c, err := r.Cookie("paddy"); err == nil {
		return c.Value
	}
	return ""
}

// device returns the signed-in device for a request, or nil.
func (a *Auth) device(r *http.Request) *Device {
	t := token(r)
	if t == "" {
		return nil
	}
	a.mu.Lock()
	defer a.mu.Unlock()
	d := a.devices[hashOf(t)]
	if d != nil && a.Now().Sub(d.LastSeen) > time.Minute {
		d.LastSeen = a.Now()
		// "Last seen" is kept fresh in memory, but the file is written only every ten minutes: every open screen would
		// otherwise rewrite devices.json each minute for nothing.
		if a.Now().Sub(a.lastSave) > 10*time.Minute {
			a.save()
		}
	}
	return d
}

// Protect wraps the API: it needs a signed-in device, and anything that
// changes state must come from this site (not another web page).
func (a *Auth) Protect(next http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodGet && r.Method != http.MethodHead {
			if r.Header.Get("X-Paddy") == "" {
				http.Error(w, "Missing header. Reload the page and try again.", http.StatusForbidden)
				return
			}
			if o := r.Header.Get("Origin"); o != "" && !strings.HasSuffix(o, "://"+r.Host) {
				http.Error(w, "Blocked a request from another site.", http.StatusForbidden)
				return
			}
		}
		if a.open && !a.hostOK(r.Host) {
			http.Error(w, "Open Paddy by this machine's own address or name.", http.StatusForbidden)
			return
		}
		d := a.device(r)
		if !a.open && d == nil {
			http.Error(w, "Sign in with your PIN.", http.StatusUnauthorized)
			return
		}
		if d != nil && d.Role == "view" && r.Method != http.MethodGet && r.Method != http.MethodHead && !viewMay[r.URL.Path] {
			http.Error(w, "This screen is view only. Use the full PIN to control the printer.", http.StatusForbidden)
			return
		}
		next.ServeHTTP(w, r)
	})
}

// prune forgets wrong-PIN counters that are over an hour old and no longer locked. The caller holds a.mu.
func (a *Auth) prune() {
	for ip, f := range a.fails {
		if a.Now().Sub(f.last) > time.Hour && !a.Now().Before(f.until) {
			delete(a.fails, ip)
		}
	}
}

// hostOK is the guard against DNS rebinding when sign-in is off: a web page on another site can point its own name at this server
// and drive the printer from the visitor's browser, but the browser then sends that site's name as Host. Addresses, "localhost",
// a name with no dots (the machine's own), the local-network suffixes and the names the owner allowed pass.
func (a *Auth) hostOK(h string) bool {
	if hh, _, err := net.SplitHostPort(h); err == nil {
		h = hh
	}
	h = strings.ToLower(strings.Trim(strings.TrimSuffix(h, "."), "[]"))
	if h == "" || net.ParseIP(h) != nil || h == "localhost" || !strings.Contains(h, ".") {
		return true
	}
	for _, suf := range []string{".local", ".lan", ".home.arpa", ".localdomain", ".ts.net", ".localhost"} {
		if strings.HasSuffix(h, suf) {
			return true
		}
	}
	for _, ok := range a.AllowHosts {
		if strings.EqualFold(strings.TrimSpace(ok), h) {
			return true
		}
	}
	return false
}

func (a *Auth) locked(ip string) time.Duration {
	f := a.fails[ip]
	if f == nil || !a.Now().Before(f.until) {
		return 0
	}
	return f.until.Sub(a.Now())
}

// Login checks the PIN and issues a device token.
func (a *Auth) Login(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", 405)
		return
	}
	if r.Header.Get("X-Paddy") == "" {
		http.Error(w, "Missing header. Reload the page and try again.", http.StatusForbidden)
		return
	}
	var q struct{ PIN, Name string }
	if json.NewDecoder(http.MaxBytesReader(w, r.Body, 1024)).Decode(&q) != nil {
		http.Error(w, "Could not read that. Try again.", 400)
		return
	}
	ip := clientIP(r)
	a.mu.Lock()
	if d := a.locked(ip); d > 0 {
		a.mu.Unlock()
		w.Header().Set("Retry-After", itoa(int(d.Seconds())+1))
		http.Error(w, "Too many wrong PINs. Wait "+d.Round(time.Second).String()+" and try again.", http.StatusTooManyRequests)
		return
	}
	role := "control"
	ok := subtle.ConstantTimeCompare([]byte(q.PIN), []byte(a.pin)) == 1
	if !ok && a.viewPIN != "" && subtle.ConstantTimeCompare([]byte(q.PIN), []byte(a.viewPIN)) == 1 {
		ok, role = true, "view"
	}
	if !ok {
		f := a.fails[ip]
		if f == nil {
			f = &fail{}
			a.fails[ip] = f
		}
		f.n++
		f.last = a.Now()
		a.prune()
		if f.n >= 5 { // 5 free tries, then 30 s, 1 min, 2 min ... up to 15 min
			wait := 30 * time.Second << (f.n - 5)
			if wait > 15*time.Minute || wait <= 0 {
				wait = 15 * time.Minute
			}
			f.until = a.Now().Add(wait)
		}
		a.mu.Unlock()
		time.Sleep(400 * time.Millisecond)
		http.Error(w, "That PIN is not right.", http.StatusUnauthorized)
		return
	}
	delete(a.fails, ip)
	tok := a.issue(q.Name, role) // caller holds a.mu
	a.mu.Unlock()
	setCookie(w, r, tok)
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(map[string]string{"token": tok})
}

// issue makes a device and returns its token. The caller holds a.mu.
func (a *Auth) issue(name, role string) string {
	raw := make([]byte, 32)
	rand.Read(raw)
	tok := hex.EncodeToString(raw)
	name = strings.TrimSpace(name)
	if name == "" || len(name) > 40 {
		name = "Screen"
	}
	h := hashOf(tok)
	a.devices[h] = &Device{ID: h[:8], Name: name, Created: a.Now(), LastSeen: a.Now(), Role: roleOr(role), hash: h}
	a.save()
	return tok
}

func setCookie(w http.ResponseWriter, r *http.Request, tok string) {
	http.SetCookie(w, &http.Cookie{Name: "paddy", Value: tok, Path: "/", HttpOnly: true, SameSite: http.SameSiteStrictMode,
		Secure: r.TLS != nil || r.Header.Get("X-Forwarded-Proto") == "https", MaxAge: 365 * 24 * 3600})
}

func itoa(n int) string { b, _ := json.Marshal(n); return string(b) }

// Session says whether this request is signed in.
func (a *Auth) Session(w http.ResponseWriter, r *http.Request) {
	d := a.device(r)
	w.Header().Set("Content-Type", "application/json")
	role := "control"
	if d != nil {
		role = d.Role
	}
	json.NewEncoder(w).Encode(map[string]any{"authed": a.open || d != nil, "open": a.open, "role": role})
}

// Proof lets a screen check that an address is this server before it sends a token there: GET /api/proof?id=<first 8 hex of its
// token hash>&nonce=<hex> answers {"mac": HMAC-SHA256(key = the stored token hash as hex text, message = nonce)}. The server only ever
// stores the hash, and the screen can compute the same key from its token; nobody else can. No sign-in needed (the screen is
// checking the host before it signs in there). The answer says nothing about a device that does not exist except that it is unknown.
func (a *Auth) Proof(w http.ResponseWriter, r *http.Request) {
	id, nonce := r.URL.Query().Get("id"), r.URL.Query().Get("nonce")
	if len(id) != 8 || len(nonce) < 16 || len(nonce) > 128 {
		http.Error(w, "id and nonce needed", http.StatusBadRequest)
		return
	}
	a.mu.Lock()
	var key string
	for h := range a.devices {
		if strings.HasPrefix(h, id) {
			key = h
			break
		}
	}
	a.mu.Unlock()
	if key == "" {
		http.Error(w, "unknown screen", http.StatusNotFound)
		return
	}
	m := hmac.New(sha256.New, []byte(key))
	m.Write([]byte(nonce))
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	json.NewEncoder(w).Encode(map[string]string{"mac": hex.EncodeToString(m.Sum(nil))})
}

// Logout removes this device.
func (a *Auth) Logout(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost || r.Header.Get("X-Paddy") == "" {
		http.Error(w, "POST only", 405)
		return
	}
	a.mu.Lock()
	delete(a.devices, hashOf(token(r)))
	a.save()
	a.mu.Unlock()
	http.SetCookie(w, &http.Cookie{Name: "paddy", Path: "/", MaxAge: -1})
	w.WriteHeader(204)
}

// Devices lists signed-in screens (GET) or removes one (DELETE ?id=).
func (a *Auth) Devices(w http.ResponseWriter, r *http.Request) {
	me := a.device(r)
	a.mu.Lock()
	defer a.mu.Unlock()
	if r.Method == http.MethodDelete {
		id := r.URL.Query().Get("id")
		for h, d := range a.devices {
			if d.ID == id {
				delete(a.devices, h)
				a.save()
				w.WriteHeader(204)
				return
			}
		}
		http.Error(w, "That screen is already gone.", 404)
		return
	}
	type row struct {
		Device
		Current bool `json:"current"`
	}
	var out []row
	for _, d := range a.devices {
		out = append(out, row{*d, me != nil && me.ID == d.ID})
	}
	sort.Slice(out, func(i, j int) bool { return out[i].LastSeen.After(out[j].LastSeen) })
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(out)
}

// Open reports whether sign-in is switched off.
func (a *Auth) Open() bool { return a.open }

// Role is "control" or "view" for the screen that sent the request, "" when it is not signed in.
func (a *Auth) Role(r *http.Request) string {
	if d := a.device(r); d != nil {
		return d.Role
	}
	return ""
}

// DeviceCount is how many screens are signed in.
func (a *Auth) DeviceCount() int {
	a.mu.Lock()
	defer a.mu.Unlock()
	return len(a.devices)
}

func roleOr(r string) string {
	if r == "view" {
		return "view"
	}
	return "control"
}

// What a view-only screen may still change: its own alerts and its own sign-out.
var viewMay = map[string]bool{
	"/api/logout": true, "/api/people/subscribe": true, "/api/people/create": true,
	"/api/people/test": true, "/api/alerts/dismiss": true,
	"/api/tab5/screen": true, // a view-only Tab5 still shows its own screen to the web page
	"/api/tab5/boot":   true, // and still reports why it restarted
}

// SetViewPIN turns on a second PIN that signs screens in as view only.
func (a *Auth) SetViewPIN(p string) error {
	if p == "" {
		return nil
	}
	if !digits.MatchString(p) {
		return errors.New("the view-only PIN must be 6 to 12 digits")
	}
	if p == a.pin {
		return errors.New("the view-only PIN must be different from the main PIN")
	}
	a.viewPIN = p
	return nil
}

// Who is the name of the signed-in screen making this request.
func (a *Auth) Who(r *http.Request) string {
	if d := a.device(r); d != nil {
		return d.Name
	}
	return ""
}

// SetRole changes a screen's role (POST {"id","role"}), for full-control screens only.
func (a *Auth) SetRole(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", 405)
		return
	}
	var q struct{ ID, Role string }
	json.NewDecoder(http.MaxBytesReader(w, r.Body, 512)).Decode(&q)
	a.mu.Lock()
	defer a.mu.Unlock()
	for _, d := range a.devices {
		if d.ID == q.ID {
			d.Role = roleOr(q.Role)
			a.save()
			w.WriteHeader(204)
			return
		}
	}
	http.Error(w, "That screen is already gone.", 404)
}
