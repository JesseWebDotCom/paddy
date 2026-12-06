package server

import (
	"net/http/httptest"
	"strings"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/settings"
)

func TestTimeZoneSetting(t *testing.T) {
	st, err := settings.Open(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	s := &Server{}
	s.jobs.Settings = st
	post := func(body string) int {
		w := httptest.NewRecorder()
		s.settingsHandler(w, httptest.NewRequest("POST", "/api/settings", strings.NewReader(body)))
		return w.Code
	}
	if s.location() != time.Local {
		t.Fatal("with nothing chosen the machine's zone is used")
	}
	if post(`{"zoneHint":"America/Chicago"}`) != 204 || s.location().String() != "America/Chicago" {
		t.Fatalf("the first browser's zone is used: %v", s.location())
	}
	if post(`{"zoneHint":"Asia/Tokyo"}`) != 204 || s.location().String() != "America/Chicago" {
		t.Fatal("a later browser does not change it")
	}
	if post(`{"zone":"America/New_York"}`) != 204 || s.location().String() != "America/New_York" {
		t.Fatal("the owner's choice wins")
	}
	_, off := time.Date(2026, 1, 15, 12, 0, 0, 0, time.UTC).In(s.location()).Zone()
	if off != -5*3600 {
		t.Fatalf("New York in January is UTC-5, got %d", off)
	}
	if post(`{"zone":"Mars/Olympus"}`) != 400 {
		t.Fatal("an unknown zone is refused with a message")
	}
	if post(`{"zone":""}`) != 204 || s.location().String() != "America/Chicago" {
		t.Fatal("clearing the choice goes back to automatic")
	}
}
