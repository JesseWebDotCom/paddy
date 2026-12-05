package server

import (
	"errors"
	"net/http"
	"net/url"
	"path"
	"strings"

	"github.com/JesseWebDotCom/paddy/help"
	"github.com/JesseWebDotCom/paddy/internal/fetch"
	"github.com/JesseWebDotCom/paddy/internal/library"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

func (s *Server) fetcher() *fetch.Fetcher {
	if s.jobs.Fetcher == nil {
		f := fetch.New(func() []string { return append(s.jobs.Settings.FetchHosts(), s.ExtraFetchHosts...) })
		f.Transport = s.FetchTransport
		s.jobs.Fetcher = f
	}
	return s.jobs.Fetcher
}

type fetchReq struct {
	URL string `json:"url"`
}

// fetchReply tells a person what happened, in words. Saved is true only when a sliced file is now in the library.
type fetchReply struct {
	Saved   bool          `json:"saved"`
	Kind    string        `json:"kind"` // 3mf, stl, gcode, page
	Name    string        `json:"name,omitempty"`
	Message string        `json:"message"`
	Item    *library.Item `json:"item,omitempty"`
}

var fileExt = map[string]bool{".3mf": true, ".stl": true, ".gcode": true}

// looksLikeAPage is true for a link to a model page (no file name at the end). Those need a person to
// download in a browser, because the sites block scripts and some want a login.
func looksLikeAPage(u *url.URL) bool {
	e := strings.ToLower(path.Ext(u.Path))
	if fileExt[e] || e == ".zip" {
		return false
	}
	p := strings.ToLower(u.Path)
	return e == "" || e == ".html" || strings.Contains(p, "/model") || strings.Contains(p, "/thing:") || strings.Contains(p, "/print-profile")
}

// libFetch downloads a model file from a link into the library. It never starts a print: the file goes
// through the same check sheet as any other.
func (s *Server) libFetch(w http.ResponseWriter, r *http.Request) {
	var q fetchReq
	if !body(w, r, &q) {
		return
	}
	f := s.fetcher()
	u, err := f.CheckURL(q.URL)
	if err != nil {
		s.logAction(r, "tried to fetch a link that was refused ("+hostOnly(q.URL)+")")
		http.Error(w, err.Error(), 400)
		return
	}
	if looksLikeAPage(u) {
		writeJSON(w, fetchReply{Kind: "page", Message: "That is a page about a model, not the file. Open it in your browser, download the .3mf file, then choose it here (Choose a file). " +
			"If the site offers a sliced .3mf for your printer, pick that one. An STL has to be sliced first."})
		return
	}
	file, err := f.Download(r.Context(), u.String())
	if err != nil {
		s.logAction(r, "tried to fetch a file from "+u.Hostname()+" and it did not work")
		var pe *fetch.Error
		if errors.As(err, &pe) {
			http.Error(w, pe.Msg, 400)
		} else {
			http.Error(w, "The download did not work.", 502)
		}
		return
	}
	defer file.Close()
	rep := fetchReply{Kind: string(file.Kind), Name: file.Name}
	switch file.Kind {
	case fetch.STL:
		rep.Message = "This is an STL model, which has to be sliced before it can print. Paddy cannot slice. Open it in Bambu Studio or Orca, slice it for your printer and send the .gcode.3mf here, or use a sliced 3MF from the model's page."
	case fetch.GCode:
		rep.Message = "This is plain G-code. It does not say which printer it is for, so Paddy will not send it. Slice the model in Bambu Studio and export a .gcode.3mf file."
	default:
		fh, err := file.Open()
		if err != nil {
			http.Error(w, "Paddy could not read the file.", 500)
			return
		}
		it, err := s.jobs.Library.Save(file.Name, fh)
		fh.Close()
		if err != nil {
			if errors.Is(err, threemf.ErrNotSliced) {
				rep.Message = "This .3mf is a model, not a sliced file. Open it in Bambu Studio, slice it for your printer, and export the .gcode.3mf file."
				rep.Kind = "model3mf"
				writeJSON(w, rep)
				return
			}
			http.Error(w, err.Error(), 400)
			return
		}
		s.logAction(r, "fetched "+it.Name+" from "+u.Hostname()+" into the library")
		rep.Saved, rep.Item = true, &it
		rep.Message = "Added " + strings.TrimSuffix(strings.TrimSuffix(it.Name, ".3mf"), ".gcode") + " to the library. Open it to check it against your printer. Nothing starts by itself."
	}
	s.logAction(r, "fetched a "+string(file.Kind)+" file from "+u.Hostname()+" (not kept)")
	writeJSON(w, rep)
}

func hostOnly(raw string) string {
	if u, err := url.Parse(strings.TrimSpace(raw)); err == nil && u.Hostname() != "" {
		return u.Hostname()
	}
	return "not a link"
}

// sitesHandler: GET the model sites in use, POST to change the owner's list ({"sites":[...]} or {"reset":true}).
func (s *Server) sitesHandler(w http.ResponseWriter, r *http.Request) {
	if r.Method == http.MethodPost {
		var q struct {
			Sites []help.Site `json:"sites"`
			Reset bool        `json:"reset"`
		}
		if !body(w, r, &q) {
			return
		}
		if q.Reset {
			q.Sites = nil
		}
		if err := s.jobs.Settings.SetSites(q.Sites); err != nil {
			http.Error(w, err.Error(), 400)
			return
		}
		s.logAction(r, "changed the list of model sites")
	} else if r.Method != http.MethodGet {
		http.Error(w, "GET or POST only", 405)
		return
	}
	sites, custom := s.jobs.Settings.Sites()
	writeJSON(w, map[string]any{"sites": sites, "custom": custom})
}
