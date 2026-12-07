package server

import (
	"encoding/json"
	"fmt"
	"io"
	"log"
	"net/http"
	"os"
	"path/filepath"
	"strconv"
	"sync"
	"time"
)

// The Tab5 boot report. On every boot the Tab5 says what it is running and why it restarted, so a restart that nobody saw
// (a crash, a watchdog, a rollback, the two restarts of an update) can be read here instead of needing a cable. One line
// goes to the log per boot, and the last maxBoots reports are kept in memory and in tab5-boots.json beside the firmware
// folder so a server restart does not lose them.
const (
	maxBoots     = 50
	maxBootBytes = 4 << 10
)

type tab5Boots struct {
	mu   sync.Mutex
	list []map[string]any
	file string
	load bool
}

func (s *Server) bootsFile() string {
	if s.FirmwareDir == "" {
		return ""
	}
	return filepath.Join(filepath.Dir(s.FirmwareDir), "tab5-boots.json")
}

func (b *tab5Boots) ensure(file string) {
	if b.load {
		return
	}
	b.load, b.file = true, file
	if file == "" {
		return
	}
	if raw, err := os.ReadFile(file); err == nil {
		json.Unmarshal(raw, &b.list)
	}
}

func (s *Server) tab5BootRoutes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	mux.Handle("/api/tab5/boot", guard(http.HandlerFunc(s.tab5Boot)))
	mux.Handle("/api/tab5/boots", guard(http.HandlerFunc(s.tab5BootList)))
	mux.Handle("/api/tab5/sound", guard(http.HandlerFunc(s.tab5Sound)))
}

func (s *Server) tab5Boot(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", http.StatusMethodNotAllowed)
		return
	}
	b, err := io.ReadAll(http.MaxBytesReader(w, r.Body, maxBootBytes))
	var rec map[string]any
	if err != nil || json.Unmarshal(b, &rec) != nil || rec == nil {
		http.Error(w, "That is not a boot report. It is a small JSON object.", http.StatusBadRequest)
		return
	}
	if rec["kind"] == "touch" { // what the touch rules decided: one log line, not a boot record
		log.Printf("tab5 touch: version=%s %s", lq(rec["version"]), lq(rec["touch"]))
		w.WriteHeader(http.StatusNoContent)
		return
	}
	rec["at"] = time.Now().UTC().Format(time.RFC3339)
	t := &s.tab5Boot_
	t.mu.Lock()
	t.ensure(s.bootsFile())
	t.list = append(t.list, rec)
	if len(t.list) > maxBoots {
		t.list = t.list[len(t.list)-maxBoots:]
	}
	if t.file != "" {
		if raw, err := json.Marshal(t.list); err == nil {
			os.WriteFile(t.file, raw, 0o600)
		}
	}
	t.mu.Unlock()
	// The values came from the screen: quote them so a newline or a fake "log line" inside one stays inside one line.
	log.Printf("tab5 boot: version=%s reset=%s slot=%s ota=%s stage=%s expected=%s prev_up=%ss boots=%s int=%s psram=%s",
		lq(rec["version"]), lq(rec["reset"]), lq(rec["slot"]), lq(rec["ota_state"]), lq(rec["stage"]), lq(rec["expected"]), lq(rec["prev_uptime_s"]),
		lq(rec["boots"]), lq(rec["free_internal"]), lq(rec["free_psram"]))
	if rec["panic_pc"] != nil {
		log.Printf("tab5 panic: version=%s task=%s pc=%s ra=%s cause=%s tval=%s bt=%s", lq(rec["version"]), lq(rec["panic_task"]), lq(rec["panic_pc"]),
			lq(rec["panic_ra"]), lq(rec["panic_cause"]), lq(rec["panic_tval"]), lq(rec["panic_bt"]))
	}
	w.WriteHeader(http.StatusNoContent)
}

func (s *Server) tab5BootList(w http.ResponseWriter, r *http.Request) {
	t := &s.tab5Boot_
	t.mu.Lock()
	t.ensure(s.bootsFile())
	out := append([]map[string]any{}, t.list...)
	t.mu.Unlock()
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	json.NewEncoder(w).Encode(map[string]any{"boots": out})
}

// The Tab5 speaker. POST from the Tab5 says how its speaker started (ok or an error code) and is logged; GET returns the last
// report; POST with ?test=1 from a person asks every Tab5 screen to play its success chime (a way to check the speaker from here).
func (s *Server) tab5Sound(w http.ResponseWriter, r *http.Request) {
	switch {
	case r.Method == http.MethodGet:
		s.tab5Boot_.mu.Lock()
		rec := s.soundRep
		s.tab5Boot_.mu.Unlock()
		w.Header().Set("Content-Type", "application/json")
		json.NewEncoder(w).Encode(map[string]any{"last": rec, "testAt": s.soundTestAt.Load()})
	case r.Method == http.MethodPost && r.URL.Query().Get("test") == "1":
		s.soundTestAt.Store(time.Now().UnixMilli())
		s.Notify() // wake the open screens so the Tab5 hears it now
		w.WriteHeader(http.StatusNoContent)
	case r.Method == http.MethodPost:
		b, err := io.ReadAll(http.MaxBytesReader(w, r.Body, 1<<10))
		var rec map[string]any
		if err != nil || json.Unmarshal(b, &rec) != nil || rec == nil {
			http.Error(w, "That is not a sound report. It is a small JSON object.", http.StatusBadRequest)
			return
		}
		rec["at"] = time.Now().UTC().Format(time.RFC3339)
		s.tab5Boot_.mu.Lock()
		s.soundRep = rec
		s.tab5Boot_.mu.Unlock()
		log.Printf("tab5 speaker: ok=%v open=%v write=%v vol=%v mode=%v", rec["ok"], rec["open"], rec["write"], rec["vol"], rec["mode"])
		w.WriteHeader(http.StatusNoContent)
	default:
		http.Error(w, "GET or POST only", http.StatusMethodNotAllowed)
	}
}

// lq is a value from a client, made safe for one log line: printed, cut to 200 characters and quoted.
func lq(v any) string {
	t := fmt.Sprint(v)
	if r := []rune(t); len(r) > 200 {
		t = string(r[:200])
	}
	return strconv.Quote(t)
}
