package server

import (
	"context"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/textproto"
	"strconv"
	"strings"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/timelapse"
)

// Fetching the printer's own timelapse videos. The P1S writes an MP4 to /timelapse on its SD card when a print
// ends. Fetching only reads (list and download); it removes the printer's copy only when the owner turned that on.

const maxVideoBytes = 2 << 30

// tlStatus is what the screens say about the last try.
type tlStatus struct {
	State   string    `json:"state"` // idle, ok, nosd, none, off, error, busy
	Message string    `json:"message"`
	Last    time.Time `json:"last"`
	Fetched int       `json:"fetched"` // new videos in the last try
}

func (s *Server) setTLStatus(st tlStatus) {
	st.Last = time.Now()
	s.jobs.tlStMu.Lock()
	s.jobs.tlStatus = st
	s.jobs.tlStMu.Unlock()
}

func (s *Server) getTLStatus() tlStatus {
	s.jobs.tlStMu.Lock()
	defer s.jobs.tlStMu.Unlock()
	st := s.jobs.tlStatus
	if st.State == "" {
		st = tlStatus{State: "idle", Message: "Not checked yet."}
	}
	return st
}

func isVideo(n string) bool { return timelapse.SafeVideoName(n) }

// SyncTimelapse copies new videos from the printer into the data folder. manual is a person asking; otherwise it
// needs the setting. It returns how many new videos it stored.
func (s *Server) SyncTimelapse(manual bool) int {
	j := &s.jobs
	if j.Timelapse == nil || j.Settings == nil {
		return 0
	}
	cfg := j.Settings.Get()
	if !manual && !cfg.TLFetch {
		return 0
	}
	if !j.tlMu.TryLock() {
		return 0
	}
	defer j.tlMu.Unlock()
	if j.OpenFiles == nil {
		s.setTLStatus(tlStatus{State: "off", Message: "Paddy cannot reach the printer's storage."})
		return 0
	}
	pf, err := j.OpenFiles()
	if err != nil {
		s.setTLStatus(tlStatus{State: "error", Message: "Could not reach the printer's storage. Try again in a minute."})
		return 0
	}
	defer pf.Close()
	es, err := pf.List("timelapse")
	var pe *textproto.Error
	if errors.As(err, &pe) && pe.Code == 550 {
		s.setTLStatus(tlStatus{State: "nosd", Message: "The printer has no SD card, or it has no timelapse folder yet. Put in an SD card and turn on Timelapse in Bambu Studio or on the printer."})
		return 0
	}
	if err != nil {
		s.setTLStatus(tlStatus{State: "error", Message: "Could not read the printer's timelapse folder. Try again in a minute."})
		return 0
	}
	var vids []string
	for _, e := range es {
		if !e.Dir && isVideo(e.Name) {
			vids = append(vids, e.Name)
		}
	}
	if len(vids) == 0 {
		s.purgeVideos()
		s.setTLStatus(tlStatus{State: "none", Message: "No timelapse videos on the printer yet. Turn on Timelapse in Bambu Studio or on the printer."})
		return 0
	}
	fetched, failed := 0, 0
	for _, n := range vids {
		if j.Timelapse.HasVideo(n) {
			continue
		}
		err := j.Timelapse.SaveVideo(n, func(w io.Writer) error {
			return pf.Retrieve("timelapse/"+n, w, maxVideoBytes)
		})
		if err != nil {
			failed++
			continue
		}
		fetched++
		if cfg.TLDeleteOnPrn {
			pf.Delete("timelapse/" + n)
		}
	}
	s.purgeVideos()
	msg := fmt.Sprintf("%d on the printer, %d new.", len(vids), fetched)
	st := "ok"
	if failed > 0 {
		st, msg = "error", msg+fmt.Sprintf(" %d could not be downloaded; they will be tried again.", failed)
	}
	s.setTLStatus(tlStatus{State: st, Message: msg, Fetched: fetched})
	return fetched
}

// purgeVideos applies "Keep timelapses for" and the size cap.
func (s *Server) purgeVideos() {
	if s.jobs.Timelapse == nil || s.jobs.Settings == nil {
		return
	}
	c := s.jobs.Settings.Get()
	s.jobs.Timelapse.PurgeVideos(time.Duration(c.TLKeepDays)*24*time.Hour, int64(c.TLMaxMB)<<20)
}

// syncAfterPrint tries a few times after a print ends: the printer takes a while to finish its video.
func (s *Server) syncAfterPrint() {
	if s.jobs.Settings == nil || !s.jobs.Settings.Get().TLFetch {
		return
	}
	for _, d := range []time.Duration{45 * time.Second, 3 * time.Minute, 8 * time.Minute} {
		time.Sleep(d)
		if s.SyncTimelapse(false) > 0 {
			return
		}
	}
}

// StartTimelapseSync runs the start-up fetch (for videos missed while Paddy was off) and the daily purge.
func (s *Server) StartTimelapseSync(ctx context.Context) {
	go func() {
		select {
		case <-ctx.Done():
			return
		case <-time.After(30 * time.Second):
		}
		s.SyncTimelapse(false)
		t := time.NewTicker(24 * time.Hour)
		defer t.Stop()
		for {
			select {
			case <-ctx.Done():
				return
			case <-t.C:
				s.purgeVideos()
				s.SyncTimelapse(false)
			}
		}
	}()
}

func (s *Server) tlVideoRoutes(mux *http.ServeMux, h func(http.HandlerFunc) http.Handler) {
	mux.Handle("/api/timelapse/videos", h(func(w http.ResponseWriter, r *http.Request) {
		c := s.jobs.Settings.Get()
		writeJSON(w, map[string]any{"videos": s.jobs.Timelapse.Videos(), "status": s.getTLStatus(), "fetch": c.TLFetch, "keepDays": c.TLKeepDays})
	}))
	mux.Handle("/api/timelapse/video", h(func(w http.ResponseWriter, r *http.Request) {
		p, ok := s.jobs.Timelapse.VideoPath(r.URL.Query().Get("name"))
		if !ok {
			http.NotFound(w, r)
			return
		}
		if r.URL.Query().Get("dl") == "1" {
			w.Header().Set("Content-Disposition", "attachment; filename="+strconv.Quote(r.URL.Query().Get("name")))
		}
		if strings.HasSuffix(strings.ToLower(p), ".avi") {
			w.Header().Set("Content-Type", "video/x-msvideo")
		} else {
			w.Header().Set("Content-Type", "video/mp4")
		}
		http.ServeFile(w, r, p) // handles Range, so a browser can seek
	}))
	mux.Handle("/api/timelapse/video/delete", h(func(w http.ResponseWriter, r *http.Request) {
		var q struct{ Name string }
		if !body(w, r, &q) {
			return
		}
		if !s.jobs.Timelapse.DeleteVideo(q.Name) {
			http.Error(w, "Could not delete that video.", 400)
			return
		}
		w.WriteHeader(204)
	}))
	mux.Handle("/api/timelapse/sync", h(func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodPost {
			http.Error(w, "POST only", 405)
			return
		}
		s.SyncTimelapse(true)
		writeJSON(w, s.getTLStatus())
	}))
}
