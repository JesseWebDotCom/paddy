package server

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"net/http"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/health"
	"github.com/JesseWebDotCom/paddy/internal/watch"
)

// The Health page (internal/health): one row per check. The server keeps the camera and light checks fed with one picture every minute
// while a print runs (every 10 minutes otherwise), reads the print's 3MF once per print for what filament it wants, and shows the rows
// at /api/health. The worst status rides in the state stream as "health" so every screen's header icon can turn amber.

type healthRun struct {
	mu       sync.Mutex
	cfg      health.Config
	light    *health.Light
	cam      *health.Camera
	camRow   health.Row
	lightRow health.Row
	lastTry  time.Time
	failed   bool
	needsFor string
	needs    []health.Need
	bedType  string
	tab5Seen atomic.Int64 // unix nanoseconds of the last time a Tab5 asked this server for anything
}

func (s *Server) healthInit() {
	s.hl.mu.Lock()
	defer s.hl.mu.Unlock()
	if s.hl.light == nil {
		s.hl.cfg = health.DefaultConfig()
		s.hl.light, s.hl.cam = health.NewLight(s.hl.cfg), health.NewCamera(s.hl.cfg)
		s.hl.camRow = health.Row{ID: "camera", Group: "camera", Name: "Camera", Status: health.Gray, Title: "Camera not checked yet", Sub: "No picture yet"}
		s.hl.lightRow = health.Row{ID: "light", Group: "camera", Name: "Light", Status: health.Gray, Title: "Light not checked", Sub: "There is no camera picture to compare"}
	}
}

// RunHealth starts the loop that feeds the camera and light checks. It stops when ctx ends.
func (s *Server) RunHealth(ctx context.Context) {
	go func() {
		t := time.NewTicker(30 * time.Second)
		defer t.Stop()
		for {
			select {
			case <-ctx.Done():
				return
			case now := <-t.C:
				s.healthTick(now)
			}
		}
	}()
}

// healthTick takes one camera picture when one is due and feeds the checks.
func (s *Server) healthTick(now time.Time) {
	s.healthInit()
	st := s.Store.Snapshot()
	if !st.Online || s.Camera == nil {
		return
	}
	busy := st.Phase == "printing" || st.Phase == "prepare" || st.Phase == "paused"
	every := 10 * time.Minute
	if busy {
		every = time.Minute
	}
	s.hl.mu.Lock()
	due := s.hl.failed || now.Sub(s.hl.lastTry) >= every
	if due {
		s.hl.lastTry = now
	}
	s.hl.mu.Unlock()
	if !due {
		return
	}
	frame, err := s.grabFrame()
	if err != nil && strings.Contains(err.Error(), "busy") {
		return // a person is using the camera: not a fault
	}
	s.healthFeed(now, st.Light, frame, err)
	if busy && st.Job != "" {
		s.healthNeeds(st.Job, st.PrintID)
	}
	s.Notify()
}

// healthFeed gives one camera attempt to the camera and light checks.
func (s *Server) healthFeed(now time.Time, lightOn bool, frame []byte, err error) {
	s.healthInit()
	fp := ""
	if err == nil && len(frame) > 0 {
		sum := sha256.Sum256(frame)
		fp = hex.EncodeToString(sum[:])
	}
	mean := -1.0
	if fp != "" {
		if m, ok := health.Measure(frame); ok {
			mean = m.Mean
		}
	}
	s.hl.mu.Lock()
	defer s.hl.mu.Unlock()
	s.hl.camRow = s.hl.cam.Observe(now, frame, fp, err)
	s.hl.lightRow = s.hl.light.Observe(lightOn, mean)
	s.hl.failed = err != nil
}

// healthNeeds reads what filament the running print wants, once per print.
func (s *Server) healthNeeds(job, printID string) {
	key := job + "|" + printID
	s.hl.mu.Lock()
	if s.hl.needsFor == key {
		s.hl.mu.Unlock()
		return
	}
	s.hl.mu.Unlock()
	var needs []health.Need
	bed := ""
	if inf := s.printFile(job); inf != nil {
		bed = inf.Project.BedType
		pl := s.Store.Snapshot().Plate
		if pl < 1 {
			pl = 1
		}
		if p, ok := inf.Plate(pl); ok {
			for _, f := range p.Filaments {
				if f.UsedG > 0 || f.UsedM > 0 {
					needs = append(needs, health.Need{ID: f.ID, Type: f.Type, Color: f.Color, Grams: f.UsedG})
				}
			}
		}
	}
	s.hl.mu.Lock()
	s.hl.needsFor, s.hl.needs, s.hl.bedType = key, needs, bed
	s.hl.mu.Unlock()
}

// healthAI turns the Print watch answers about this print into rows.
func (s *Server) healthAI() []health.Row {
	group := "print"
	off := func(id, name string) health.Row {
		return health.Row{ID: id, Group: group, Name: name, Status: health.Gray, Title: name, Sub: "Needs Print watch: turn it on in Print watch"}
	}
	if s.pw == nil || !s.pw.store.Config().On {
		return []health.Row{off("firstlayer", "First layer"), off("plateclear", "Plate clear"), off("platetype", "Build plate"), off("partready", "Part ready")}
	}
	job := s.Store.Snapshot().Job
	latest := map[string]watch.Verdict{}
	for _, v := range s.pw.store.History() {
		if v.Stage != "" && v.Job == job && time.Since(time.Unix(v.At, 0)) < 12*time.Hour {
			latest[v.Stage] = v
		}
	}
	waits := func(id, name, when string) health.Row {
		return health.Row{ID: id, Group: group, Name: name, Status: health.Gray, Title: name, Sub: when}
	}
	var rows []health.Row
	if v, ok := latest[watch.StageFirstLayer]; !ok {
		rows = append(rows, waits("firstlayer", "First layer", "Checked in layers 1 to 3"))
	} else if v.Status == "ok" {
		rows = append(rows, health.Row{ID: "firstlayer", Group: group, Name: "First layer", Status: health.OK, Title: "First layer looks good", Sub: "The AI saw good sticking and no gaps"})
	} else {
		rows = append(rows, health.Row{ID: "firstlayer", Group: group, Name: "First layer", Status: health.Warn, Title: "First layer needs a look", Sub: "The AI saw weak sticking, gaps or blobs"})
	}
	v, ok := latest[watch.StageStart]
	switch {
	case !ok:
		rows = append(rows, waits("plateclear", "Plate clear", "Checked before a print starts"), waits("platetype", "Build plate", "Checked before a print starts"))
	default:
		if v.Problem == "plate-not-clear" {
			rows = append(rows, health.Row{ID: "plateclear", Group: group, Name: "Plate clear", Status: health.Warn, Title: "Something is on the plate", Sub: "Clear the plate before it prints"})
		} else {
			rows = append(rows, health.Row{ID: "plateclear", Group: group, Name: "Plate clear", Status: health.OK, Title: "Plate looked clear", Sub: "The AI saw nothing on it"})
		}
		if v.Problem == "plate-type" {
			rows = append(rows, health.Row{ID: "platetype", Group: group, Name: "Build plate", Status: health.Warn, Title: "Check the build plate", Sub: "The camera does not see the expected plate"})
		} else {
			rows = append(rows, health.Row{ID: "platetype", Group: group, Name: "Build plate", Status: health.OK, Title: "Build plate looked fine", Sub: "The camera cannot be sure which kind it is"})
		}
	}
	if v, ok := latest[watch.StageEnd]; !ok {
		rows = append(rows, waits("partready", "Part ready", "Checked when a print ends"))
	} else if v.Status == "ok" {
		rows = append(rows, health.Row{ID: "partready", Group: group, Name: "Part ready", Status: health.OK, Title: "Part looks ready to take off", Sub: "Let the plate cool first"})
	} else {
		rows = append(rows, health.Row{ID: "partready", Group: group, Name: "Part ready", Status: health.Warn, Title: "Check the part", Sub: "The AI saw a problem: look before you take it off"})
	}
	return rows
}

// healthRows is every row, in the order the page shows them.
func (s *Server) healthRows(now time.Time) []health.Row {
	s.healthInit()
	st := s.Store.Snapshot()
	s.hl.mu.Lock()
	cfg, camRow, lightRow, needs := s.hl.cfg, s.hl.camRow, s.hl.lightRow, s.hl.needs
	if s.hl.needsFor != st.Job+"|"+st.PrintID {
		needs = nil
	}
	s.hl.mu.Unlock()
	var trays []health.Tray
	for _, t := range st.Trays {
		if t.Unit == 0 {
			trays = append(trays, health.Tray{Slot: t.Slot, Type: t.Type, Color: t.Color, Remain: t.Remain, Weight: t.Weight, Humidity: t.Humidity})
		}
	}
	if st.Phase == "idle" || st.Phase == "done" || st.Phase == "failed" || st.Phase == "offline" {
		needs = nil
	}
	if s.Camera == nil {
		camRow = health.Row{ID: "camera", Group: "camera", Name: "Camera", Status: health.Gray, Title: "No camera support", Sub: "Paddy does not support this printer model's camera yet"}
		lightRow.Status, lightRow.Title, lightRow.Sub = health.Gray, "Light not checked", "There is no camera to compare"
	}
	rows := append([]health.Row{}, s.healthAI()...)
	rows = append(rows, camRow, lightRow)
	rows = append(rows, health.Filaments(cfg, trays, needs, st.Percent)...)
	// the printer's own faults, from the watchdogs' map
	faults := health.Row{ID: "faults", Group: "filament", Name: "Printer faults", Status: health.OK, Title: "No faults reported", Sub: "The printer has not reported a problem"}
	for _, is := range s.safetyIssues() {
		if strings.HasPrefix(is.ID, "hms-") {
			faults.Status, faults.Title, faults.Sub = health.Warn, is.Title, is.Sub
			if is.Level == "error" {
				faults.Status = health.Bad
			}
			break
		}
	}
	rows = append(rows, faults)
	h := health.House{Online: st.Online, FirmwareNew: st.FirmwareNew, DiskPercent: s.diskFreePercent()}
	fmt.Sscanf(st.Wifi, "%ddBm", &h.WifiDBm)
	if h.WifiDBm == 0 {
		fmt.Sscanf(st.Wifi, "%d", &h.WifiDBm)
	}
	if seen := s.hl.tab5Seen.Load(); seen > 0 {
		h.Tab5Seen, h.Tab5Ago = true, now.Sub(time.Unix(0, seen))
	}
	if s.pw != nil {
		h.AIOn = s.pw.store.Config().On
		s.pw.mu.Lock()
		h.AIDown = s.pw.down
		s.pw.mu.Unlock()
		h.AICamera, h.AILight = s.pw.tr.Findings()
		s.pw.mu.Lock()
		h.AILightOff = s.pw.lightNoAuto != "" && s.pw.lightNoAuto == st.PrintID+"|"+st.Job && !st.Light
		s.pw.mu.Unlock()
	}
	return append(rows, health.Housekeeping(cfg, h)...)
}

// healthStatus is the worst status, for the header icon: "ok", "warn" or "bad".
func (s *Server) healthStatus() string { return health.Worst(s.healthRows(time.Now())) }

func (s *Server) healthRoutes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	mux.Handle("/api/health", guard(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		rows := s.healthRows(time.Now())
		writeJSON(w, map[string]any{"status": health.Worst(rows), "rows": rows})
	})))
}
