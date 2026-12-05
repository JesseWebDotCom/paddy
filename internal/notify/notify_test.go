package notify

import (
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/events"
)

func TestNtfyAndWebhookBodies(t *testing.T) {
	got := make(chan [3]string, 4)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := io.ReadAll(r.Body)
		got <- [3]string{r.URL.Path, r.Header.Get("Title") + "|" + r.Header.Get("Priority"), string(b)}
	}))
	defer srv.Close()
	n := New(srv.URL+"/topic", srv.URL+"/hook", "Garage printer")
	n.Handle(events.Event{Type: events.Failed, Job: "Benchy", At: time.Unix(1000, 0)})
	a, b := <-got, <-got
	if a[0] != "/topic" || a[1] != "Paddy: Garage printer|high" || a[2] != "Benchy failed." {
		t.Fatalf("ntfy: %v", a)
	}
	var j map[string]string
	json.Unmarshal([]byte(b[2]), &j)
	if b[0] != "/hook" || j["event"] != "failed" || j["job"] != "Benchy" || j["printer"] != "Garage printer" {
		t.Fatalf("webhook: %v", b)
	}
}

func TestOffTunnelsNothingAndIgnoresQuietEvents(t *testing.T) {
	hits := 0
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { hits++ }))
	defer srv.Close()
	New("", "", "x").Handle(events.Event{Type: events.Done}) // nothing configured
	n := New(srv.URL, "", "x")
	n.Handle(events.Event{Type: events.Started})
	n.Handle(events.Event{Type: events.Stopped})
	n.Handle(events.Event{Type: events.Online})
	time.Sleep(50 * time.Millisecond)
	if hits != 0 {
		t.Fatalf("sent %d alerts for events that should be quiet", hits)
	}
}

func TestOfflineWaitsAndCancels(t *testing.T) {
	hits := make(chan struct{}, 4)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { hits <- struct{}{} }))
	defer srv.Close()
	n := New(srv.URL, "", "x")
	n.OfflineAfter = 80 * time.Millisecond
	n.Handle(events.Event{Type: events.Offline}) // blip: comes back in time
	n.Handle(events.Event{Type: events.Online})
	select {
	case <-hits:
		t.Fatal("alerted on a short blip")
	case <-time.After(200 * time.Millisecond):
	}
	n.Handle(events.Event{Type: events.Offline}) // stays offline
	select {
	case <-hits:
	case <-time.After(time.Second):
		t.Fatal("no alert for a lasting outage")
	}
}
