// Package library keeps the .3mf files people upload to Paddy, ready to print.
package library

import (
	"crypto/md5"
	"encoding/hex"
	"errors"
	"io"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/printjob"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

const MaxBytes = 200 << 20

type Item struct {
	Name   string          `json:"name"`
	Size   int64           `json:"size"`
	Added  time.Time       `json:"added"`
	Plates []threemf.Plate `json:"plates"`
	Error  string          `json:"error,omitempty"`
}

type Store struct {
	dir   string
	mu    sync.Mutex
	cache map[string]cached
}

type cached struct {
	mod  time.Time
	size int64
	info *threemf.Info
	err  error
}

func Open(dir string) (*Store, error) {
	d := filepath.Join(dir, "library")
	if err := os.MkdirAll(d, 0o700); err != nil {
		return nil, err
	}
	return &Store{dir: d, cache: map[string]cached{}}, nil
}

var unsafe = regexp.MustCompile(`[^\p{L}\p{N}._ ()+-]+`)

// Clean makes a safe file name that still ends in .3mf.
func Clean(name string) (string, error) {
	name = filepath.Base(strings.ReplaceAll(name, "\\", "/"))
	name = strings.TrimSpace(unsafe.ReplaceAllString(name, "_"))
	name = strings.TrimLeft(name, ".")
	if !strings.HasSuffix(strings.ToLower(name), ".3mf") || len(name) < 5 {
		return "", errors.New("Choose a .gcode.3mf file exported from Bambu Studio.")
	}
	if len(name) > 120 {
		return "", errors.New("That file name is too long.")
	}
	return name, nil
}

// Save stores an upload after checking that it is a sliced .3mf.
func (s *Store) Save(name string, r io.Reader) (Item, error) {
	name, err := Clean(name)
	if err != nil {
		return Item{}, err
	}
	tmp, err := os.CreateTemp(s.dir, ".upload-*")
	if err != nil {
		return Item{}, err
	}
	defer os.Remove(tmp.Name())
	n, err := io.Copy(tmp, io.LimitReader(r, MaxBytes+1))
	tmp.Close()
	if err != nil {
		return Item{}, err
	}
	if n > MaxBytes {
		return Item{}, errors.New("That file is larger than 200 MB.")
	}
	f, err := os.Open(tmp.Name())
	if err != nil {
		return Item{}, err
	}
	_, perr := threemf.ReadFrom(f, n)
	f.Close()
	if perr != nil {
		return Item{}, perr
	}
	if err := os.Rename(tmp.Name(), filepath.Join(s.dir, name)); err != nil {
		return Item{}, err
	}
	s.mu.Lock()
	delete(s.cache, name)
	s.mu.Unlock()
	return s.item(name), nil
}

// SizeOf is the size of a file in the library, 0 when it is not there.
func (s *Store) SizeOf(name string) int64 {
	p, ok := s.path(name)
	if !ok {
		return 0
	}
	fi, err := os.Stat(p)
	if err != nil {
		return 0
	}
	return fi.Size()
}

func (s *Store) path(name string) (string, bool) {
	if name != filepath.Base(name) || strings.HasPrefix(name, ".") || !strings.HasSuffix(name, ".3mf") {
		return "", false
	}
	p := filepath.Join(s.dir, name)
	if _, err := os.Stat(p); err != nil {
		return "", false
	}
	return p, true
}

func (s *Store) parse(name string) (*threemf.Info, error) {
	p, ok := s.path(name)
	if !ok {
		return nil, errors.New("That file is not in the library.")
	}
	st, serr := os.Stat(p)
	if serr != nil { // the file was deleted a moment after path() saw it
		return nil, errors.New("That file is not in the library.")
	}
	s.mu.Lock()
	c, hit := s.cache[name]
	s.mu.Unlock()
	if hit && c.mod.Equal(st.ModTime()) && c.size == st.Size() {
		return c.info, c.err
	}
	f, err := os.Open(p)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	info, perr := threemf.ReadFrom(f, st.Size())
	s.mu.Lock()
	s.cache[name] = cached{st.ModTime(), st.Size(), info, perr}
	s.mu.Unlock()
	return info, perr
}

func (s *Store) item(name string) Item {
	it := Item{Name: name}
	if p, ok := s.path(name); ok {
		if st, err := os.Stat(p); err == nil {
			it.Size, it.Added = st.Size(), st.ModTime()
		}
	}
	if info, err := s.parse(name); err != nil {
		it.Error = err.Error()
	} else {
		it.Plates = info.Plates
	}
	return it
}

// List returns the library, newest first.
func (s *Store) List() []Item {
	es, _ := os.ReadDir(s.dir)
	out := []Item{}
	for _, e := range es {
		if !e.IsDir() && strings.HasSuffix(e.Name(), ".3mf") && !strings.HasPrefix(e.Name(), ".") {
			out = append(out, s.item(e.Name()))
		}
	}
	sort.Slice(out, func(i, j int) bool { return out[i].Added.After(out[j].Added) })
	return out
}

// File is the path of a library file, for code that reads it in place (the picture of a file with none of its own).
func (s *Store) File(name string) (string, bool) { return s.path(name) }

func (s *Store) Info(name string) (*threemf.Info, error) { return s.parse(name) }

func (s *Store) Thumb(name string, plate int) ([]byte, error) {
	p, ok := s.path(name)
	if !ok {
		return nil, errors.New("That file is not in the library.")
	}
	f, err := os.Open(p)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	st, _ := f.Stat()
	return threemf.ThumbnailFrom(f, st.Size(), plate)
}

// Open returns the file for uploading to the printer, with its size and MD5.
func (s *Store) Open(name string) (*os.File, int64, string, error) {
	p, ok := s.path(name)
	if !ok {
		return nil, 0, "", errors.New("That file is not in the library.")
	}
	f, err := os.Open(p)
	if err != nil {
		return nil, 0, "", err
	}
	h := md5.New()
	n, err := io.Copy(h, f)
	if err != nil {
		f.Close()
		return nil, 0, "", err
	}
	f.Seek(0, io.SeekStart)
	return f, n, hex.EncodeToString(h.Sum(nil)), nil
}

func (s *Store) Delete(name string) error {
	p, ok := s.path(name)
	if !ok {
		return errors.New("That file is not in the library.")
	}
	s.mu.Lock()
	delete(s.cache, name)
	s.mu.Unlock()
	return os.Remove(p)
}

// Find looks for the file of a running print by its name.
func (s *Store) Find(job string) (string, bool) {
	job = strings.ToLower(strings.TrimSpace(job))
	if job == "" {
		return "", false
	}
	for _, it := range s.List() {
		if strings.ToLower(printjob.SubtaskName(it.Name)) == job {
			return it.Name, true
		}
	}
	return "", false
}
