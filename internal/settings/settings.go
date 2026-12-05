// Package settings holds the few options an owner changes from a screen:
// what filament and power cost, and whether to record timelapses.
package settings

import (
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"sync"
)

type Values struct {
	PricePerKg float64 `json:"pricePerKg"` // 0: do not show filament cost
	KWhPrice   float64 `json:"kwhPrice"`   // 0: do not show power cost
	Watts      float64 `json:"watts"`      // average power while printing
	Currency   string  `json:"currency"`   // a symbol such as $
	Timelapse  bool    `json:"timelapse"`  // keep the camera on during prints and record
}

type Store struct {
	path string
	mu   sync.Mutex
	v    Values
}

func Open(dir string) (*Store, error) {
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return nil, err
	}
	s := &Store{path: filepath.Join(dir, "settings.json"), v: Values{Watts: 100, Currency: "$"}}
	if b, err := os.ReadFile(s.path); err == nil {
		json.Unmarshal(b, &s.v)
	}
	return s, nil
}

func (s *Store) Get() Values { s.mu.Lock(); defer s.mu.Unlock(); return s.v }

func (s *Store) Set(v Values) error {
	if v.PricePerKg < 0 || v.PricePerKg > 10000 || v.KWhPrice < 0 || v.KWhPrice > 100 || v.Watts < 0 || v.Watts > 5000 {
		return errors.New("Those numbers are out of range.")
	}
	v.Currency = strings.TrimSpace(v.Currency)
	if len(v.Currency) > 4 {
		return errors.New("The currency symbol is too long.")
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	s.v = v
	b, _ := json.Marshal(v)
	return os.WriteFile(s.path, b, 0o600)
}
