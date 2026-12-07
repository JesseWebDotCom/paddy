package server

import (
	"encoding/json"
	"fmt"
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
	mu        sync.Mutex
	jpg       []byte
	at        time.Time
	watched   time.Time
	navSeq    int
	navScreen string
	navAt     time.Time
}

func (t *tab5Screen) wanted(now time.Time) bool {
	t.mu.Lock()
	defer t.mu.Unlock()
	return !t.watched.IsZero() && now.Sub(t.watched) < watchWindow
}

func (s *Server) tab5Routes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	mux.Handle("/api/tab5/want", guard(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		s.hl.tab5Seen.Store(time.Now().UnixNano()) // only a Tab5 asks this: the Health page shows when it last did
		w.Header().Set("Content-Type", "text/plain")
		w.Header().Set("Cache-Control", "no-store")
		if s.tab5.wanted(time.Now()) {
			if seq, screen, ok := s.tab5.pendingNav(time.Now()); ok {
				fmt.Fprintf(w, "1|%d|%s", seq, screen)
			} else {
				w.Write([]byte("1"))
			}
		} else {
			w.Write([]byte("0"))
		}
	})))
	mux.Handle("/api/tab5/screen", guard(http.HandlerFunc(s.tab5Screen)))
	mux.Handle("/api/tab5/nav", guard(http.HandlerFunc(s.tab5Nav)))
}

// navScreens are the screen names the Tab5 knows (SCREEN_NAMES in paddy_ui.c) that the test hook may show.
var navScreens = map[string]bool{"home": true, "details": true, "camera": true, "controls": true, "filaments": true, "settings": true,
	"display": true, "network": true, "move": true, "history": true, "maint": true, "library": true, "file": true, "queue": true,
	"objects": true, "timelapse": true, "costs": true, "devices": true, "people": true, "find": true, "wifi": true, "printers": true,
	"printer": true, "notices": true, "activity": true, "sounds": true, "photos": true, "health": true, "saver": true, "awake": true, "clean": true}

func (t *tab5Screen) pendingNav(now time.Time) (int, string, bool) {
	t.mu.Lock()
	defer t.mu.Unlock()
	if t.navSeq == 0 || now.Sub(t.navAt) > 30*time.Second {
		return 0, "", false
	}
	return t.navSeq, t.navScreen, true
}

// tab5Nav is a test hook: POST {"screen":"find"} asks the Tab5 to show that screen the way a tap would. It also counts as
// watching, so the picture starts. Signed-in sessions only, never a view-only one (see auth.go).
func (s *Server) tab5Nav(w http.ResponseWriter, r *http.Request) {
	if !s.TestHooks {
		http.NotFound(w, r)
		return
	}
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", http.StatusMethodNotAllowed)
		return
	}
	var q struct {
		Screen  string `json:"screen"`
		Version string `json:"version"`
		Force   bool   `json:"force"` // the owner said to install during a print: nothing is sent to the printer, only our connection drops for a minute
	}
	if json.NewDecoder(http.MaxBytesReader(w, r.Body, 1<<10)).Decode(&q) != nil || (!navScreens[q.Screen] && q.Screen != "install") {
		http.Error(w, "Name one of the Tab5's screens, for example {\"screen\":\"find\"}, or {\"screen\":\"install\",\"version\":\"abc1234\"}.", http.StatusBadRequest)
		return
	}
	if q.Screen == "install" {
		// Test hook: the same install a tap on Install starts, only for the version published right now and only while the
		// printer is idle (nothing printing, so the Tab5 is not needed for a print). The Tab5's own 30 s confirm and rollback stay.
		fi, ok := s.readFirmware()
		if !ok || q.Version == "" || q.Version != fi.Version {
			http.Error(w, "Name the published version to install.", http.StatusConflict)
			return
		}
		if st := s.Store.Snapshot(); !q.Force && (!st.Online || (st.Phase != "idle" && st.Phase != "done" && st.Phase != "failed")) {
			http.Error(w, "The printer is busy or offline. Install when it is idle.", http.StatusConflict)
			return
		}
	}
	t := &s.tab5
	t.mu.Lock()
	t.navSeq++
	t.navScreen, t.navAt, t.watched = q.Screen, time.Now(), time.Now()
	t.mu.Unlock()
	w.WriteHeader(http.StatusNoContent)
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
