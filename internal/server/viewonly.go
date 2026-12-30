package server

import (
	"errors"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/settings"
)

var errViewOnly = errors.New("Your printer is in cloud mode, so Paddy can only watch it and switch the light. Change Printer control in Settings if this is wrong.")

// Gate stands between everything and the printer: in view only mode only report requests and the light get through.
type Gate struct {
	Next     Printer
	Store    *bambu.Store
	Settings *settings.Store
}

// ViewOnly says whether writes are refused right now.
func (g Gate) ViewOnly() bool {
	control := ""
	if g.Settings != nil {
		control = g.Settings.Get().Control
	}
	return settings.ViewOnly(control, g.Store.Snapshot().Signed)
}

// Send passes a request on to the printer unless it would change something in view only mode.
func (g Gate) Send(b []byte) error {
	if !bambu.IsRead(b) && !bambu.IsLight(b) && g.ViewOnly() {
		return errViewOnly
	}
	return g.Next.Send(b)
}

// snapshot is the state as screens get it, with view only filled in.
func (s *Server) snapshot() bambu.State {
	sn := s.Store.Snapshot()
	control := ""
	if s.jobs.Settings != nil {
		control = s.jobs.Settings.Get().Control
	}
	sn.ViewOnly = settings.ViewOnly(control, sn.Signed)
	return sn
}
