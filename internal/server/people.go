package server

import (
	"encoding/json"
	"errors"
	"net/http"

	"github.com/JesseWebDotCom/paddy/internal/people"
)

func (s *Server) peopleRoutes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	h := func(f http.HandlerFunc) http.Handler { return guard(f) }
	mux.Handle("/api/people", h(func(w http.ResponseWriter, r *http.Request) { writeJSON(w, s.People.List()) }))
	mux.Handle("/api/people/create", h(s.peopleCreate))
	mux.Handle("/api/people/method", h(s.peopleMethod))
	mux.Handle("/api/people/remove", h(s.peopleRemove))
	mux.Handle("/api/people/subscribe", h(s.peopleSubscribe))
	mux.Handle("/api/people/test", h(s.peopleTest))
	mux.Handle("/api/alerts/dismiss", h(func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodPost {
			http.Error(w, "POST only", 405)
			return
		}
		s.Store.ClearAsk()
		s.Notify()
		w.WriteHeader(204)
	}))
}

func writeJSON(w http.ResponseWriter, v any) {
	w.Header().Set("Content-Type", "application/json")
	json.NewEncoder(w).Encode(v)
}

type peopleReq struct {
	ID         string `json:"id"`
	Name       string `json:"name"`
	PIN        string `json:"pin"`
	Type       string `json:"type"`
	Target     string `json:"target"`
	Always     bool   `json:"always"`
	Milestones bool   `json:"milestones"`
}

func readReq(w http.ResponseWriter, r *http.Request) (peopleReq, bool) {
	var q peopleReq
	if r.Method != http.MethodPost {
		http.Error(w, "POST only", 405)
		return q, false
	}
	if json.NewDecoder(http.MaxBytesReader(w, r.Body, 2048)).Decode(&q) != nil {
		http.Error(w, "Could not read that. Try again.", 400)
		return q, false
	}
	return q, true
}

// fail maps a people error to a status code and a message a person can act on.
func fail(w http.ResponseWriter, err error) {
	code := 400
	switch {
	case errors.Is(err, people.ErrPIN):
		code = 403 // not 401, which means "sign in to Paddy"
	case errors.Is(err, people.ErrLocked):
		code = 429
	case errors.Is(err, people.ErrUnknown):
		code = 404
	}
	http.Error(w, err.Error(), code)
}

func (s *Server) peopleCreate(w http.ResponseWriter, r *http.Request) {
	q, ok := readReq(w, r)
	if !ok {
		return
	}
	p, m, err := s.People.Create(q.Name, q.PIN, q.Type, q.Target)
	if err != nil {
		fail(w, err)
		return
	}
	writeJSON(w, map[string]any{"person": p, "method": m})
}

func (s *Server) peopleMethod(w http.ResponseWriter, r *http.Request) {
	q, ok := readReq(w, r)
	if !ok {
		return
	}
	m, err := s.People.AddMethod(q.ID, q.PIN, q.Type, q.Target)
	if err != nil {
		fail(w, err)
		return
	}
	writeJSON(w, map[string]any{"method": m})
}

func (s *Server) peopleRemove(w http.ResponseWriter, r *http.Request) {
	q, ok := readReq(w, r)
	if !ok {
		return
	}
	if err := s.People.Remove(q.ID, q.PIN); err != nil {
		fail(w, err)
		return
	}
	w.WriteHeader(204)
}

func (s *Server) peopleSubscribe(w http.ResponseWriter, r *http.Request) {
	q, ok := readReq(w, r)
	if !ok {
		return
	}
	p, err := s.People.Subscribe(q.ID, q.PIN, q.Always, q.Milestones)
	if err != nil {
		fail(w, err)
		return
	}
	s.Store.ClearAsk()
	s.Notify()
	writeJSON(w, p)
}

func (s *Server) peopleTest(w http.ResponseWriter, r *http.Request) {
	q, ok := readReq(w, r)
	if !ok {
		return
	}
	t, err := s.People.TargetsFor(q.ID, q.PIN)
	if err != nil {
		fail(w, err)
		return
	}
	if s.Alerts == nil {
		http.Error(w, "Alerts are not set up on this server.", 400)
		return
	}
	if err := s.Alerts.Test(t); err != nil {
		http.Error(w, err.Error(), 502)
		return
	}
	w.WriteHeader(204)
}
