package server

import (
	"io"
	"net/http"
	"strconv"
	"sync"
	"time"
)

// The Tab5 screen mirror. The Tab5 shows its own screen in a browser so nobody has to walk to the printer. The Tab5 only
// spends effort while someone is looking: it asks /api/tab5/want every few seconds, which answers 1 while a browser has
// fetched /api/tab5/screen in the last watchWindow. Then it posts a small JPEG of what is on its display. Nothing is
// stored on disk; the newest picture lives in memory.
const (
	maxScreenBytes = 512 << 10
	watchWindow    = 8 * time.Second
)

type tab5Screen struct {
	mu      sync.Mutex
	jpg     []byte
	at      time.Time
	watched time.Time
}

func (t *tab5Screen) wanted(now time.Time) bool {
	t.mu.Lock()
	defer t.mu.Unlock()
	return !t.watched.IsZero() && now.Sub(t.watched) < watchWindow
}

func (s *Server) tab5Routes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	mux.Handle("/api/tab5/want", guard(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "text/plain")
		w.Header().Set("Cache-Control", "no-store")
		if s.tab5.wanted(time.Now()) {
			w.Write([]byte("1"))
		} else {
			w.Write([]byte("0"))
		}
	})))
	mux.Handle("/api/tab5/screen", guard(http.HandlerFunc(s.tab5Screen)))
}

func (s *Server) tab5Screen(w http.ResponseWriter, r *http.Request) {
	t := &s.tab5
	switch r.Method {
	case http.MethodGet, http.MethodHead:
		t.mu.Lock()
		t.watched = time.Now() // asking for the picture is how the Tab5 learns someone is looking
		jpg, at := t.jpg, t.at
		t.mu.Unlock()
		if len(jpg) == 0 {
			http.Error(w, "The Tab5 has not sent its screen yet. Keep this page open; it sends within a few seconds.", http.StatusNotFound)
			return
		}
		w.Header().Set("Content-Type", "image/jpeg")
		w.Header().Set("Cache-Control", "no-store")
		w.Header().Set("X-Updated", strconv.FormatInt(at.Unix(), 10))
		w.Write(jpg)
	case http.MethodPost:
		b, err := io.ReadAll(http.MaxBytesReader(w, r.Body, maxScreenBytes))
		if err != nil || len(b) < 4 || b[0] != 0xFF || b[1] != 0xD8 {
			http.Error(w, "That is not a JPEG picture.", http.StatusBadRequest)
			return
		}
		t.mu.Lock()
		t.jpg, t.at = b, time.Now()
		t.mu.Unlock()
		w.WriteHeader(http.StatusNoContent)
	default:
		http.Error(w, "GET or POST only", http.StatusMethodNotAllowed)
	}
}
