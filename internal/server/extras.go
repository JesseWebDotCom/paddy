package server

import (
	"fmt"
	"github.com/JesseWebDotCom/paddy/internal/region"
	"net/http"
	"time"
)

// extraRoutes adds the activity log, photos and screen roles.
func (s *Server) extraRoutes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	if s.Audit != nil {
		mux.Handle("/api/audit", guard(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			writeJSON(w, s.Audit.Recent(40))
		})))
	}
	if s.Snap != nil {
		mux.Handle("/api/snapshots", guard(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			writeJSON(w, s.Snap.List())
		})))
		mux.Handle("/api/snapshots/get", guard(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			p, ok := s.Snap.Path(r.URL.Query().Get("name"))
			if !ok {
				http.NotFound(w, r)
				return
			}
			w.Header().Set("Content-Type", "image/jpeg")
			w.Header().Set("Cache-Control", "private, max-age=86400")
			http.ServeFile(w, r, p)
		})))
	}
	if s.Auth != nil {
		mux.Handle("/api/devices/role", guard(http.HandlerFunc(s.Auth.SetRole)))
	}
}

// Capture saves a photo from the camera. If someone is already watching it
// uses the latest picture; otherwise it opens the camera just long enough for
// one frame. label is done, failed or runout.
func (s *Server) Capture(label, job string) {
	if s.Camera == nil || s.Snap == nil {
		return
	}
	s.mu.Lock()
	frame, viewers := s.frame, s.viewers
	s.mu.Unlock()
	if viewers > 0 && len(frame) > 0 {
		s.Snap.Save(label, job, frame)
		return
	}
	got := make(chan []byte, 1)
	stop := make(chan struct{})
	defer close(stop)
	go s.Camera(stop, func(b []byte) {
		select {
		case got <- b:
		default:
		}
	})
	select {
	case b := <-got:
		s.Snap.Save(label, job, b)
	case <-time.After(12 * time.Second):
	}
}

// describe says what a command did, in words for the activity log.
func describe(q cmdReq) string {
	switch q.Action {
	case "pause":
		return "paused the print"
	case "resume":
		return "resumed the print"
	case "stop":
		return "stopped the print"
	case "light":
		if q.On {
			return "turned the light on"
		}
		return "turned the light off"
	case "speed":
		return fmt.Sprintf("set the speed to %s", []string{"", "Silent", "Standard", "Sport", "Ludicrous"}[q.Value%5])
	case "fan":
		return fmt.Sprintf("set the %s fan to %d%%", q.Kind, q.Value)
	case "heat":
		return fmt.Sprintf("set the %s to %s", q.Kind, region.TempText(currentUnit(), float64(q.Value)))
	case "home":
		return "homed the printer"
	case "move":
		return fmt.Sprintf("moved %s by %d mm", q.Kind, q.Value)
	case "extrude":
		if q.Value < 0 {
			return fmt.Sprintf("retracted %d mm of filament", -q.Value)
		}
		return fmt.Sprintf("extruded %d mm of filament", q.Value)
	}
	return q.Action
}
