// Package server serves the touch UI and a small JSON API over one port.
package server

import (
	"encoding/json"
	"errors"
	"fmt"
	"github.com/JesseWebDotCom/paddy/help"
	"github.com/JesseWebDotCom/paddy/internal/region"
	"io/fs"
	"log"
	"net"
	"net/http"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/audit"
	"github.com/JesseWebDotCom/paddy/internal/auth"
	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/history"
	"github.com/JesseWebDotCom/paddy/internal/library"
	"github.com/JesseWebDotCom/paddy/internal/notify"
	"github.com/JesseWebDotCom/paddy/internal/people"
	"github.com/JesseWebDotCom/paddy/internal/queue"
	"github.com/JesseWebDotCom/paddy/internal/settings"
	"github.com/JesseWebDotCom/paddy/internal/snap"
	"github.com/JesseWebDotCom/paddy/internal/timelapse"
	"github.com/JesseWebDotCom/paddy/internal/version"
)

// Printer is anything that can receive a raw printer command.
type Printer interface{ Send([]byte) error }

// Camera starts streaming frames until stop is closed.
type Camera func(stop <-chan struct{}, onFrame func([]byte)) error

// Info describes this server for the Server screen.
type Info struct {
	Port    string // for example ":8080"
	HTTPS   bool
	Started time.Time
	// The printer this server talks to (shown on the Tab5's printer picker; the access code is never sent).
	PrinterIP, PrinterSerial string
}

const (
	maxStreams = 64 // open event streams
	maxViewers = 8  // open camera viewers
)

type Server struct {
	thumbMu     sync.Mutex
	thumbs      map[string][]byte // converted plate pictures (see thumbJPEG)
	picDir      string            // where MakerWorld covers are kept (see pictures.go); empty: never looked up
	renderMu    sync.Mutex        // one drawing of a model at a time
	renders     map[string][]byte // drawn pictures of models, by file (see pictures.go)
	camGrace    *time.Timer       // set while a stream with no viewers is kept warm
	soundTestAt atomic.Int64      // when the Tab5 test chime was last asked for (unix ms)
	tmu         sync.Mutex        // the timing of the last control tap, for the log
	cmdName     string
	cmdAt       time.Time
	cmdStep     int // 0 none, 1 sent, waiting for the printer's report, 2 report in, waiting for the push to the screen
	repAt       time.Time
	Store       *bambu.Store
	Printer     Printer
	Camera      Camera // nil when the model has no supported camera
	Web         fs.FS
	Auth        *auth.Auth // nil means no sign-in (tests only)
	Info        Info
	History     *history.Store // nil: no history
	People      *people.Store  // nil: no alert recipients
	Alerts      *notify.Notifier
	Audit       *audit.Log
	// ExtraFetchHosts and FetchTransport are for the demo, which fetches from made-up sites. Leave them empty.
	ExtraFetchHosts []string
	FetchTransport  http.RoundTripper
	Snap            *snap.Store
	// FirmwareDir holds the Tab5 build the screens may download (paddy-tab5.bin and manifest.json). Empty: no update route.
	FirmwareDir string
	// TestHooks turns on POST /api/tab5/nav (switch a Tab5 screen, start an install) for verification on a unit. Off unless
	// PADDY_TEST_HOOKS=1; the release firmware has the matching hook compiled out.
	TestHooks bool
	jobs      printJobs
	pw        *printWatch // AI Watch (printwatch.go); nil until EnableWatch
	pw0       sync.Mutex  // guards demoW
	demoW     string      // the demo's made-up AI Watch answer (SetDemoWatch)
	sf        safetyRun   // the heat and mechanical watchdogs (safety.go)
	hl        healthRun   // the Health page (health.go)
	// DataDir is the folder Paddy keeps its data in; the Health page reads how much room is left on its disk. Empty: unknown.
	DataDir   string
	tab5      tab5Screen
	tab5Boot_ tab5Boots
	soundRep  map[string]any // the last speaker report from a Tab5 (guarded by tab5Boot_.mu)

	mu        sync.Mutex
	subs      map[chan struct{}]struct{}
	viewers   int
	lightLeft atomic.Int64 // seconds until the light goes off by itself (0: not counting down), for the small line on the light button
	frame     []byte
	frameC    *sync.Cond
	stopCam   chan struct{}
}

func New(st *bambu.Store, p Printer, cam Camera, web fs.FS) *Server {
	s := &Server{Store: st, Printer: p, Camera: cam, Web: web, subs: map[chan struct{}]struct{}{}}
	s.frameC = sync.NewCond(&s.mu)
	return s
}

// Notify wakes every open event stream. Call it after the state changes.
func (s *Server) Notify() {
	s.tmu.Lock()
	if s.cmdStep == 1 && time.Since(s.cmdAt) < 10*time.Second {
		s.cmdStep, s.repAt = 2, time.Now()
		log.Printf("timing: %s: printer report applied %d ms after the tap", s.cmdName, time.Since(s.cmdAt).Milliseconds())
	}
	s.tmu.Unlock()
	help.NoteJob(s.Store.Snapshot().Job) // a new internal-looking job name goes to the log once
	s.mu.Lock()
	defer s.mu.Unlock()
	for c := range s.subs {
		select {
		case c <- struct{}{}:
		default:
		}
	}
}

func (s *Server) Handler() http.Handler {
	mux := http.NewServeMux()
	mux.Handle("/", static(http.FileServer(http.FS(s.Web))))
	// /send is the page a phone opens from the QR code: paste a link or choose a file to add to the library.
	mux.Handle("/send", http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		r2 := r.Clone(r.Context())
		r2.URL.Path = "/send.html"
		static(http.FileServer(http.FS(s.Web))).ServeHTTP(w, r2)
	}))
	guard := func(h http.Handler) http.Handler {
		if s.Auth == nil {
			return h
		}
		return s.Auth.Protect(h)
	}
	mux.Handle("/api/state", guard(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json")
		json.NewEncoder(w).Encode(s.snapshot())
	})))
	mux.Handle("/api/events", guard(http.HandlerFunc(s.events)))
	mux.Handle("/api/cmd", guard(http.HandlerFunc(s.cmd)))
	mux.Handle("/api/camera", guard(http.HandlerFunc(s.camera)))
	mux.Handle("/api/mascot/", guard(http.HandlerFunc(s.mascot))) // the Tab5's pose pictures (mascot.go)
	if s.Auth != nil {
		mux.HandleFunc("/api/login", s.Auth.Login)
		mux.HandleFunc("/api/session", s.Auth.Session)
		mux.HandleFunc("/api/proof", s.Auth.Proof)
		mux.HandleFunc("/api/logout", s.Auth.Logout)
		mux.Handle("/api/devices", guard(http.HandlerFunc(s.Auth.Devices)))
		mux.HandleFunc("/api/pair/request", s.Auth.PairRequest)
		mux.HandleFunc("/api/pair/poll", s.Auth.PairPoll)
		mux.Handle("/api/pair/pending", guard(http.HandlerFunc(s.Auth.PairPending)))
		mux.Handle("/api/pair/approve", guard(s.Auth.PairDecide(true)))
		mux.Handle("/api/pair/deny", guard(s.Auth.PairDecide(false)))
	}
	if s.History != nil {
		mux.Handle("/api/history", guard(http.HandlerFunc(s.History.HandleView)))
		mux.Handle("/api/maintenance/done", guard(http.HandlerFunc(s.History.HandleDone)))
	}
	if s.People != nil {
		s.peopleRoutes(mux, guard)
	}
	s.extraRoutes(mux, guard)
	s.watchRoutes(mux, guard)
	s.healthRoutes(mux, guard)
	s.firmwareRoutes(mux, guard)
	s.tab5Routes(mux, guard)
	s.tab5BootRoutes(mux, guard)
	if s.jobs.Library != nil {
		s.jobRoutes(mux, guard)
	}
	mux.HandleFunc("/healthz", s.healthz)
	mux.Handle("/api/server", guard(http.HandlerFunc(s.serverInfo)))
	mux.Handle("/api/printers", guard(http.HandlerFunc(s.printers)))
	return secure(mux)
}

func (s *Server) events(w http.ResponseWriter, r *http.Request) {
	fl, ok := w.(http.Flusher)
	if !ok {
		http.Error(w, "streaming unsupported", 500)
		return
	}
	w.Header().Set("Content-Type", "text/event-stream")
	w.Header().Set("Cache-Control", "no-cache")
	c := make(chan struct{}, 1)
	s.mu.Lock()
	if len(s.subs) >= maxStreams {
		s.mu.Unlock()
		http.Error(w, "Too many screens are connected. Close one and try again.", http.StatusServiceUnavailable)
		return
	}
	s.subs[c] = struct{}{}
	s.mu.Unlock()
	defer func() { s.mu.Lock(); delete(s.subs, c); s.mu.Unlock() }()
	send := func() {
		sn := s.snapshot()
		loc := s.location()
		now := time.Now().In(loc)
		zn, off := now.Zone()
		sn.SoundTest = s.soundTestAt.Load()
		sn.Now, sn.UTCOffset, sn.Zone, sn.ZoneName = now.Unix(), &off, zn, loc.String() // the Tab5 has no zone of its own: it takes the chosen zone's clock and offset
		// "Wake when someone is near": the server keeps it, every Tab5 follows it
		if s.jobs.Settings != nil {
			cfg := s.jobs.Settings.Get()
			on := cfg.Presence
			sn.Presence, sn.PresenceLevel = &on, cfg.PresenceLevel
			ab, df, dt := cfg.AutoBright, cfg.DarkFrom, cfg.DarkTo
			sn.AutoBright, sn.DarkFrom, sn.DarkTo = &ab, &df, &dt
			tips := cfg.PrintTips
			sn.PrintTips, sn.TipsHidden = &tips, cfg.TipsHidden
			ru := cfg.Resolve(region.System())
			c24 := ru.Clock24
			sn.TempUnit, sn.Clock24, sn.DateOrder, sn.RegionName = ru.Temp, &c24, ru.DateOrder, ru.Region.Name
		}
		if s.History != nil && (sn.Phase == "done" || sn.Phase == "failed") {
			if sec := s.History.LastSeconds(); sec >= 30 {
				sn.RanMin = (sec + 30) / 60
			}
		}
		sn.Watch = s.watchInfo()
		sn.LightOffIn = int(s.lightLeft.Load())
		sn.Issues = s.safetyIssues()
		sn.Health = s.healthStatus()
		b, _ := json.Marshal(sn)
		fmt.Fprintf(w, "data: %s\n\n", b)
		fl.Flush()
		s.tmu.Lock()
		if s.cmdStep == 2 {
			s.cmdStep = 0
			log.Printf("timing: %s: pushed to a screen %d ms after the tap (%d ms after the report)", s.cmdName, time.Since(s.cmdAt).Milliseconds(), time.Since(s.repAt).Milliseconds())
		}
		s.tmu.Unlock()
	}
	send()
	keep := time.NewTicker(20 * time.Second)
	defer keep.Stop()
	for {
		select {
		case <-r.Context().Done():
			return
		case <-c:
			send()
		case <-keep.C:
			fmt.Fprint(w, ": keep\n\n")
			fl.Flush()
		}
	}
}

type cmdReq struct {
	Action string `json:"action"`
	Value  int    `json:"value"`
	On     bool   `json:"on"`
	Kind   string `json:"kind"`
}

func (s *Server) cmd(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", 405)
		return
	}
	var q cmdReq
	if err := json.NewDecoder(http.MaxBytesReader(w, r.Body, 4096)).Decode(&q); err != nil {
		http.Error(w, "Could not read that command. Reload the page and try again.", 400)
		return
	}
	b, err := s.build(q)
	if err != nil {
		http.Error(w, err.Error(), 400)
		return
	}
	t0 := time.Now()
	s.tmu.Lock()
	s.cmdName, s.cmdAt, s.cmdStep = q.Action, t0, 1
	s.tmu.Unlock()
	if err := s.Printer.Send(b); err != nil {
		if errors.Is(err, errViewOnly) {
			http.Error(w, err.Error(), http.StatusConflict)
			return
		}
		http.Error(w, "The printer is not connected. Check that it is on and on your network.", 503)
		return
	}
	log.Printf("timing: %s: command published in %d ms", q.Action, time.Since(t0).Milliseconds())
	switch q.Action {
	case "light", "fan", "speed", "heat", "pause", "resume":
		// Ask for a full report right away: a light or fan change is not always sent back on its own, and the screens wait for it.
		go s.Printer.Send(bambu.PushAll())
	}
	if q.Action == "heat" {
		go s.confirmGcode(b, t0)
	}
	if s.Audit != nil {
		who := ""
		if s.Auth != nil {
			who = s.Auth.Who(r)
		}
		s.Audit.Add(who, describe(q))
	}
	w.WriteHeader(204)
}

// build maps a UI action to a printer command. Moving and extruding are
// refused unless the printer is idle (and, for the extruder, hot).
func (s *Server) build(q cmdReq) ([]byte, error) {
	switch q.Action {
	case "home", "move", "extrude":
		st := s.Store.Snapshot()
		if !st.Online {
			return nil, fmt.Errorf("The printer is offline.")
		}
		if st.Phase != "idle" && st.Phase != "done" && st.Phase != "failed" {
			return nil, fmt.Errorf("Wait until the printer is idle to move it.")
		}
		switch q.Action {
		case "home":
			return bambu.Home(), nil
		case "move":
			return bambu.Move(q.Kind, q.Value)
		default:
			if st.Nozzle.Now < 170 {
				return nil, fmt.Errorf("Heat the nozzle to at least %s first.", region.TempText(s.tempUnit(), 170))
			}
			return bambu.Extrude(q.Value)
		}
	}
	switch q.Action {
	case "pause":
		return bambu.Pause(), nil
	case "resume":
		return bambu.Resume(), nil
	case "stop":
		return bambu.Stop(), nil
	case "light":
		return bambu.Light(q.On), nil
	case "speed":
		if q.Value < 1 || q.Value > 4 {
			return nil, fmt.Errorf("speed must be 1 to 4")
		}
		return bambu.Speed(q.Value), nil
	case "fan":
		if q.Kind != "part" && q.Kind != "aux" && q.Kind != "exhaust" {
			return nil, fmt.Errorf("unknown fan")
		}
		return bambu.Fan(map[string]int{"part": 1, "aux": 2, "exhaust": 3}[q.Kind], q.Value), nil
	case "heat":
		return bambu.Heat(q.Kind, q.Value)
	}
	return nil, fmt.Errorf("unknown action %q", q.Action)
}

// camera relays one shared printer stream to any number of browsers as MJPEG.
func (s *Server) camera(w http.ResponseWriter, r *http.Request) {
	if s.Camera == nil {
		http.Error(w, "This printer model's camera is not supported yet.", 501)
		return
	}
	if !s.acquireCam() {
		http.Error(w, "Too many camera viewers. Close one and try again.", http.StatusServiceUnavailable)
		return
	}
	defer s.releaseCam()
	w.Header().Set("Content-Type", "multipart/x-mixed-replace; boundary=frame")
	w.Header().Set("Cache-Control", "no-cache")
	// Answer at once: the first picture can take several seconds (the printer's camera has to wake up), and a screen that
	// sees no answer in that time gives up, hangs up, and starts the wait over for ever.
	w.WriteHeader(http.StatusOK)
	if fl, ok := w.(http.Flusher); ok {
		fl.Flush()
	}
	go func() { <-r.Context().Done(); s.frameC.Broadcast() }()
	var last []byte
	for r.Context().Err() == nil {
		s.mu.Lock()
		for r.Context().Err() == nil && (len(s.frame) == 0 || &s.frame[0] == lastPtr(last)) {
			s.frameC.Wait()
		}
		f := s.frame
		s.mu.Unlock()
		if r.Context().Err() != nil {
			return
		}
		last = f
		fmt.Fprintf(w, "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %d\r\n\r\n", len(f))
		w.Write(f)
		fmt.Fprint(w, "\r\n")
		if fl, ok := w.(http.Flusher); ok {
			fl.Flush()
		}
	}
}

// acquireCam counts one more camera user and starts the camera if it was off.
// Anything that needs the camera (a viewer, a timelapse) holds it this way, so
// the printer sees exactly one connection.
func (s *Server) acquireCam() bool {
	if s.Camera == nil {
		return false
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.viewers >= maxViewers {
		return false
	}
	s.viewers++
	if s.viewers == 1 {
		if s.camGrace != nil && s.camGrace.Stop() && s.stopCam != nil {
			s.camGrace = nil // the stream was kept warm for exactly this: reuse it
			return true
		}
		s.camGrace = nil
		s.stopCam = make(chan struct{})
		go s.pump(s.stopCam)
	}
	return true
}

func (s *Server) releaseCam() {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.viewers--
	if s.viewers == 0 {
		// Keep the stream warm for a while: a screen that reconnects (or a retry) finds a picture waiting instead of
		// waiting for the printer's camera to wake up again.
		stop := s.stopCam
		s.camGrace = time.AfterFunc(camKeepWarm, func() {
			s.mu.Lock()
			defer s.mu.Unlock()
			if s.stopCam != stop { // a newer stream took over while this timer was firing: close the old one
				close(stop)
				return
			}
			if s.viewers == 0 {
				close(stop)
				s.camGrace = nil
			}
		})
	}
}

// camKeepWarm is how long the camera stream stays open after its last viewer leaves.
const camKeepWarm = 12 * time.Second

// latestFrame is the newest camera picture, or nil.
func (s *Server) latestFrame() []byte {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.frame
}

func lastPtr(b []byte) *byte {
	if len(b) == 0 {
		return nil
	}
	return &b[0]
}

func (s *Server) pump(stop chan struct{}) {
	for {
		s.Camera(stop, func(f []byte) {
			s.mu.Lock()
			s.frame = f
			s.mu.Unlock()
			s.frameC.Broadcast()
		})
		select {
		case <-stop:
			s.mu.Lock()
			s.frame = nil
			s.mu.Unlock()
			return
		case <-time.After(3 * time.Second):
		}
	}
}

// static serves the web files. Everything is revalidated so a new version of
// Paddy shows up right away, and the manifest gets its proper type.
func static(h http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Cache-Control", "no-cache")
		if strings.HasSuffix(r.URL.Path, ".webmanifest") {
			w.Header().Set("Content-Type", "application/manifest+json")
		}
		h.ServeHTTP(w, r)
	})
}

// secure adds the headers every response carries: a strict content policy
// (the app loads nothing from other sites), no sniffing, no framing, and the
// server's name.
func secure(h http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		hd := w.Header()
		script := "script-src 'self'"
		if strings.HasPrefix(r.URL.Path, "/tab5-view") { // the browser view of the Tab5 runs WebAssembly: allow that, and nothing else, on its own pages
			script = "script-src 'self' 'wasm-unsafe-eval'"
		}
		hd.Set("Content-Security-Policy", "default-src 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'; "+script+"; connect-src 'self'; manifest-src 'self'; worker-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'")
		hd.Set("X-Content-Type-Options", "nosniff")
		hd.Set("X-Frame-Options", "DENY")
		hd.Set("Referrer-Policy", "no-referrer")
		hd.Set("Server", "Paddy/"+version.String())
		h.ServeHTTP(w, r)
	})
}

// healthz answers without sign-in, for a monitor or a container check. It
// says nothing about the printer beyond whether it is connected.
func (s *Server) healthz(w http.ResponseWriter, r *http.Request) {
	st := "offline"
	if s.Store.Snapshot().Online {
		st = "online"
	}
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(map[string]string{"ok": "true", "version": version.String(), "printer": st})
}

// LANAddrs lists this machine's private IPv4 addresses.
func LANAddrs() []string {
	var out []string
	addrs, _ := net.InterfaceAddrs()
	for _, a := range addrs {
		if ipn, ok := a.(*net.IPNet); ok {
			if ip := ipn.IP.To4(); ip != nil && !ip.IsLoopback() && ip.IsPrivate() {
				out = append(out, ip.String())
			}
		}
	}
	return out
}

func (s *Server) serverInfo(w http.ResponseWriter, r *http.Request) {
	scheme := "http"
	if s.Info.HTTPS {
		scheme = "https"
	}
	var urls []string
	for _, a := range LANAddrs() {
		urls = append(urls, scheme+"://"+a+s.Info.Port)
	}
	devices := 0
	if s.Auth != nil {
		devices = s.Auth.DeviceCount()
	}
	out := map[string]any{
		"version": version.String(), "uptime": int(time.Since(s.Info.Started).Seconds()),
		"urls": urls, "https": s.Info.HTTPS, "devices": devices,
		"camera": s.Camera != nil, "signin": s.Auth != nil && !s.Auth.Open(),
	}
	if h := movedHome(r.Host, LANAddrs(), s.Info.Port, scheme); h != "" && len(urls) > 0 {
		out["home"] = h // a screen that reached this server through another address (a forwarder, an old IP) is told where the server really is
	}
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(out)
}

// movedHome returns this server's own address (scheme://ip:port) when the request came in under an IP address that is not one of
// this machine's own: a forwarder or a moved server. A name (paddy.local, a Tailscale name) and the server's own IPs return "".
func movedHome(reqHost string, own []string, port, scheme string) string {
	h := reqHost
	if i := strings.LastIndex(h, ":"); i >= 0 && !strings.Contains(h[i:], "]") {
		h = h[:i]
	}
	ip := net.ParseIP(strings.Trim(h, "[]"))
	if ip == nil || len(own) == 0 {
		return ""
	}
	for _, a := range own {
		if a == ip.String() {
			return ""
		}
	}
	return scheme + "://" + own[0] + port
}

// printers lists the printers this server knows: today one, shown on the Tab5's printer picker with what identifies it.
func (s *Server) printers(w http.ResponseWriter, r *http.Request) {
	st := s.Store.Snapshot()
	tail := s.Info.PrinterSerial
	if len(tail) > 4 {
		tail = tail[len(tail)-4:]
	}
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(map[string]any{"printers": []map[string]any{{
		"id": "main", "name": st.Name, "model": st.Model, "serialTail": tail, "ip": s.Info.PrinterIP,
		"online": st.Online, "firmware": st.Firmware, "current": true,
	}}})
}

// location is the time zone shown on every screen (see settings.Values.Zone). A server in a container is usually in UTC, so
// the owner's choice, or the first browser's zone, comes before the machine's own.
func (s *Server) location() *time.Location {
	if s.jobs.Settings == nil {
		return time.Local
	}
	return s.jobs.Settings.Get().Location()
}

// EnablePrintJobs turns on the library, queue, settings and timelapse.
func (s *Server) EnablePrintJobs(lib *library.Store, q *queue.Store, st *settings.Store, tl *timelapse.Store, open func() (PrinterFiles, error)) {
	s.jobs.Library, s.jobs.Queue, s.jobs.Settings, s.jobs.Timelapse, s.jobs.OpenFiles = lib, q, st, tl, open
}

// confirmGcode waits up to 10 seconds for the printer's own log to say it ran the gcode line ("ok: M140 S60"). If the log names the line without
// ok, or says nothing, the state carries a plain sentence for the screens; a later confirmed command clears it. The log lines stay in memory.
func (s *Server) confirmGcode(sent []byte, t0 time.Time) {
	var m struct {
		Print struct {
			Param string `json:"param"`
		} `json:"print"`
	}
	if json.Unmarshal(sent, &m) != nil || strings.TrimSpace(m.Print.Param) == "" {
		return
	}
	line := strings.TrimSpace(m.Print.Param)
	for i := 0; i < 20; i++ {
		switch s.Store.Echo(line, t0) {
		case "ok":
			s.Store.SetCmdEcho("")
			return
		case "failed":
			s.Store.SetCmdEcho("The printer did not accept the temperature change. Try again.")
			return
		}
		time.Sleep(500 * time.Millisecond)
	}
	if s.Store.SawEcho() { // a printer that never sends its log cannot confirm anything: say nothing rather than guess
		s.Store.SetCmdEcho("The printer did not confirm the temperature change. Check that it is on and try again.")
	}
}
