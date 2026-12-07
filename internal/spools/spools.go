// Package spools keeps a small local record of each filament spool the printer has reported, by the spool's own tag id, so Paddy can say "new
// spool" and count prints and grams per spool. It is a file in the data folder; nothing leaves the machine and the raw tag id is never shown.
package spools

import (
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"sync"
)

// Rec is what is known about one spool.
type Rec struct {
	First  int64   `json:"first"` // unix seconds first seen
	Last   int64   `json:"last"`
	Slot   int     `json:"slot"`   // the tray it was last seen in (unit*4+slot)
	Grams  float64 `json:"grams"`  // Paddy's own estimate: the job's filament grams for prints that finished on it
	Prints int     `json:"prints"` // how many prints
}

// Book is the set of records, saved to one file.
type Book struct {
	mu   sync.Mutex
	path string
	Recs map[string]*Rec `json:"spools"`
}

// Open reads the book in dir, or starts an empty one.
func Open(dir string) *Book {
	b := &Book{path: filepath.Join(dir, "spools.json"), Recs: map[string]*Rec{}}
	if raw, err := os.ReadFile(b.path); err == nil {
		json.Unmarshal(raw, b)
		if b.Recs == nil {
			b.Recs = map[string]*Rec{}
		}
	}
	return b
}

// ID turns the printer's tray_uuid or tag_uid into a short private id, "" when both are missing or all zeros (the printer's way of saying unknown).
func ID(uuid, tag string) string {
	for _, v := range []string{uuid, tag} {
		v = strings.TrimSpace(v)
		if strings.Trim(v, "0") != "" {
			h := sha256.Sum256([]byte(v))
			return hex.EncodeToString(h[:])[:8]
		}
	}
	return ""
}

// Seen notes a spool in a tray at a time and says whether it is new: first seen within the last 7 days and no print finished on it yet.
func (b *Book) Seen(id string, slot int, now int64) bool {
	if b == nil || id == "" {
		return false
	}
	b.mu.Lock()
	defer b.mu.Unlock()
	r, ok := b.Recs[id]
	if !ok {
		r = &Rec{First: now}
		b.Recs[id] = r
	}
	changed := !ok || r.Slot != slot || now-r.Last > 3600
	r.Last, r.Slot = now, slot
	if changed {
		b.save()
	}
	return r.Prints == 0 && now-r.First < 7*86400
}

// Used adds one finished print and its grams to a spool.
func (b *Book) Used(id string, grams float64) {
	if b == nil || id == "" {
		return
	}
	b.mu.Lock()
	defer b.mu.Unlock()
	if r, ok := b.Recs[id]; ok {
		r.Prints++
		if grams > 0 && grams < 5000 {
			r.Grams += grams
		}
		b.save()
	}
}

// Get returns a copy of one record.
func (b *Book) Get(id string) (Rec, bool) {
	if b == nil {
		return Rec{}, false
	}
	b.mu.Lock()
	defer b.mu.Unlock()
	if r, ok := b.Recs[id]; ok {
		return *r, true
	}
	return Rec{}, false
}

func (b *Book) save() { // caller holds b.mu
	raw, err := json.Marshal(b)
	if err != nil {
		return
	}
	tmp := b.path + ".tmp"
	if os.WriteFile(tmp, raw, 0o600) == nil {
		os.Rename(tmp, b.path)
	}
}
