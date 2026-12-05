// Package queue holds prints waiting to run and prints scheduled for later.
// Paddy never starts a queued print on its own after another one ends: a
// person must confirm the plate is clear. A scheduled start only runs if the
// person said, when scheduling, that the plate is already clear.
package queue

import (
	"crypto/rand"
	"encoding/hex"
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/printjob"
)

type Item struct {
	ID         string           `json:"id"`
	Req        printjob.Request `json:"req"`
	AddedBy    string           `json:"addedBy"`
	StartAt    int64            `json:"startAt,omitempty"`    // unix seconds; 0 means not scheduled
	PlateClear bool             `json:"plateClear,omitempty"` // the person said the plate is clear for a scheduled start
}

type Store struct {
	path string
	mu   sync.Mutex
	list []Item
}

func Open(dir string) (*Store, error) {
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return nil, err
	}
	s := &Store{path: filepath.Join(dir, "queue.json")}
	if b, err := os.ReadFile(s.path); err == nil {
		json.Unmarshal(b, &s.list)
	}
	return s, nil
}

func (s *Store) save() {
	b, _ := json.Marshal(s.list)
	os.WriteFile(s.path, b, 0o600)
}

func (s *Store) List() []Item {
	s.mu.Lock()
	defer s.mu.Unlock()
	return append([]Item{}, s.list...)
}

func (s *Store) Add(req printjob.Request, by string) Item {
	raw := make([]byte, 4)
	rand.Read(raw)
	it := Item{ID: hex.EncodeToString(raw), Req: req, AddedBy: by}
	s.mu.Lock()
	s.list = append(s.list, it)
	s.save()
	s.mu.Unlock()
	return it
}

func (s *Store) Get(id string) (Item, bool) {
	s.mu.Lock()
	defer s.mu.Unlock()
	for _, it := range s.list {
		if it.ID == id {
			return it, true
		}
	}
	return Item{}, false
}

func (s *Store) Remove(id string) bool {
	s.mu.Lock()
	defer s.mu.Unlock()
	for i, it := range s.list {
		if it.ID == id {
			s.list = append(s.list[:i], s.list[i+1:]...)
			s.save()
			return true
		}
	}
	return false
}

// Schedule makes an item start at a time. The person must confirm the plate is clear.
func (s *Store) Schedule(id string, startAt int64, plateClear bool, now time.Time) error {
	if startAt != 0 && !plateClear {
		return errors.New("Confirm that the plate is clear to schedule a start.")
	}
	if startAt != 0 && startAt < now.Unix()-60 {
		return errors.New("That time has already passed.")
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	for i := range s.list {
		if s.list[i].ID == id {
			s.list[i].StartAt, s.list[i].PlateClear = startAt, plateClear && startAt != 0
			s.save()
			return nil
		}
	}
	return errors.New("That print is not in the queue.")
}

// Due returns the first scheduled item whose time has come.
func (s *Store) Due(now time.Time) (Item, bool) {
	s.mu.Lock()
	defer s.mu.Unlock()
	for _, it := range s.list {
		if it.StartAt != 0 && it.PlateClear && it.StartAt <= now.Unix() {
			return it, true
		}
	}
	return Item{}, false
}

// Expire drops scheduled items that are more than limit late (the printer was busy).
func (s *Store) Expire(now time.Time, limit time.Duration) []Item {
	s.mu.Lock()
	defer s.mu.Unlock()
	var gone []Item
	keep := s.list[:0]
	for _, it := range s.list {
		if it.StartAt != 0 && now.Unix()-it.StartAt > int64(limit.Seconds()) {
			gone = append(gone, it)
			continue
		}
		keep = append(keep, it)
	}
	s.list = keep
	if len(gone) > 0 {
		s.save()
	}
	return gone
}
