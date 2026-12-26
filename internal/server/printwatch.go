package server

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"log"
	"net/http"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/watch"
)

// AI Watch: while a print runs the server looks at one camera picture every few minutes and asks a vision model whether it still looks
// right. The answers are kept; a warning or a second failing answer in a row raises the usual alert. See internal/watch for the rules.

type printWatch struct {
	store *watch.Store
	tr    watch.Tracker
	hc    *http.Client
	busy  atomic.Bool

	mu          sync.Mutex
	lastRun     time.Time
	finalKey    string // the ended print that already got its last look
	alertAt     int64
	alertStatus string
	down        bool // the last look failed
	alertFrame  []byte
	plateJob    string
	plate       []byte
	fastUntil   time.Time // after a smoke or flame verdict: look every 30 seconds until then
	startKey    string    // the print that already had its look before starting
	flKey       string    // the print that already had its first-layer look
	// A suspicious verdict is unconfirmed until others agree. pending says so (the screens show only "checking again"), recheckAt is when to look again with a
	// fresh picture, prevFrame/prevAt are the picture that raised the doubt, which the re-check sends along with the new one.
	pending    bool
	votes      int
	need       int
	recheckAt  time.Time
	prevFrame  []byte
	prevAt     time.Time
	lastBad    watch.Verdict // the newest suspicious verdict (what a confirmed state reports)
	lastClass  string        // the class of the last look
	lastFrames int           // how many pictures the last look compared
	// AI Watch also manages the chamber light: when a look is too dark and the light is off, it turns the light on and remembers that it did; it turns it
	// off again at the end of the print only if it was the one that turned it on. If a person turns it off during the print, it stops for that print.
	lightOwned  bool
	lightKey    string
	lightAt     time.Time
	lightNoAuto string // the print where a person turned the light off after Paddy turned it on
}

// EnableWatch turns AI Watch on for this server (it still does nothing until the owner switches it on) and starts its timer.
func (s *Server) EnableWatch(st *watch.Store) {
	s.pw = &printWatch{store: st, hc: &http.Client{}}
	go func() {
		for range time.Tick(15 * time.Second) {
			s.watchTick(time.Now())
		}
	}()
}

// watchInfo is what each screen is told about AI Watch (nil when this server has none).
func (s *Server) watchInfo() *bambu.WatchInfo {
	if w := s.demoWatchInfo(); w != nil {
		return w
	}
	if s.pw == nil {
		return nil
	}
	cfg := s.pw.store.Config()
	w := &bambu.WatchInfo{On: cfg.On, Every: cfg.Minutes, Model: cfg.Model}
	if v, ok := s.pw.store.Last(); ok {
		w.Status, w.Problem, w.Reason, w.At = v.Status, v.Problem, v.Reason, v.At
		w.Conf = int(v.Confidence*100 + 0.5)
	}
	s.pw.mu.Lock()
	w.AlertAt, w.Alert, w.Down = s.pw.alertAt, s.pw.alertStatus, s.pw.down
	// Screens only ever see confirmed states: a single suspicious look is shown as "ok" with Checking set (the quiet "checking again" state).
	switch s.pw.tr.Confirmed() {
	case 0:
		if w.Status != "" && w.Status != "ok" {
			w.Status, w.Problem, w.Reason = "ok", "none", ""
		}
	case 1:
		w.Status, w.Problem, w.Reason = "warning", s.pw.lastBad.Problem, s.pw.lastBad.Reason
	default:
		w.Status, w.Problem, w.Reason = "failing", s.pw.lastBad.Problem, s.pw.lastBad.Reason
	}
	w.Checking = s.pw.pending || s.pw.busy.Load()
	w.Votes, w.Need, w.Class, w.Frames = s.pw.votes, s.pw.need, s.pw.lastClass, s.pw.lastFrames
	w.LightAuto = s.pw.lightOwned
	s.pw.mu.Unlock()
	return w
}

// watchTick looks once if AI Watch is on and a look is due: every N minutes while a print runs, and once more when it has ended.
func (s *Server) watchTick(now time.Time) {
	s.watchLight(now)
	pw := s.pw
	cfg := pw.store.Config()
	if !cfg.On || s.Camera == nil {
		return
	}
	st := s.Store.Snapshot()
	if !st.Online {
		return
	}
	pw.mu.Lock()
	redo := !pw.recheckAt.IsZero() && !now.Before(pw.recheckAt)
	if redo {
		pw.recheckAt = time.Time{}
	}
	pw.mu.Unlock()
	if redo && (st.Phase == "printing" || st.Phase == "paused" || st.Phase == "prepare") && pw.busy.CompareAndSwap(false, true) {
		go func() { // the second look at a doubt: a fresh picture, sent together with the first
			defer pw.busy.Store(false)
			if _, err := s.watchOnceStage(context.Background(), false, ""); err != nil {
				log.Printf("AI Watch: %v", err)
			}
		}()
		return
	}
	final := false
	stage := ""
	key := st.PrintID + "|" + st.Job
	switch st.Phase {
	case "prepare", "printing", "paused":
		// the looks with a question of their own: once before the print starts, once in the first layers
		pw.mu.Lock()
		switch {
		case st.Phase == "prepare" || st.Phase == "printing" && st.Layer <= 1 && st.Percent == 0:
			if pw.startKey != key {
				pw.startKey, stage = key, watch.StageStart
			}
		case st.Phase == "printing" && st.Layer >= 3 && st.Layer <= 5:
			if pw.flKey != key {
				pw.flKey, stage = key, watch.StageFirstLayer
			}
		}
		pw.mu.Unlock()
		if st.Phase == "prepare" && stage == "" {
			return
		}
	case "done", "failed":
		key := st.PrintID + "|" + st.Phase + "|" + st.Job
		pw.mu.Lock()
		again := pw.finalKey != key && st.EndedAt > 0 // an end the server saw happen, not one that was already there at start-up
		if again {
			pw.finalKey = key
		}
		pw.mu.Unlock()
		if !again {
			return
		}
		final = true
	default:
		return
	}
	pw.mu.Lock()
	every := time.Duration(cfg.Minutes) * time.Minute
	if now.Before(pw.fastUntil) {
		every = watch.EmergencyEvery // smoke or flame was just seen: keep looking closely for a while
	}
	if st.Phase == "printing" && st.Layer <= 5 && !cfg.NoPlateGuard && every > time.Minute {
		every = time.Minute // the first layers: a missing plate or a bad start shows here, so look every minute, not every few
	}
	due := final || stage != "" || now.Sub(pw.lastRun) >= every
	if due {
		pw.lastRun = now
	}
	pw.mu.Unlock()
	if !due || !pw.busy.CompareAndSwap(false, true) {
		return
	}
	go func() {
		defer pw.busy.Store(false)
		if _, err := s.watchOnceStage(context.Background(), final, stage); err != nil {
			log.Printf("AI Watch: %v", err)
		}
	}()
}

// grabFrame takes one camera picture. It holds the camera like a viewer would, so the printer still sees one connection.
func (s *Server) grabFrame() ([]byte, error) {
	if s.Camera == nil {
		return nil, errors.New("This printer model's camera is not supported yet.")
	}
	if !s.acquireCam() {
		return nil, errors.New("The camera is busy. Try again in a moment.")
	}
	defer s.releaseCam()
	for end := time.Now().Add(15 * time.Second); time.Now().Before(end); time.Sleep(100 * time.Millisecond) {
		if f := s.latestFrame(); len(f) > 0 {
			return append([]byte(nil), f...), nil
		}
	}
	return nil, errors.New("The camera did not send a picture. Check that the printer is on.")
}

func (s *Server) watchFilaments() []string {
	var out []string
	for _, t := range s.Store.Snapshot().Trays {
		if t.Active && t.Type != "" {
			out = append(out, strings.TrimSpace(t.Type+" "+t.Color))
		}
	}
	return out
}

// watchPlate is the picture of the finished plate for the running print, kept for the job (reading the print file takes a moment).
func (s *Server) watchPlate(job string, plate int) []byte {
	pw := s.pw
	pw.mu.Lock()
	if pw.plateJob == job {
		b := pw.plate
		pw.mu.Unlock()
		return b
	}
	pw.mu.Unlock()
	var out []byte
	if s.jobs.Library != nil {
		if b, ok := s.printerThumb(job, plate); ok {
			if j, err := pngToJPEG(b, 384); err == nil {
				out = j
			}
		}
	}
	pw.mu.Lock()
	pw.plateJob, pw.plate = job, out
	pw.mu.Unlock()
	return out
}

// watchOnce takes a picture, asks the model, and handles the answer.
func (s *Server) watchOnce(ctx context.Context, final bool) (watch.Verdict, error) {
	return s.watchOnceStage(ctx, final, "")
}

// watchOnceStage is watchOnce for a look with its own question: before the print (start), the first layers, or the end.
func (s *Server) watchOnceStage(ctx context.Context, final bool, stage string) (watch.Verdict, error) {
	if final {
		stage = watch.StageEnd
	}
	pw := s.pw
	cfg := pw.store.Config()
	frame, err := s.grabFrame()
	if err != nil {
		s.watchDown(true)
		return watch.Verdict{}, err
	}
	// A cheap check before the model sees the picture: judged on the lower two thirds only (a moving toolhead is normally blurred and never counts).
	// A smeared or dark picture is taken again up to 3 times; if it stays that way the look is recorded as a camera or a light finding without asking the model.
	var bad string
	for try := 0; ; try++ {
		sharp, mean, qerr := watch.Quality(frame)
		switch {
		case qerr != nil:
			bad = ""
		case mean < watch.DarkMean:
			bad = "dark"
		case sharp < watch.SharpMin:
			bad = "blur"
		default:
			bad = ""
		}
		if bad == "" || try >= 2 {
			break
		}
		time.Sleep(watchRetakeWait)
		if f, err := s.grabFrame(); err == nil {
			frame = f
		}
	}
	if bad != "" {
		s.watchDown(false)
		v := watch.Verdict{At: time.Now().Unix(), Job: s.Store.Snapshot().Job, Status: "warning", Problem: bad, Source: "check", Stage: stage, Frames: 1, Confidence: 1}
		v.Class = watch.ClassOf(v)
		v.Reason = "The picture is too dark to judge the print."
		if bad == "blur" {
			v.Reason = "The picture is blurred all over, so the part cannot be judged."
		}
		s.watchRecord(v, frame)
		return v, nil
	}
	st := s.Store.Snapshot()
	pw.mu.Lock()
	prev, prevAt := pw.prevFrame, pw.prevAt
	pw.mu.Unlock()
	in := watch.Input{Frame: frame, Job: st.Job, Filaments: s.watchFilaments(), Layer: st.Layer, Layers: st.Layers, Percent: st.Percent, Final: final}
	in.Stage = stage
	if len(prev) > 0 && !final && time.Since(prevAt) < 2*time.Minute {
		in.Prev, in.PrevAgo = prev, int(time.Since(prevAt).Seconds())
	}
	if st.Job != "" {
		in.Plate = s.watchPlate(st.Job, st.Plate)
		if stage == watch.StageStart {
			if inf := s.printFile(st.Job); inf != nil {
				in.BedType = inf.Project.BedType
			}
		}
	}
	v, err := watch.Ask(ctx, pw.hc, cfg, pw.store.Key(), in)
	if err != nil {
		s.watchDown(true)
		return watch.Verdict{}, err
	}
	s.watchDown(false)
	v.Stage = stage
	s.watchRecord(v, frame)
	return v, nil
}

// watchLight keeps the chamber light for AI Watch (see printWatch): it turns the light on during a print when a look is too dark and never when the printer is idle; the idle timeout in lightoff.go turns it off afterward. It sends the light command through the usual route and writes it in the activity
// log; it never sends anything else.
func (s *Server) watchLight(now time.Time) {
	pw := s.pw
	if pw == nil {
		return
	}
	cfg := pw.store.Config()
	st := s.Store.Snapshot()
	printing := st.Online && cfg.On && (st.Phase == "printing" || st.Phase == "prepare" || st.Phase == "paused")
	key := st.PrintID + "|" + st.Job
	act := ""
	pw.mu.Lock()
	switch {
	case !printing:
		pw.lightOwned = false // at the end of a print the usual idle timeout (Settings) turns the light off, the same for a light AI Watch turned on
	default:
		if pw.lightOwned && pw.lightKey == key && !st.Light && now.Sub(pw.lightAt) > 20*time.Second {
			pw.lightNoAuto, pw.lightOwned = key, false // a person turned it off: AI Watch leaves it for this print
		}
		if pw.lastClass == watch.ClassLight && !st.Light && pw.lightNoAuto != key && !pw.lightOwned {
			act = "on"
			pw.lightOwned, pw.lightKey, pw.lightAt = true, key, now
		}
	}
	pw.mu.Unlock()
	if act == "" || s.Printer == nil {
		return
	}
	b, err := s.build(cmdReq{Action: "light", On: act == "on"})
	if err != nil || s.Printer.Send(b) != nil {
		return
	}
	if s.Audit != nil {
		if act == "on" {
			s.Audit.Add("AI Watch", "AI Watch turned the light on")
		} else {
			s.Audit.Add("AI Watch", "AI Watch turned the light off")
		}
	}
	s.Notify()
}

// watchRetakeWait is how long to wait before taking a smeared or dark picture again (a variable so tests need not wait).
var watchRetakeWait = 4 * time.Second

// watchDown notes whether the last look failed, so the screens can show "AI not answering" instead of a stale "Watching".
func (s *Server) watchDown(down bool) {
	s.pw.mu.Lock()
	changed := s.pw.down != down
	s.pw.down = down
	s.pw.mu.Unlock()
	if changed {
		s.Notify()
	}
}

// watchRecord keeps a verdict (from the model or from an outside agent) and raises the alert when the rules say so.
func (s *Server) watchRecord(v watch.Verdict, frame []byte) {
	pw := s.pw
	cfg := pw.store.Config()
	var d watch.Decision
	if v.Problem != "plate-type" { // a plate-type doubt is for the Health page, never an alert
		d = pw.tr.Observe(v, cfg.Threshold)
	}
	alert := d.Alert
	v.Alerted = alert
	v.Votes, v.Need, v.Confirmed = d.Votes, d.Need, d.Level > 0
	pw.mu.Lock()
	cls := watch.ClassOf(v)
	pw.lastClass = cls
	pw.lastFrames = v.Frames
	if cls == watch.ClassPrint || cls == watch.ClassSafety { // camera, light and unclear looks leave the doubt about the print alone
		pw.pending, pw.votes, pw.need = d.Pending, d.Votes, d.Need
		switch {
		case v.Status == "ok":
			pw.votes, pw.need = 0, 0
			pw.recheckAt, pw.prevFrame = time.Time{}, nil
		default:
			pw.lastBad = v
			if d.Recheck > 0 {
				pw.recheckAt = time.Now().Add(d.Recheck)
				if len(frame) > 0 {
					pw.prevFrame, pw.prevAt = frame, time.Now()
				}
			} else {
				pw.recheckAt, pw.prevFrame = time.Time{}, nil
			}
		}
	}
	if watch.Emergency(v.Problem) && v.Status == "failing" && d.Level == 2 {
		pw.fastUntil = time.Now().Add(watch.EmergencySpan)
	}
	pw.mu.Unlock()
	pw.store.Add(v)
	if len(frame) > 0 {
		pw.store.SaveFrame(v, frame) // a flagged look keeps its picture and verdict, so a failed print leaves labelled footage
	}
	if alert {
		if len(frame) == 0 {
			frame = s.latestFrame()
		}
		pw.mu.Lock()
		lvlName := "warning" // the confirmed level, not the word of this one verdict
		if d.Level == 2 {
			lvlName = "failing"
		}
		pw.alertAt, pw.alertStatus, pw.alertFrame = time.Now().Unix(), lvlName, frame
		pw.mu.Unlock()
		detail := strings.ToUpper(lvlName[:1]) + lvlName[1:] + ": " + v.Reason
		if s.Audit != nil {
			s.Audit.Add("AI Watch", fmt.Sprintf("%s (%s, %s)", detail, v.Problem, v.Source))
		}
		if s.Alerts != nil {
			s.Alerts.Handle(events.Event{Type: events.Watch, Job: v.Job, Detail: detail, At: time.Now()})
		}
		// No build plate: pause, even with automatic pausing off, but only at the start of a print (heating, or the first layers). Later it only alerts.
		cur := s.Store.Snapshot()
		atStart := cur.Phase == "prepare" || cur.Phase == "printing" && cur.Layer <= 5
		plate := watch.PlateMissing(v.Problem) && !cfg.NoPlateGuard && atStart
		if (cfg.AutoPause || plate) && v.Status == "failing" && d.Level == 2 { // an error confirmed by several verdicts, never one picture
			if err := s.pausePrint("AI Watch paused the print: " + v.Reason); err != nil {
				log.Printf("AI Watch could not pause: %v", err)
			} else if s.Alerts != nil {
				s.Alerts.Handle(events.Event{Type: events.Watch, Job: v.Job, Detail: "Paused the print: " + v.Reason, At: time.Now()})
			}
		}
	}
	s.Notify()
}

// pausePrint sends the pause command. It is the one command AI Watch can send, and only when the owner turned automatic pausing on.
func (s *Server) pausePrint(why string) error {
	st := s.Store.Snapshot()
	if st.Phase != "printing" && st.Phase != "prepare" {
		return errors.New("The printer is not printing.")
	}
	b, err := s.build(cmdReq{Action: "pause"})
	if err != nil {
		return err
	}
	if err := s.Printer.Send(b); err != nil {
		return errors.New("The printer is not connected.")
	}
	if s.Audit != nil {
		s.Audit.Add("AI Watch", why)
	}
	return nil
}

// ---- routes ----

func (s *Server) watchRoutes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	mux.Handle("/api/watch", guard(http.HandlerFunc(s.watchSettings)))
	mux.Handle("/api/watch/history", guard(http.HandlerFunc(s.watchHistory)))
	mux.Handle("/api/watch/frame", guard(http.HandlerFunc(s.watchFrame)))
	mux.Handle("/api/watch/test", guard(http.HandlerFunc(s.watchTest)))
	// The last raw ams and vt_tray objects, serials and spool ids removed: read once to save a real report for tests. Read only.
	mux.Handle("/api/debug/ams", guard(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { writeJSON(w, s.Store.RawAMS()) })))
	mux.Handle("/api/watch/token", guard(http.HandlerFunc(s.watchToken)))
	mux.Handle("/mcp", http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { s.mcp(w, r, guard) }))
}

func (s *Server) controlOnly(w http.ResponseWriter, r *http.Request) bool {
	if s.Auth != nil && s.Auth.Role(r) == "view" {
		http.Error(w, "This screen is view only. Use the full PIN to change AI Watch.", http.StatusForbidden)
		return false
	}
	return true
}

func (s *Server) watchSettings(w http.ResponseWriter, r *http.Request) {
	if s.pw == nil {
		http.Error(w, "AI Watch is not on this server.", 404)
		return
	}
	pw := s.pw
	if r.Method == http.MethodGet {
		cfg := pw.store.Config()
		out := map[string]any{"config": cfg, "hasKey": pw.store.Key() != "", "info": s.watchInfo(), "camera": s.Camera != nil,
			"presets": map[string]any{"maipai": map[string]string{"url": watch.MaiPaiURL, "model": watch.MaiPaiModel}}, "confirmText": watch.ConfirmAutoPause}
		writeJSON(w, out)
		return
	}
	if !s.controlOnly(w, r) {
		return
	}
	var q struct {
		watch.Config
		Key     *string `json:"key"` // set when given; "" removes it
		Confirm string  `json:"confirm"`
	}
	q.Config = pw.store.Config() // what is left out keeps its value
	if !body(w, r, &q) {
		return
	}
	old := pw.store.Config()
	if q.AutoPause && !old.AutoPause && strings.TrimSpace(strings.ToLower(q.Confirm)) != watch.ConfirmAutoPause {
		http.Error(w, "To let AI Watch pause your prints, type: "+watch.ConfirmAutoPause, 400)
		return
	}
	if err := pw.store.SetConfig(q.Config); err != nil {
		http.Error(w, err.Error(), 400)
		return
	}
	if q.Key != nil {
		if err := pw.store.SetKey(*q.Key); err != nil {
			http.Error(w, err.Error(), 400)
			return
		}
		s.logAction(r, "AI Watch: the vision server key was "+map[bool]string{true: "set", false: "removed"}[strings.TrimSpace(*q.Key) != ""])
	}
	nw := pw.store.Config()
	if nw.On != old.On || nw.AutoPause != old.AutoPause || nw.URL != old.URL || nw.Provider != old.Provider {
		s.logAction(r, fmt.Sprintf("AI Watch: %s, asking %s at %s, pausing by itself %s", map[bool]string{true: "on", false: "off"}[nw.On], nw.Model, nw.URL, map[bool]string{true: "on", false: "off"}[nw.AutoPause]))
	}
	s.Notify()
	w.WriteHeader(204)
}

func (s *Server) watchHistory(w http.ResponseWriter, r *http.Request) {
	if s.pw == nil {
		http.Error(w, "AI Watch is not on this server.", 404)
		return
	}
	writeJSON(w, s.pw.store.History())
}

func (s *Server) watchFrame(w http.ResponseWriter, r *http.Request) {
	if s.pw == nil {
		http.NotFound(w, r)
		return
	}
	s.pw.mu.Lock()
	b := s.pw.alertFrame
	s.pw.mu.Unlock()
	if len(b) == 0 {
		http.NotFound(w, r)
		return
	}
	w.Header().Set("Content-Type", "image/jpeg")
	w.Header().Set("Cache-Control", "no-store")
	w.Write(b)
}

// watchTest looks once now, whatever the printer is doing, and answers the verdict. It is how the owner checks the address and the key.
func (s *Server) watchTest(w http.ResponseWriter, r *http.Request) {
	if s.pw == nil {
		http.Error(w, "AI Watch is not on this server.", 404)
		return
	}
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", 405)
		return
	}
	if !s.controlOnly(w, r) {
		return
	}
	if !s.pw.busy.CompareAndSwap(false, true) {
		http.Error(w, "AI Watch is looking right now. Try again in a moment.", 409)
		return
	}
	defer s.pw.busy.Store(false)
	st := s.Store.Snapshot()
	v, err := s.watchOnce(r.Context(), st.Phase == "done" || st.Phase == "failed")
	if err != nil {
		http.Error(w, err.Error(), 502)
		return
	}
	writeJSON(w, v)
}

func (s *Server) watchToken(w http.ResponseWriter, r *http.Request) {
	if s.pw == nil {
		http.Error(w, "AI Watch is not on this server.", 404)
		return
	}
	if !s.controlOnly(w, r) {
		return
	}
	if r.Method == http.MethodPost {
		s.pw.store.RotateToken()
		s.logAction(r, "AI Watch: the token for outside programs was replaced")
	}
	b, _ := json.Marshal(map[string]string{"token": s.pw.store.Token()})
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	w.Write(b)
}

// SetDemoWatch makes the demo's "ai-*" scenarios show a made-up AI Watch answer (watching, warning, failing, down) so every state of the AI
// icon and the print card can be seen without a camera or a model. An empty name clears it. Demo mode only.
func (s *Server) SetDemoWatch(name string) {
	s.pw0.Lock()
	s.demoW = name
	s.pw0.Unlock()
	s.Notify()
}

func (s *Server) demoWatchInfo() *bambu.WatchInfo {
	s.pw0.Lock()
	n := s.demoW
	s.pw0.Unlock()
	now := time.Now().Unix()
	w := &bambu.WatchInfo{On: true, Every: 3, Model: "demo-vision", At: now - 120, Status: "ok", Problem: "none", Reason: "The print looks fine.", Conf: 92}
	switch n {
	case "ai-watching":
	case "ai-warning":
		w.Status, w.Problem, w.Reason, w.Conf, w.AlertAt, w.Alert = "warning", "spaghetti", "Loose filament is starting to tangle near the nozzle.", 70, now-120, "warning"
	case "ai-error":
		w.Status, w.Problem, w.Reason, w.Conf, w.AlertAt, w.Alert = "failing", "spaghetti", "Filament is tangled around the nozzle and the part has come off the plate.", 90, now-120, "failing"
	case "ai-down":
		w.Down = true
	default:
		return nil
	}
	return w
}
