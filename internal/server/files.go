package server

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"github.com/JesseWebDotCom/paddy/internal/region"
	"io"
	"net/http"
	"path"
	"strconv"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/fetch"
	"github.com/JesseWebDotCom/paddy/internal/ftps"
	"github.com/JesseWebDotCom/paddy/internal/library"
	"github.com/JesseWebDotCom/paddy/internal/printjob"
	"github.com/JesseWebDotCom/paddy/internal/queue"
	"github.com/JesseWebDotCom/paddy/internal/settings"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
	"github.com/JesseWebDotCom/paddy/internal/timelapse"
)

// PrinterFiles is the printer's file storage, opened for one job.
type PrinterFiles interface {
	List(dir string) ([]ftps.Entry, error)
	Store(name string, r io.Reader) error
	Retrieve(name string, w io.Writer, max int64) error
	Delete(name string) error
	Close()
}

// printJobs groups what the print library, queue and timelapse need.
type printJobs struct {
	Library   *library.Store
	Queue     *queue.Store
	Settings  *settings.Store
	Timelapse *timelapse.Store
	// Fetcher downloads model files from links. nil: made from the settings when first needed (tests set their own).
	Fetcher *fetch.Fetcher
	// OpenFiles connects to the printer's storage. nil in demo mode.
	OpenFiles func() (PrinterFiles, error)

	tlMu     sync.Mutex // one fetch of the printer's timelapse videos at a time
	tlStMu   sync.Mutex
	tlStatus tlStatus

	// The printer's goroutine (PrintEvent, PrintTick) and the HTTP handlers both use these four, so they share one lock.
	mu            sync.Mutex
	awaitingClear bool
	lastLayer     int
	lastFrameAt   time.Time
	holdingCam    bool
}

func (j *printJobs) setAwaitingClear(v bool) { j.mu.Lock(); j.awaitingClear = v; j.mu.Unlock() }
func (j *printJobs) isAwaitingClear() bool   { j.mu.Lock(); defer j.mu.Unlock(); return j.awaitingClear }

// setHolding records whether the timelapse holds the camera and returns what it was before.
func (j *printJobs) setHolding(v bool) (was bool) {
	j.mu.Lock()
	defer j.mu.Unlock()
	was, j.holdingCam = j.holdingCam, v
	return was
}

func (s *Server) jobRoutes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	h := func(f http.HandlerFunc) http.Handler { return guard(f) }
	mux.Handle("/api/library", h(s.libList))
	mux.Handle("/api/library/upload", h(s.libUpload))
	mux.Handle("/api/library/fetch", h(s.libFetch))
	mux.Handle("/api/sites", h(s.sitesHandler))
	mux.Handle("/api/library/thumb", h(s.libThumb))
	mux.Handle("/api/print/info", h(s.printInfo))
	mux.Handle("/api/library/delete", h(s.libDelete))
	mux.Handle("/api/printer-files", h(s.printerFiles))
	mux.Handle("/api/print/check", h(s.printCheck))
	mux.Handle("/api/print/start", h(s.printStart))
	mux.Handle("/api/print/objects", h(s.printObjects))
	mux.Handle("/api/print/skip", h(s.printSkip))
	mux.Handle("/api/queue", h(s.queueList))
	mux.Handle("/api/queue/add", h(s.queueAdd))
	mux.Handle("/api/queue/remove", h(s.queueRemove))
	mux.Handle("/api/queue/schedule", h(s.queueSchedule))
	mux.Handle("/api/queue/start", h(s.queueStart))
	mux.Handle("/api/queue/dismiss", h(func(w http.ResponseWriter, r *http.Request) { s.jobs.setAwaitingClear(false); w.WriteHeader(204) }))
	mux.Handle("/api/settings", h(s.settingsHandler))
	mux.Handle("/api/region", h(s.regionHandler))
	mux.Handle("/api/timelapse", h(func(w http.ResponseWriter, r *http.Request) { writeJSON(w, s.jobs.Timelapse.List()) }))
	s.tlVideoRoutes(mux, h)
	mux.Handle("/api/timelapse/play", h(func(w http.ResponseWriter, r *http.Request) {
		fps, _ := strconv.Atoi(r.URL.Query().Get("fps"))
		if fps == 0 {
			fps = 10
		}
		s.jobs.Timelapse.Play(w, r, r.URL.Query().Get("id"), fps)
	}))
	mux.Handle("/api/timelapse/thumb", h(func(w http.ResponseWriter, r *http.Request) {
		n, _ := strconv.Atoi(r.URL.Query().Get("n"))
		p, ok := s.jobs.Timelapse.FramePath(r.URL.Query().Get("id"), n)
		if !ok {
			http.NotFound(w, r)
			return
		}
		w.Header().Set("Content-Type", "image/jpeg")
		http.ServeFile(w, r, p)
	}))
	mux.Handle("/api/timelapse/delete", h(func(w http.ResponseWriter, r *http.Request) {
		var q struct{ ID string }
		if r.Method != http.MethodPost || json.NewDecoder(http.MaxBytesReader(w, r.Body, 512)).Decode(&q) != nil || !s.jobs.Timelapse.Delete(q.ID) {
			http.Error(w, "Could not delete that recording.", 400)
			return
		}
		w.WriteHeader(204)
	}))
}

func (s *Server) who(r *http.Request) string {
	if s.Auth != nil {
		return s.Auth.Who(r)
	}
	return ""
}

func (s *Server) logAction(r *http.Request, what string) {
	if s.Audit != nil {
		s.Audit.Add(s.who(r), what)
	}
}

func body(w http.ResponseWriter, r *http.Request, v any) bool {
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", 405)
		return false
	}
	if err := json.NewDecoder(http.MaxBytesReader(w, r.Body, 64<<10)).Decode(v); err != nil {
		http.Error(w, "Could not read that. Try again.", 400)
		return false
	}
	return true
}

// ---- library ----

func (s *Server) libList(w http.ResponseWriter, r *http.Request) { writeJSON(w, s.jobs.Library.List()) }

func (s *Server) libUpload(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", 405)
		return
	}
	r.Body = http.MaxBytesReader(w, r.Body, library.MaxBytes+(1<<20))
	mr, err := r.MultipartReader()
	if err != nil {
		http.Error(w, "Choose a file to upload.", 400)
		return
	}
	for {
		part, err := mr.NextPart()
		if err != nil {
			http.Error(w, "Choose a file to upload.", 400)
			return
		}
		if part.FormName() != "file" || part.FileName() == "" {
			continue
		}
		it, err := s.jobs.Library.Save(part.FileName(), part)
		if err != nil {
			http.Error(w, err.Error(), 400)
			return
		}
		s.logAction(r, "added "+it.Name+" to the library")
		writeJSON(w, it)
		return
	}
}

func (s *Server) libThumb(w http.ResponseWriter, r *http.Request) {
	plate, _ := strconv.Atoi(r.URL.Query().Get("plate"))
	if plate == 0 {
		plate = 1
	}
	name := r.URL.Query().Get("name")
	plate, active := s.activePlate(name, plate)
	var b []byte // the slicer's own picture inside the file, when it has one
	if s.jobs.Library != nil {
		var err error
		b, err = s.jobs.Library.Thumb(name, plate)
		if err != nil { // a job name has no extension: try the file it came from
			for _, ext := range []string{".gcode.3mf", ".3mf"} {
				if b, err = s.jobs.Library.Thumb(name+ext, plate); err == nil {
					break
				}
			}
		}
		if err != nil {
			b = nil
		}
	}
	if b == nil { // a print that did not come from the library: its picture is in the file on the printer
		if pb, ok := s.printerThumb(name, plate); ok {
			b = pb
		}
	}
	b, rung := s.ladder(r.Context(), name, plate, b, active) // the file's picture, else (not for the print that is running) MakerWorld's cover, else one drawn from the file
	if b == nil {
		http.NotFound(w, r)
		return
	}
	w.Header().Set("X-Paddy-Picture", rung)
	if r.URL.Query().Get("fmt") == "jpg" { // the Tab5 decodes JPEG in hardware, not PNG
		max, _ := strconv.Atoi(r.URL.Query().Get("w"))
		j, jerr := s.thumbJPEG(b, name, plate, max)
		if jerr != nil {
			http.NotFound(w, r)
			return
		}
		w.Header().Set("Content-Type", "image/jpeg")
		w.Header().Set("Cache-Control", "private, max-age=3600")
		w.Write(j)
		return
	}
	b = flattenIfSeeThrough(b)
	w.Header().Set("Content-Type", http.DetectContentType(b))
	w.Header().Set("Cache-Control", "private, max-age=3600")
	w.Write(b)
}

func (s *Server) libDelete(w http.ResponseWriter, r *http.Request) {
	var q struct{ Name string }
	if !body(w, r, &q) {
		return
	}
	if err := s.jobs.Library.Delete(q.Name); err != nil {
		http.Error(w, err.Error(), 404)
		return
	}
	s.logAction(r, "removed "+q.Name+" from the library")
	w.WriteHeader(204)
}

// ---- the printer's own storage ----

func (s *Server) printerFiles(w http.ResponseWriter, r *http.Request) {
	if s.jobs.OpenFiles == nil {
		writeJSON(w, []any{})
		return
	}
	pf, err := s.jobs.OpenFiles()
	if err != nil {
		http.Error(w, "Could not reach the printer's storage: "+err.Error(), 502)
		return
	}
	defer pf.Close()
	type file struct {
		Name string `json:"name"`
		Path string `json:"path"`
		Size int64  `json:"size"`
	}
	out := []file{}
	for _, dir := range []string{"", "cache"} {
		es, err := pf.List(dir)
		if err != nil {
			continue
		}
		for _, e := range es {
			if !e.Dir && strings.HasSuffix(strings.ToLower(e.Name), ".3mf") {
				out = append(out, file{e.Name, path.Join(dir, e.Name), e.Size})
			}
		}
	}
	writeJSON(w, out)
}

// ---- starting a print ----

type startReq struct {
	printjob.Request
	Source  string `json:"source"` // "library" or "printer"
	QueueID string `json:"queueId"`
}

func (s *Server) plateFor(q startReq) *libPlate {
	if q.Source != "library" {
		return &libPlate{} // the printer's own files cannot be read here
	}
	info, err := s.jobs.Library.Info(q.Name)
	if err != nil {
		return &libPlate{err: err}
	}
	p, ok := info.Plate(max(q.Plate, 1))
	if !ok {
		return &libPlate{err: errors.New("That plate is not in the file.")}
	}
	return &libPlate{p: p, info: info, size: s.jobs.Library.SizeOf(q.Name)}
}

type libPlate struct {
	p    *threemf.Plate
	info *threemf.Info // the whole file: which printer it was sliced for, the nozzle and so on
	size int64
	err  error
}

func (s *Server) check(q startReq) (printjob.Result, error) {
	st := s.Store.Snapshot()
	lp := s.plateFor(q)
	if lp.err != nil {
		return printjob.Result{}, lp.err
	}
	if lp.p == nil { // a file on the printer: only the printer's state can be checked
		res := printjob.Result{Problems: []string{}, Warnings: []string{}}
		if !st.Online {
			res.Problems = append(res.Problems, "The printer is offline.")
		} else if st.Phase != "idle" && st.Phase != "done" && st.Phase != "failed" {
			res.Problems = append(res.Problems, "The printer is busy. Wait until it is idle.")
		}
		return res, nil
	}
	return printjob.CheckFile(lp.info, lp.p, q.Request, st, lp.size), nil
}

func (s *Server) printCheck(w http.ResponseWriter, r *http.Request) {
	var q startReq
	if !body(w, r, &q) {
		return
	}
	res, err := s.check(q)
	if err != nil {
		http.Error(w, err.Error(), 400)
		return
	}
	writeJSON(w, res)
}

// start uploads the file if the printer does not have it yet, then sends the
// start command. It returns a message for a person when it cannot.
func (s *Server) start(q startReq) (int, error) {
	res, err := s.check(q)
	if err != nil {
		return 400, err
	}
	if len(res.Problems) > 0 {
		// A blocker that is a judgment call (the wrong printer model, nozzle or too little filament) may be
		// confirmed past by the owner; a hard stop (offline, busy, an empty slot) may not.
		if !(q.Override && res.CanOverride) {
			return 409, errors.New(strings.Join(res.Problems, " "))
		}
	}
	if len(res.Warnings) > 0 && !q.Force {
		return 409, errors.New("Check this first: " + strings.Join(res.Warnings, " "))
	}
	md5 := ""
	req := q.Request
	if q.Source == "library" {
		f, size, sum, err := s.jobs.Library.Open(q.Name)
		if err != nil {
			return 400, err
		}
		defer f.Close()
		md5 = sum
		if s.jobs.OpenFiles == nil {
			return 503, errors.New("This server is not connected to a printer's storage.")
		}
		pf, err := s.jobs.OpenFiles()
		if err != nil {
			return 502, errors.New("Could not reach the printer's storage: " + err.Error())
		}
		defer pf.Close()
		have := false
		if es, err := pf.List(""); err == nil {
			for _, e := range es {
				if e.Name == q.Name && e.Size == size {
					have = true
				}
			}
		}
		if !have {
			if err := pf.Store(q.Name, f); err != nil {
				return 502, errors.New("The upload to the printer failed: " + err.Error())
			}
		}
	}
	if err := s.Printer.Send(printjob.ProjectFile(req, md5)); err != nil {
		return 503, errors.New("The printer is not connected. Check that it is on and on your network.")
	}
	s.jobs.setAwaitingClear(false)
	if q.QueueID != "" {
		s.jobs.Queue.Remove(q.QueueID)
	}
	return 0, nil
}

func (s *Server) printStart(w http.ResponseWriter, r *http.Request) {
	var q startReq
	if !body(w, r, &q) {
		return
	}
	if code, err := s.start(q); err != nil {
		http.Error(w, err.Error(), code)
		return
	}
	s.logAction(r, "started "+printjob.SubtaskName(q.Name))
	w.WriteHeader(204)
}

// ---- queue and schedule ----

type queueView struct {
	Items         []queue.Item `json:"items"`
	AwaitingClear bool         `json:"awaitingClear"`
	PrinterFree   bool         `json:"printerFree"`
}

func (s *Server) queueList(w http.ResponseWriter, r *http.Request) {
	// The question "is the plate clear?" only makes sense when the printer is
	// online and free. A print that began some other way, a printer that is
	// preparing, or one that dropped off the network, takes it away.
	items := s.jobs.Queue.List()
	st := s.Store.Snapshot()
	free := st.Online && (st.Phase == "idle" || st.Phase == "done" || st.Phase == "failed")
	writeJSON(w, queueView{items, s.jobs.isAwaitingClear() && free && len(items) > 0, free})
}

func (s *Server) queueAdd(w http.ResponseWriter, r *http.Request) {
	var q startReq
	if !body(w, r, &q) {
		return
	}
	if q.Source == "library" {
		if _, err := s.jobs.Library.Info(q.Name); err != nil {
			http.Error(w, err.Error(), 400)
			return
		}
	}
	it := s.jobs.Queue.Add(q.Request, s.who(r))
	s.logAction(r, "queued "+printjob.SubtaskName(q.Name))
	writeJSON(w, it)
}

func (s *Server) queueRemove(w http.ResponseWriter, r *http.Request) {
	var q struct{ ID string }
	if !body(w, r, &q) {
		return
	}
	if !s.jobs.Queue.Remove(q.ID) {
		http.Error(w, "That print is not in the queue.", 404)
		return
	}
	w.WriteHeader(204)
}

func (s *Server) queueSchedule(w http.ResponseWriter, r *http.Request) {
	var q struct {
		ID         string `json:"id"`
		StartAt    int64  `json:"startAt"`
		FinishBy   int64  `json:"finishBy"` // alternative: pick the start so it ends by this time
		PlateClear bool   `json:"plateClear"`
	}
	if !body(w, r, &q) {
		return
	}
	if q.FinishBy != 0 {
		it, ok := s.jobs.Queue.Get(q.ID)
		if !ok {
			http.Error(w, "That print is not in the queue.", 404)
			return
		}
		secs := s.estimateSeconds(it.Req)
		if secs == 0 {
			http.Error(w, "This file does not say how long it takes, so Paddy cannot work back from a finish time.", 400)
			return
		}
		q.StartAt = q.FinishBy - int64(secs)
	}
	if err := s.jobs.Queue.Schedule(q.ID, q.StartAt, q.PlateClear, time.Now()); err != nil {
		http.Error(w, err.Error(), 400)
		return
	}
	if q.StartAt != 0 {
		s.logAction(r, "scheduled a print to start at "+time.Unix(q.StartAt, 0).In(s.location()).Format("Mon 3:04 PM"))
	}
	writeJSON(w, map[string]int64{"startAt": q.StartAt})
}

// estimateSeconds is the file's predicted time, corrected by what past prints
// really took.
func (s *Server) estimateSeconds(r printjob.Request) int {
	info, err := s.jobs.Library.Info(r.Name)
	if err != nil {
		return 0
	}
	p, ok := info.Plate(max(r.Plate, 1))
	if !ok {
		return 0
	}
	secs := float64(p.Seconds)
	if s.History != nil {
		if v := s.History.View(); v.Samples >= 3 {
			secs *= v.Ratio
		}
	}
	return int(secs)
}

func (s *Server) queueStart(w http.ResponseWriter, r *http.Request) {
	var q struct {
		ID    string `json:"id"`
		Force bool   `json:"force"`
	}
	if !body(w, r, &q) {
		return
	}
	it, ok := s.jobs.Queue.Get(q.ID)
	if !ok {
		http.Error(w, "That print is not in the queue.", 404)
		return
	}
	sr := startReq{Request: it.Req, Source: "library", QueueID: it.ID}
	sr.Force = q.Force
	if code, err := s.start(sr); err != nil {
		http.Error(w, err.Error(), code)
		return
	}
	s.logAction(r, "started "+printjob.SubtaskName(it.Req.Name)+" from the queue")
	w.WriteHeader(204)
}

// RunScheduler starts scheduled prints when their time comes and the printer
// is free. It never starts anything that was not scheduled by a person who
// confirmed the plate was clear.
func (s *Server) RunScheduler(ctx context.Context) {
	t := time.NewTicker(20 * time.Second)
	defer t.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-t.C:
			s.schedulerTick(time.Now())
		}
	}
}

func (s *Server) schedulerTick(now time.Time) {
	if s.jobs.Queue == nil {
		return
	}
	for _, g := range s.jobs.Queue.Expire(now, 30*time.Minute) {
		if s.Audit != nil {
			s.Audit.Add("Paddy", "skipped the scheduled print "+printjob.SubtaskName(g.Req.Name)+" because the printer was busy")
		}
	}
	it, due := s.jobs.Queue.Due(now)
	if !due {
		return
	}
	sr := startReq{Request: it.Req, Source: "library", QueueID: it.ID}
	if code, err := s.start(sr); err != nil {
		_ = code // stays queued and tries again until it expires
		return
	}
	if s.Audit != nil {
		s.Audit.Add("Paddy", "started the scheduled print "+printjob.SubtaskName(it.Req.Name))
	}
}

// ---- skip objects ----

type objectsView struct {
	Found   bool             `json:"found"`
	Name    string           `json:"name,omitempty"`
	Plate   int              `json:"plate,omitempty"`
	ImageW  int              `json:"imageW,omitempty"`
	ImageH  int              `json:"imageH,omitempty"`
	Objects []threemf.Object `json:"objects,omitempty"`
}

func (s *Server) currentPlate() (string, *threemf.Plate, int) {
	st := s.Store.Snapshot()
	name, ok := s.jobs.Library.Find(st.Job)
	if !ok {
		return "", nil, 0
	}
	info, err := s.jobs.Library.Info(name)
	if err != nil {
		return "", nil, 0
	}
	n := max(st.Plate, 1)
	p, ok := info.Plate(n)
	if !ok {
		return "", nil, 0
	}
	return name, p, n
}

func (s *Server) printObjects(w http.ResponseWriter, r *http.Request) {
	name, p, n := s.currentPlate()
	if p == nil {
		writeJSON(w, objectsView{})
		return
	}
	skipped := map[int]bool{}
	for _, id := range s.Store.Snapshot().Skipped {
		skipped[id] = true
	}
	objs := append([]threemf.Object{}, p.Objects...)
	for i := range objs {
		objs[i].Skipped = objs[i].Skipped || skipped[objs[i].ID]
	}
	writeJSON(w, objectsView{true, name, n, p.ImageW, p.ImageH, objs})
}

func (s *Server) printSkip(w http.ResponseWriter, r *http.Request) {
	var q struct{ IDs []int }
	if !body(w, r, &q) {
		return
	}
	st := s.Store.Snapshot()
	if st.Phase != "printing" && st.Phase != "paused" {
		http.Error(w, "Objects can only be skipped during a print.", 400)
		return
	}
	_, p, _ := s.currentPlate()
	if p == nil {
		http.Error(w, "Paddy does not have this print's file. Add it to the library to skip objects.", 400)
		return
	}
	valid := map[int]bool{}
	for _, o := range p.Objects {
		valid[o.ID] = true
	}
	all := map[int]bool{}
	for _, id := range st.Skipped {
		all[id] = true
	}
	for _, id := range q.IDs {
		if !valid[id] {
			http.Error(w, "That object is not on this plate.", 400)
			return
		}
		all[id] = true
	}
	if len(all) >= len(p.Objects) {
		http.Error(w, "That would skip everything. Use Stop to end the print.", 400)
		return
	}
	var list []int
	for id := range all {
		list = append(list, id)
	}
	if err := s.Printer.Send(printjob.SkipObjects(list)); err != nil {
		http.Error(w, "The printer is not connected. Check that it is on and on your network.", 503)
		return
	}
	s.logAction(r, fmt.Sprintf("skipped %d object(s)", len(q.IDs)))
	w.WriteHeader(204)
}

// ---- settings ----

// regionHandler tells the screens the detected region, the units it gives, the owner's overrides and the list of countries for the Change option.
func (s *Server) regionHandler(w http.ResponseWriter, r *http.Request) {
	cfg := s.jobs.Settings.Get()
	writeJSON(w, map[string]any{"resolved": cfg.Resolve(region.System()), "region": cfg.Region, "tempUnit": cfg.TempUnit, "clock": cfg.Clock, "dateOrder": cfg.DateOrder, "currency": cfg.Currency, "weightOz": cfg.WeightOz, "countries": region.Countries()})
}

func (s *Server) settingsHandler(w http.ResponseWriter, r *http.Request) {
	if r.Method == http.MethodGet {
		writeJSON(w, s.jobs.Settings.Get())
		return
	}
	v := s.jobs.Settings.Get() // a field the caller leaves out keeps its value
	if !body(w, r, &v) {
		return
	}
	old := s.jobs.Settings.Get()
	v.Sites = old.Sites // the sites list has its own route; this one never changes it
	// The first browser to sign in tells us its zone; after that only the owner's own choice (Zone) changes what is shown.
	if old.ZoneHint != "" || old.Zone != "" {
		v.ZoneHint = old.ZoneHint
	}
	if err := s.jobs.Settings.Set(v); err != nil {
		http.Error(w, err.Error(), 400)
		return
	}
	if nw := s.jobs.Settings.Get(); nw.BarkURL != old.BarkURL && s.Alerts != nil {
		s.Alerts.SetBark(nw.BarkURL)
		s.Store.SetAlertsTo(s.Alerts.Destination())
		s.logAction(r, "Alert address changed (Bark)")
		s.Notify()
	}
	if nw := s.jobs.Settings.Get(); nw.PrintTips != old.PrintTips || strings.Join(nw.TipsHidden, ",") != strings.Join(old.TipsHidden, ",") {
		s.logAction(r, fmt.Sprintf("Print tips: %s, hidden for %q", map[bool]string{true: "on", false: "off"}[nw.PrintTips], nw.TipsHidden))
		s.Notify() // every screen hears the change at once
	}
	if nw := s.jobs.Settings.Get(); nw.AutoBright != old.AutoBright || nw.DarkFrom != old.DarkFrom || nw.DarkTo != old.DarkTo {
		s.logAction(r, fmt.Sprintf("Tab5 Auto appearance: auto brightness %s, dark from %02d:00 to %02d:00 when no camera works", map[bool]string{true: "on", false: "off"}[nw.AutoBright], nw.DarkFrom, nw.DarkTo))
		s.Notify() // every Tab5 hears the change at once
	}
	if nw := s.jobs.Settings.Get(); nw.Region != old.Region || nw.TempUnit != old.TempUnit || nw.Clock != old.Clock || nw.DateOrder != old.DateOrder || nw.WeightOz != old.WeightOz || nw.Currency != old.Currency {
		ru := nw.Resolve(region.System())
		s.logAction(r, fmt.Sprintf("Region and units: %s (%s), %s, %s hour clock, %s", ru.Region.Name, ru.Region.Source, ru.Temp, map[bool]string{true: "24", false: "12"}[ru.Clock24], ru.DateOrder))
		s.Notify() // every screen switches at once
	}
	if v.MWPics != old.MWPics {
		s.logAction(r, "Look up pictures on MakerWorld: "+map[bool]string{true: "on", false: "off"}[v.MWPics])
	}
	if v.Presence != old.Presence || v.PresenceLevel != old.PresenceLevel {
		s.logAction(r, fmt.Sprintf("Wake when someone is near: %s, sensitivity %d", map[bool]string{true: "on", false: "off"}[v.Presence], v.PresenceLevel))
		s.Notify() // every Tab5 hears the change at once
	}
	w.WriteHeader(204)
}

// ---- timelapse, and noticing when a print ends ----

// PrintEvent is called for every printer event. It records timelapse frames
// and remembers that the plate needs clearing before a queued print.
func (s *Server) PrintEvent(e events.Event, st bambu.State) {
	if s.jobs.Timelapse == nil {
		return
	}
	switch e.Type {
	case events.Started:
		s.jobs.setAwaitingClear(false)
		if s.jobs.Settings != nil && s.jobs.Settings.Get().Timelapse && s.jobs.Timelapse != nil && s.acquireCam() {
			s.jobs.Timelapse.Start(e.Job)
			s.jobs.mu.Lock()
			s.jobs.holdingCam, s.jobs.lastLayer = true, 0
			s.jobs.mu.Unlock()
		}
	case events.Done, events.Failed, events.Stopped:
		s.endTimelapse()
		go s.syncAfterPrint()
		if s.jobs.Queue != nil && len(s.jobs.Queue.List()) > 0 {
			s.jobs.setAwaitingClear(true)
		}
	}
}

func (s *Server) endTimelapse() {
	if s.jobs.setHolding(false) {
		s.jobs.Timelapse.Finish()
		s.releaseCam()
	}
}

// PrintTick is called whenever the printer's state changes; it takes a
// timelapse picture at each new layer (at most one every 4 seconds).
func (s *Server) PrintTick(st bambu.State) {
	s.jobs.mu.Lock()
	due := s.jobs.holdingCam && st.Layer > s.jobs.lastLayer && time.Since(s.jobs.lastFrameAt) >= 4*time.Second
	s.jobs.mu.Unlock()
	if !due {
		return
	}
	if f := s.latestFrame(); len(f) > 0 {
		s.jobs.Timelapse.Frame(f)
		s.jobs.mu.Lock()
		s.jobs.lastLayer, s.jobs.lastFrameAt = st.Layer, time.Now()
		s.jobs.mu.Unlock()
	}
}

// thumbJPEG converts a plate picture to a JPEG once and keeps the result (the Tab5 asks for the same pictures again and again).
func (s *Server) thumbJPEG(png []byte, name string, plate, max int) ([]byte, error) {
	key := fmt.Sprintf("%s|%d|%d|%d", name, plate, max, len(png))
	s.thumbMu.Lock()
	if j, ok := s.thumbs[key]; ok {
		s.thumbMu.Unlock()
		return j, nil
	}
	s.thumbMu.Unlock()
	j, err := pngToJPEG(png, max)
	if err != nil {
		return nil, err
	}
	s.thumbMu.Lock()
	if s.thumbs == nil || len(s.thumbs) >= 96 {
		s.thumbs = map[string][]byte{} // small: a few dozen pictures of a few KB each
	}
	s.thumbs[key] = j
	s.thumbMu.Unlock()
	return j, nil
}

// tempUnit is "C" or "F" by the Region and units setting.
func (s *Server) tempUnit() string {
	if s.jobs.Settings == nil {
		return "C"
	}
	return s.jobs.Settings.Get().Resolve(region.System()).Temp
}
