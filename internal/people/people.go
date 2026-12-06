// Package people keeps the household's alert recipients. A person has a name,
// a PIN (so nobody changes someone else's alerts by accident), and ways to
// reach them. After a print starts, anyone can say "alert me about this print"
// by choosing a name and typing that person's PIN.
package people

import (
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"crypto/subtle"
	"encoding/hex"
	"encoding/json"
	"errors"
	"net/url"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/netguard"
	"github.com/JesseWebDotCom/paddy/internal/notify"
	"github.com/JesseWebDotCom/paddy/internal/webpush"
)

type Method struct {
	Type   string `json:"type"`   // "ntfy", "webhook" or "push"
	Target string `json:"target"` // full URL; for "push", the browser's subscription as JSON
}

type Person struct {
	ID     string `json:"id"`
	Name   string `json:"name"`
	Salt   string `json:"salt"`
	Hash   string `json:"hash"`
	Always bool   `json:"always"`
	// Milestones adds the first-layer and almost-done alerts.
	Milestones bool     `json:"milestones"`
	Methods    []Method `json:"methods"`
}

// Public is what the screens may see: no PIN data, and webhook paths hidden.
type Public struct {
	ID         string   `json:"id"`
	Name       string   `json:"name"`
	Always     bool     `json:"always"`
	Milestones bool     `json:"milestones"`
	Methods    []string `json:"methods"`
}

type Store struct {
	dir      string
	NtfyBase string // where new ntfy topics go, for example https://ntfy.sh
	PushKey  string // VAPID public key for browser push, empty when push is not set up
	// AllowLocal lets an alert address point at this machine. Tests only: in the program it is always false.
	AllowLocal bool
	Now        func() time.Time

	mu    sync.Mutex
	list  []*Person
	subs  map[string]bool // person id -> alert me about the current print
	fails map[string]*fail
}

type fail struct {
	n     int
	until time.Time
}

var pinRe = regexp.MustCompile(`^[0-9]{4,8}$`)

var (
	ErrPIN     = errors.New("That PIN is not right.")
	ErrLocked  = errors.New("Too many wrong PINs for this person. Wait a minute and try again.")
	ErrUnknown = errors.New("That person was not found.")
)

func Open(dir, ntfyBase string) (*Store, error) {
	s := &Store{dir: dir, NtfyBase: strings.TrimRight(ntfyBase, "/"), Now: time.Now, subs: map[string]bool{}, fails: map[string]*fail{}}
	if s.NtfyBase == "" {
		s.NtfyBase = "https://ntfy.sh"
	}
	if b, err := os.ReadFile(filepath.Join(dir, "people.json")); err == nil {
		json.Unmarshal(b, &s.list)
	}
	return s, nil
}

func (s *Store) save() { // caller holds s.mu
	b, _ := json.Marshal(s.list)
	tmp := filepath.Join(s.dir, "people.json.tmp")
	if os.WriteFile(tmp, b, 0o600) == nil {
		os.Rename(tmp, filepath.Join(s.dir, "people.json"))
	}
}

func pbkdf2(pw, salt []byte, iter int) []byte {
	mac := hmac.New(sha256.New, pw)
	mac.Write(salt)
	mac.Write([]byte{0, 0, 0, 1})
	u := mac.Sum(nil)
	out := append([]byte(nil), u...)
	for i := 1; i < iter; i++ {
		mac.Reset()
		mac.Write(u)
		u = mac.Sum(nil)
		for j := range out {
			out[j] ^= u[j]
		}
	}
	return out
}

func hashPIN(pin string, salt []byte) string {
	return hex.EncodeToString(pbkdf2([]byte(pin), salt, 10000))
}

func (s *Store) find(id string) *Person {
	for _, p := range s.list {
		if p.ID == id {
			return p
		}
	}
	return nil
}

// check verifies a person's PIN with a lockout after 5 wrong tries.
func (s *Store) check(id, pin string) (*Person, error) { // caller holds s.mu
	p := s.find(id)
	if p == nil {
		return nil, ErrUnknown
	}
	f := s.fails[id]
	if f != nil && s.Now().Before(f.until) {
		return nil, ErrLocked
	}
	salt, _ := hex.DecodeString(p.Salt)
	if subtle.ConstantTimeCompare([]byte(hashPIN(pin, salt)), []byte(p.Hash)) != 1 {
		if f == nil {
			f = &fail{}
			s.fails[id] = f
		}
		f.n++
		if f.n >= 5 {
			f.until = s.Now().Add(time.Minute)
			f.n = 0
		}
		return nil, ErrPIN
	}
	delete(s.fails, id)
	return p, nil
}

func (s *Store) validTarget(t, typ string) error {
	u, err := url.Parse(t)
	if err != nil || (u.Scheme != "http" && u.Scheme != "https") || u.Host == "" {
		return errors.New("Enter a web address that starts with http:// or https://")
	}
	if !s.AllowLocal && netguard.BlockedHost(u.Hostname(), netguard.Local) {
		return errors.New("That address points at this server itself. Use the address of another device.")
	}
	return nil
}

func pushEndpoint(target string) string {
	var sub webpush.Subscription
	json.Unmarshal([]byte(target), &sub)
	return sub.Endpoint
}

// RemovePush forgets a push subscription the push service says is gone.
// target is the Method.Target the alert was sent to.
func (s *Store) RemovePush(target string) {
	ep := pushEndpoint(target)
	if ep == "" {
		return
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	changed := false
	for _, p := range s.list {
		kept := p.Methods[:0]
		for _, m := range p.Methods {
			if m.Type == "push" && pushEndpoint(m.Target) == ep {
				changed = true
				continue
			}
			kept = append(kept, m)
		}
		p.Methods = kept
	}
	if changed {
		s.save()
	}
}

func randHex(n int) string { b := make([]byte, n); rand.Read(b); return hex.EncodeToString(b) }

// topic makes a hard-to-guess ntfy topic address.
func (s *Store) topic() string { return s.NtfyBase + "/paddy-" + randHex(6) }

func (s *Store) addMethod(p *Person, typ, target string) (Method, error) {
	switch typ {
	case "ntfy":
		if target == "" {
			target = s.topic()
		} else if err := s.validTarget(target, typ); err != nil {
			return Method{}, err
		}
	case "webhook":
		if err := s.validTarget(target, typ); err != nil {
			return Method{}, err
		}
	case "push":
		if s.PushKey == "" {
			return Method{}, errors.New("Phone alerts through the browser are not set up on this server.")
		}
		sub, err := webpush.ParseSubscription(target)
		if err != nil {
			return Method{}, err
		}
		target = sub.Compact()
		// A phone that subscribes again replaces its old entry.
		for i, old := range p.Methods {
			if old.Type == "push" && pushEndpoint(old.Target) == sub.Endpoint {
				p.Methods[i].Target = target
				return p.Methods[i], nil
			}
		}
	default:
		return Method{}, errors.New("Unknown alert method.")
	}
	m := Method{typ, target}
	p.Methods = append(p.Methods, m)
	return m, nil
}

// Create adds a person. typ may be empty for "no phone alerts yet".
func (s *Store) Create(name, pin, typ, target string) (Public, *Method, error) {
	name = strings.TrimSpace(name)
	if name == "" || len(name) > 24 {
		return Public{}, nil, errors.New("Enter a name of 1 to 24 characters.")
	}
	if !pinRe.MatchString(pin) {
		return Public{}, nil, errors.New("The PIN must be 4 to 8 digits.")
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	for _, p := range s.list {
		if strings.EqualFold(p.Name, name) {
			return Public{}, nil, errors.New("Someone already has that name.")
		}
	}
	salt := make([]byte, 16)
	rand.Read(salt)
	p := &Person{ID: randHex(4), Name: name, Salt: hex.EncodeToString(salt), Hash: hashPIN(pin, salt)}
	var m *Method
	if typ != "" {
		mm, err := s.addMethod(p, typ, target)
		if err != nil {
			return Public{}, nil, err
		}
		m = &mm
	}
	s.list = append(s.list, p)
	s.save()
	return pub(p), m, nil
}

// AddMethod gives an existing person another way to be reached.
func (s *Store) AddMethod(id, pin, typ, target string) (Method, error) {
	s.mu.Lock()
	defer s.mu.Unlock()
	p, err := s.check(id, pin)
	if err != nil {
		return Method{}, err
	}
	m, err := s.addMethod(p, typ, target)
	if err == nil {
		s.save()
	}
	return m, err
}

// Remove deletes a person.
func (s *Store) Remove(id, pin string) error {
	s.mu.Lock()
	defer s.mu.Unlock()
	if _, err := s.check(id, pin); err != nil {
		return err
	}
	for i, p := range s.list {
		if p.ID == id {
			s.list = append(s.list[:i], s.list[i+1:]...)
			break
		}
	}
	delete(s.subs, id)
	s.save()
	return nil
}

// Subscribe says this person wants alerts about the current print, and
// optionally about every print from now on.
func (s *Store) Subscribe(id, pin string, always, milestones bool) (Public, error) {
	s.mu.Lock()
	defer s.mu.Unlock()
	p, err := s.check(id, pin)
	if err != nil {
		return Public{}, err
	}
	s.subs[id] = true
	if (always && !p.Always) || (milestones && !p.Milestones) {
		p.Always = p.Always || always
		p.Milestones = p.Milestones || milestones
		s.save()
	}
	return pub(p), nil
}

// NewPrint forgets who wanted alerts about the last print.
func (s *Store) NewPrint() {
	s.mu.Lock()
	s.subs = map[string]bool{}
	s.mu.Unlock()
}

// Targets lists where to send an alert right now.
func (s *Store) Targets(t events.Type) []notify.Target {
	s.mu.Lock()
	defer s.mu.Unlock()
	var out []notify.Target
	for _, p := range s.list {
		milestone := t == events.FirstLayer || t == events.Nearly
		if milestone && !p.Milestones {
			continue
		}
		if p.Always || s.subs[p.ID] {
			for _, m := range p.Methods {
				out = append(out, notify.Target{Type: m.Type, URL: m.Target})
			}
		}
	}
	return out
}

func pub(p *Person) Public {
	out := Public{ID: p.ID, Name: p.Name, Always: p.Always, Milestones: p.Milestones, Methods: []string{}}
	for _, m := range p.Methods {
		label := m.Type
		target := m.Target
		if m.Type == "push" {
			target = pushEndpoint(m.Target) // the subscription JSON is not a web address
		}
		if u, err := url.Parse(target); err == nil {
			label += " (" + u.Host + ")"
		}
		out.Methods = append(out.Methods, label)
	}
	return out
}

// List returns everyone, without secrets.
func (s *Store) List() []Public {
	s.mu.Lock()
	defer s.mu.Unlock()
	out := []Public{}
	for _, p := range s.list {
		out = append(out, pub(p))
	}
	return out
}

// TargetsFor returns one person's own alert methods, after checking their PIN.
func (s *Store) TargetsFor(id, pin string) ([]notify.Target, error) {
	s.mu.Lock()
	defer s.mu.Unlock()
	p, err := s.check(id, pin)
	if err != nil {
		return nil, err
	}
	var out []notify.Target
	for _, m := range p.Methods {
		out = append(out, notify.Target{Type: m.Type, URL: m.Target})
	}
	return out, nil
}
