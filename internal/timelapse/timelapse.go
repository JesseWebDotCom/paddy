// Package timelapse saves a camera picture at each new layer of a print and
// plays the pictures back as a video stream. The pictures are already JPEGs,
// so no video encoder is needed: playback sends them one after another as
// Motion JPEG, which every browser shows in an ordinary image tag.
package timelapse

import (
	"fmt"
	"mime/multipart"
	"net/http"
	"net/textproto"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"sync"
	"time"
)

type Store struct {
	dir       string
	Keep      int // recordings kept
	MaxFrames int // pictures per recording
	Now       func() time.Time

	mu  sync.Mutex
	cur *rec
}

type rec struct {
	id string
	n  int
}

func Open(dir string) (*Store, error) {
	d := filepath.Join(dir, "timelapse")
	if err := os.MkdirAll(d, 0o700); err != nil {
		return nil, err
	}
	return &Store{dir: d, Keep: 5, MaxFrames: 800, Now: time.Now}, nil
}

var bad = regexp.MustCompile(`[^A-Za-z0-9._-]+`)

// Start begins a recording for a print and returns its id.
func (s *Store) Start(name string) string {
	name = strings.Trim(bad.ReplaceAllString(name, "-"), "-")
	if len(name) > 40 {
		name = name[:40]
	}
	if name == "" {
		name = "print"
	}
	id := s.Now().Format("20060102-150405") + "_" + name
	os.MkdirAll(filepath.Join(s.dir, id), 0o700)
	s.mu.Lock()
	s.cur = &rec{id: id}
	s.mu.Unlock()
	s.prune()
	return id
}

// Active is true while a recording is open.
func (s *Store) Active() bool { s.mu.Lock(); defer s.mu.Unlock(); return s.cur != nil }

// Frame adds a picture to the open recording. It reports whether it was kept.
func (s *Store) Frame(jpeg []byte) bool {
	if len(jpeg) < 4 || jpeg[0] != 0xff || jpeg[1] != 0xd8 {
		return false
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.cur == nil || s.cur.n >= s.MaxFrames {
		return false
	}
	p := filepath.Join(s.dir, s.cur.id, fmt.Sprintf("%05d.jpg", s.cur.n))
	if os.WriteFile(p, jpeg, 0o600) != nil {
		return false
	}
	s.cur.n++
	return true
}

// Finish closes the open recording.
func (s *Store) Finish() {
	s.mu.Lock()
	cur := s.cur
	s.cur = nil
	s.mu.Unlock()
	if cur != nil && cur.n < 2 { // not worth keeping
		os.RemoveAll(filepath.Join(s.dir, cur.id))
	}
}

type Item struct {
	ID     string `json:"id"`
	Name   string `json:"name"`
	When   string `json:"when"`
	Frames int    `json:"frames"`
	Live   bool   `json:"live"`
}

func (s *Store) ids() []string {
	es, _ := os.ReadDir(s.dir)
	var out []string
	for _, e := range es {
		if e.IsDir() {
			out = append(out, e.Name())
		}
	}
	sort.Strings(out)
	return out
}

func (s *Store) frames(id string) []string {
	es, _ := os.ReadDir(filepath.Join(s.dir, id))
	var out []string
	for _, e := range es {
		if strings.HasSuffix(e.Name(), ".jpg") {
			out = append(out, e.Name())
		}
	}
	sort.Strings(out)
	return out
}

func (s *Store) prune() {
	ids := s.ids()
	for len(ids) > s.Keep {
		os.RemoveAll(filepath.Join(s.dir, ids[0]))
		ids = ids[1:]
	}
}

// List returns the recordings, newest first.
func (s *Store) List() []Item {
	s.mu.Lock()
	live := ""
	if s.cur != nil {
		live = s.cur.id
	}
	s.mu.Unlock()
	ids := s.ids()
	out := []Item{}
	for i := len(ids) - 1; i >= 0; i-- {
		parts := strings.SplitN(ids[i], "_", 2)
		it := Item{ID: ids[i], Frames: len(s.frames(ids[i])), Live: ids[i] == live}
		if len(parts) == 2 {
			it.When, it.Name = parts[0], parts[1]
		}
		out = append(out, it)
	}
	return out
}

func (s *Store) valid(id string) bool {
	return id != "" && id == filepath.Base(id) && !strings.HasPrefix(id, ".") && func() bool { st, err := os.Stat(filepath.Join(s.dir, id)); return err == nil && st.IsDir() }()
}

func (s *Store) Delete(id string) bool {
	if !s.valid(id) {
		return false
	}
	s.mu.Lock()
	live := s.cur != nil && s.cur.id == id
	s.mu.Unlock()
	if live {
		return false
	}
	return os.RemoveAll(filepath.Join(s.dir, id)) == nil
}

// FramePath returns one picture, for a thumbnail.
func (s *Store) FramePath(id string, n int) (string, bool) {
	if !s.valid(id) {
		return "", false
	}
	f := s.frames(id)
	if n < 0 || n >= len(f) {
		return "", false
	}
	return filepath.Join(s.dir, id, f[n]), true
}

// Play streams a recording as Motion JPEG at fps pictures a second.
func (s *Store) Play(w http.ResponseWriter, r *http.Request, id string, fps int) {
	if !s.valid(id) {
		http.NotFound(w, r)
		return
	}
	if fps < 1 {
		fps = 1
	}
	if fps > 30 {
		fps = 30
	}
	mw := multipart.NewWriter(w)
	w.Header().Set("Content-Type", "multipart/x-mixed-replace; boundary="+mw.Boundary())
	w.Header().Set("Cache-Control", "no-cache")
	tick := time.NewTicker(time.Second / time.Duration(fps))
	defer tick.Stop()
	for _, f := range s.frames(id) {
		b, err := os.ReadFile(filepath.Join(s.dir, id, f))
		if err != nil {
			continue
		}
		pw, err := mw.CreatePart(textproto.MIMEHeader{"Content-Type": {"image/jpeg"}, "Content-Length": {fmt.Sprint(len(b))}})
		if err != nil {
			return
		}
		pw.Write(b)
		if fl, ok := w.(http.Flusher); ok {
			fl.Flush()
		}
		select {
		case <-r.Context().Done():
			return
		case <-tick.C:
		}
	}
	mw.Close()
}
