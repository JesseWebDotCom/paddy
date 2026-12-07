// Package history remembers finished prints and counts print hours, so the
// screen can show statistics and maintenance reminders based on real use.
package history

import (
	"bufio"
	"encoding/json"
	"net/http"
	"os"
	"path/filepath"
	"sort"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
)

type Print struct {
	Name    string    `json:"name"`
	Start   time.Time `json:"start"`
	End     time.Time `json:"end"`
	Seconds int       `json:"seconds"`
	Result  string    `json:"result"` // done, failed, stopped
	Layers  int       `json:"layers"`
	Est     int       `json:"est,omitempty"` // what the printer first estimated in total, in seconds
}

// Task is a maintenance job with a suggested interval in print hours.
// The intervals are starting points, not Bambu's official numbers.
type Task struct {
	ID    string  `json:"id"`
	Name  string  `json:"name"`
	Hours float64 `json:"hours"`
}

var Tasks = []Task{
	{"rods", "Clean the carbon rods", 100},
	{"screws", "Lubricate the lead screws", 200},
	{"plate", "Wash the build plate", 20},
	{"nozzle", "Check the nozzle for wear", 300},
	{"filter", "Replace the carbon filter", 500},
}

type Store struct {
	dir  string
	mu   sync.Mutex
	list []Print
	cur  *Print
	done map[string]float64 // task id -> print hours when last done
	Now  func() time.Time
	// Learned says whether the owner turned on "Use my learned finish times". Nil or false: the ratio sent to screens is exactly 1, so every
	// screen shows the printer's own estimate.
	Learned func() bool
}

func Open(dir string) (*Store, error) {
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return nil, err
	}
	s := &Store{dir: dir, done: map[string]float64{}, Now: time.Now}
	if f, err := os.Open(filepath.Join(dir, "history.jsonl")); err == nil {
		defer f.Close()
		sc := bufio.NewScanner(f)
		for sc.Scan() {
			var p Print
			if json.Unmarshal(sc.Bytes(), &p) == nil {
				s.list = append(s.list, p)
			}
		}
	}
	if b, err := os.ReadFile(filepath.Join(dir, "maintenance.json")); err == nil {
		json.Unmarshal(b, &s.done)
	}
	return s, nil
}

// Tick notes the printer's first estimate of a print, so Paddy can learn how
// much to trust it.
func (s *Store) Tick(st bambu.State) {
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.cur != nil && s.cur.Est == 0 && st.Percent >= 2 && st.Minutes > 0 {
		s.cur.Est = int(s.Now().Sub(s.cur.Start).Seconds()) + st.Minutes*60
	}
}

// Handle records print starts and ends from events.
func (s *Store) Handle(e events.Event) {
	s.mu.Lock()
	defer s.mu.Unlock()
	switch e.Type {
	case events.Started:
		s.cur = &Print{Name: e.Job, Start: e.At, Layers: e.Layers}
	case events.Done, events.Failed, events.Stopped:
		if s.cur == nil {
			return
		}
		p := *s.cur
		s.cur = nil
		if e.Job != "" {
			p.Name = e.Job
		}
		if p.Name == "" {
			p.Name = "Print"
		}
		p.End = e.At
		p.Seconds = int(p.End.Sub(p.Start).Seconds())
		p.Result = string(e.Type)
		s.list = append(s.list, p)
		if f, err := os.OpenFile(filepath.Join(s.dir, "history.jsonl"), os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0o600); err == nil {
			b, _ := json.Marshal(p)
			f.Write(append(b, '\n'))
			f.Close()
		}
	}
}

// LastSeconds is how long the most recent finished print ran, in seconds; 0 when there is none.
func (s *Store) LastSeconds() int {
	s.mu.Lock()
	defer s.mu.Unlock()
	if len(s.list) == 0 {
		return 0
	}
	return s.list[len(s.list)-1].Seconds
}

func (s *Store) hours() float64 { // caller holds s.mu
	sec := 0
	for _, p := range s.list {
		sec += p.Seconds
	}
	if s.cur != nil {
		sec += int(s.Now().Sub(s.cur.Start).Seconds())
	}
	return float64(sec) / 3600
}

type Totals struct {
	Hours      float64 `json:"hours"`
	Prints     int     `json:"prints"`
	Done       int     `json:"done"`
	Failed     int     `json:"failed"`
	SuccessPct int     `json:"successPct"`
}

// Use is how much was printed over a window of days.
type Use struct {
	Prints int     `json:"prints"`
	Hours  float64 `json:"hours"`
}

type Maint struct {
	Task
	SinceHours float64 `json:"sinceHours"`
	Due        bool    `json:"due"`
	Soon       bool    `json:"soon"` // within 10 percent of the interval
}

type View struct {
	// Ratio is what screens multiply the printer's estimate by. It is exactly 1 unless the owner turned on "Use my learned finish times" and
	// at least minSamples long finished prints are known; then it is the median of how long they really took compared with the printer's
	// first estimate (1.1 means 10 percent longer), clamped to 0.85 to 1.25. Samples is how many such prints are known; Learned says
	// whether the setting is on.
	Ratio   float64 `json:"ratio"`
	Samples int     `json:"samples"`
	Learned bool    `json:"learned"`
	Prints  []Print `json:"prints"`
	Totals  Totals  `json:"totals"`
	// Week and Month are the prints that ended in the last 7 and 30 days.
	Week        Use     `json:"week"`
	Month       Use     `json:"month"`
	Maintenance []Maint `json:"maintenance"`
}

func (s *Store) View() View {
	s.mu.Lock()
	defer s.mu.Unlock()
	v := View{Prints: []Print{}, Ratio: 1}
	v.Ratio, v.Samples = s.ratio()
	v.Learned = s.Learned != nil && s.Learned()
	if !v.Learned {
		v.Ratio = 1 // the default: the printer's own estimate, as the Bambu app shows it
	}
	h := s.hours()
	v.Totals.Hours = h
	for _, p := range s.list {
		v.Totals.Prints++
		if p.Result == "done" {
			v.Totals.Done++
		} else {
			v.Totals.Failed++
		}
	}
	now := s.Now()
	for _, p := range s.list {
		age := now.Sub(p.End)
		if age < 0 || age > 30*24*time.Hour {
			continue
		}
		v.Month.Prints++
		v.Month.Hours += float64(p.Seconds) / 3600
		if age <= 7*24*time.Hour {
			v.Week.Prints++
			v.Week.Hours += float64(p.Seconds) / 3600
		}
	}
	if v.Totals.Prints > 0 {
		v.Totals.SuccessPct = v.Totals.Done * 100 / v.Totals.Prints
	}
	n := len(s.list)
	for i := n - 1; i >= 0 && len(v.Prints) < 50; i-- {
		v.Prints = append(v.Prints, s.list[i])
	}
	for _, t := range Tasks {
		since := h - s.done[t.ID]
		v.Maintenance = append(v.Maintenance, Maint{Task: t, SinceHours: since, Due: since >= t.Hours, Soon: since >= t.Hours*0.9})
	}
	sort.SliceStable(v.Maintenance, func(i, j int) bool {
		return v.Maintenance[i].SinceHours/v.Maintenance[i].Hours > v.Maintenance[j].SinceHours/v.Maintenance[j].Hours
	})
	return v
}

const (
	minSamples = 5       // fewer long finished prints than this: no correction
	maxSamples = 10      // the last this many count
	minEstSecs = 20 * 60 // a print the printer estimated under 20 minutes is not a sample (and is never corrected)
	ratioLow   = 0.85
	ratioHigh  = 1.25
)

// ratio is the median of seconds over the printer's first estimate across the last maxSamples prints that finished (result done, never failed,
// stopped or cancelled), had an estimate of at least 20 minutes and ran at least half of it (a print that "finished" far short of its
// estimate was cut off, not learned from). Fewer than minSamples: 1. The result is clamped to 0.85..1.25.
func (s *Store) ratio() (float64, int) { // caller holds s.mu
	var r []float64
	for i := len(s.list) - 1; i >= 0 && len(r) < maxSamples; i-- {
		p := s.list[i]
		if p.Result == "done" && p.Est >= minEstSecs && p.Seconds > 0 && float64(p.Seconds) >= 0.5*float64(p.Est) {
			r = append(r, float64(p.Seconds)/float64(p.Est))
		}
	}
	if len(r) < minSamples {
		return 1, len(r)
	}
	sort.Float64s(r)
	m := r[len(r)/2]
	if len(r)%2 == 0 {
		m = (r[len(r)/2-1] + r[len(r)/2]) / 2
	}
	if m < ratioLow {
		m = ratioLow
	}
	if m > ratioHigh {
		m = ratioHigh
	}
	return m, len(r)
}

// MarkDone resets a maintenance task's counter.
func (s *Store) MarkDone(id string) bool {
	known := false
	for _, t := range Tasks {
		known = known || t.ID == id
	}
	if !known {
		return false
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	s.done[id] = s.hours()
	b, _ := json.Marshal(s.done)
	os.WriteFile(filepath.Join(s.dir, "maintenance.json"), b, 0o600)
	return true
}

// HandleView serves GET /api/history.
func (s *Store) HandleView(w http.ResponseWriter, r *http.Request) {
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(s.View())
}

// HandleDone serves POST /api/maintenance/done {"id":"rods"}.
func (s *Store) HandleDone(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", 405)
		return
	}
	var q struct{ ID string }
	json.NewDecoder(http.MaxBytesReader(w, r.Body, 512)).Decode(&q)
	if !s.MarkDone(q.ID) {
		http.Error(w, "Unknown task.", 404)
		return
	}
	w.WriteHeader(204)
}
