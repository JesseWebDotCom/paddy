// Package snap saves camera photos taken when a print ends or has trouble.
package snap

import (
	"errors"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"time"
)

type Store struct {
	dir string
	Max int
	Now func() time.Time
}

func Open(dir string) (*Store, error) {
	d := filepath.Join(dir, "snapshots")
	if err := os.MkdirAll(d, 0o700); err != nil {
		return nil, err
	}
	return &Store{dir: d, Max: 60, Now: time.Now}, nil
}

var bad = regexp.MustCompile(`[^A-Za-z0-9._-]+`)

// Save stores a JPEG. label is done, failed, runout; job is the print name.
func (s *Store) Save(label, job string, jpeg []byte) (string, error) {
	if len(jpeg) < 4 || jpeg[0] != 0xff || jpeg[1] != 0xd8 {
		return "", errors.New("not a JPEG")
	}
	job = strings.Trim(bad.ReplaceAllString(job, "-"), "-")
	if len(job) > 40 {
		job = job[:40]
	}
	name := s.Now().Format("20060102-150405") + "_" + bad.ReplaceAllString(label, "") + "_" + job + ".jpg"
	if err := os.WriteFile(filepath.Join(s.dir, name), jpeg, 0o600); err != nil {
		return "", err
	}
	s.prune()
	return name, nil
}

func (s *Store) names() []string {
	es, _ := os.ReadDir(s.dir)
	var out []string
	for _, e := range es {
		if !e.IsDir() && strings.HasSuffix(e.Name(), ".jpg") {
			out = append(out, e.Name())
		}
	}
	sort.Strings(out) // the timestamp prefix sorts oldest first
	return out
}

func (s *Store) prune() {
	n := s.names()
	for len(n) > s.Max {
		os.Remove(filepath.Join(s.dir, n[0]))
		n = n[1:]
	}
}

type Item struct {
	Name  string `json:"name"`
	Label string `json:"label"`
	Job   string `json:"job"`
	When  string `json:"when"` // 20261205-051121
}

// List returns the saved photos, newest first.
func (s *Store) List() []Item {
	n := s.names()
	out := []Item{}
	for i := len(n) - 1; i >= 0; i-- {
		parts := strings.SplitN(strings.TrimSuffix(n[i], ".jpg"), "_", 3)
		it := Item{Name: n[i]}
		if len(parts) == 3 {
			it.When, it.Label, it.Job = parts[0], parts[1], parts[2]
		}
		out = append(out, it)
	}
	return out
}

// Path returns the file for a listed name, refusing anything else.
func (s *Store) Path(name string) (string, bool) {
	if name != filepath.Base(name) || !strings.HasSuffix(name, ".jpg") || strings.ContainsAny(name, `/\`) {
		return "", false
	}
	p := filepath.Join(s.dir, name)
	if _, err := os.Stat(p); err != nil {
		return "", false
	}
	return p, true
}
