package server

import (
	"context"
	"encoding/json"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

// firstEvent reads the first state event a screen gets.
func firstEvent(t *testing.T, e *env) map[string]any {
	t.Helper()
	ctx, cancel := context.WithCancel(context.Background())
	r := httptest.NewRequest("GET", "/api/events", nil).WithContext(ctx)
	w := httptest.NewRecorder()
	done := make(chan struct{})
	go func() { e.h.ServeHTTP(w, r); close(done) }()
	time.Sleep(150 * time.Millisecond)
	cancel()
	<-done
	line := strings.TrimSpace(strings.TrimPrefix(strings.SplitN(w.Body.String(), "\n", 2)[0], "data: "))
	var m map[string]any
	if err := json.Unmarshal([]byte(line), &m); err != nil {
		t.Fatalf("not json: %q", line)
	}
	return m
}

// "Wake when someone is near" belongs to the server: the setting route stores it, and every state event carries it so each
// Tab5 follows. The Tab5 reads an explicit false, which tells it the server is new enough to keep the setting.
func TestPresenceSettingIsStoredAndSentWithEveryState(t *testing.T) {
	e := newEnv(t)
	m := firstEvent(t, e)
	if p, ok := m["presence"].(bool); !ok || p {
		t.Fatalf("a new server sends presence:false explicitly, got %v", m["presence"])
	}
	if lv, _ := m["presenceLevel"].(float64); lv != 2 {
		t.Fatalf("the default sensitivity is Medium (2), got %v", m["presenceLevel"])
	}
	if code, _ := e.post("/api/settings", `{"presence":true,"presenceLevel":3}`); code != 204 {
		t.Fatalf("saving the setting: %d", code)
	}
	m = firstEvent(t, e)
	if p, _ := m["presence"].(bool); !p {
		t.Fatalf("the event does not carry presence:true: %v", m["presence"])
	}
	if lv, _ := m["presenceLevel"].(float64); lv != 3 {
		t.Fatalf("the event does not carry the level: %v", m["presenceLevel"])
	}
	// A change to another setting leaves it alone (a caller that leaves a field out keeps its value).
	if code, _ := e.post("/api/settings", `{"pricePerKg":21}`); code != 204 {
		t.Fatal("costs save failed")
	}
	if g := e.s.jobs.Settings.Get(); !g.Presence || g.PresenceLevel != 3 || g.PricePerKg != 21 {
		t.Fatalf("costs changed the presence setting: %+v", g)
	}
	// A level that is not 1, 2 or 3 becomes Medium.
	if code, _ := e.post("/api/settings", `{"presenceLevel":9}`); code != 204 {
		t.Fatal("level save failed")
	}
	if g := e.s.jobs.Settings.Get(); g.PresenceLevel != 2 || !g.Presence {
		t.Fatalf("a bad level: %+v", g)
	}
	// Turning it off again.
	if code, _ := e.post("/api/settings", `{"presence":false}`); code != 204 {
		t.Fatal("off failed")
	}
	if p, _ := firstEvent(t, e)["presence"].(bool); p {
		t.Fatal("it should be off")
	}
}

// Changing it wakes the open event streams, so every Tab5 hears at once instead of at the next printer report.
func TestPresenceChangeWakesTheStreams(t *testing.T) {
	e := newEnv(t)
	c := make(chan struct{}, 1)
	e.s.mu.Lock()
	e.s.subs[c] = struct{}{}
	e.s.mu.Unlock()
	if code, _ := e.post("/api/settings", `{"presence":true}`); code != 204 {
		t.Fatal("save failed")
	}
	select {
	case <-c:
	case <-time.After(time.Second):
		t.Fatal("a screen was not told")
	}
	// Saving the same values again says nothing.
	e.post("/api/settings", `{"presence":true}`)
	select {
	case <-c:
		t.Fatal("an unchanged setting woke the streams")
	case <-time.After(100 * time.Millisecond):
	}
}

// "Show print tips" and the materials told "don't show again" belong to the server too: the setting route stores them, every
// state event carries them, an explicit false is sent, and changing them wakes the open streams.
func TestPrintTipsSettingIsStoredAndSentWithEveryState(t *testing.T) {
	e := newEnv(t)
	m := firstEvent(t, e)
	if p, ok := m["printTips"].(bool); !ok || !p {
		t.Fatalf("a new server sends printTips:true, got %v", m["printTips"])
	}
	if _, has := m["tipsHidden"]; has {
		t.Fatalf("nothing is hidden, so the list is left out: %v", m["tipsHidden"])
	}
	c := make(chan struct{}, 1)
	e.s.mu.Lock()
	e.s.subs[c] = struct{}{}
	e.s.mu.Unlock()
	if code, _ := e.post("/api/settings", `{"tipsHidden":["pla","nylon","abs"]}`); code != 204 {
		t.Fatal("saving the list failed")
	}
	select {
	case <-c:
	case <-time.After(time.Second):
		t.Fatal("a screen was not told")
	}
	m = firstEvent(t, e)
	l, _ := m["tipsHidden"].([]any)
	if len(l) != 2 || l[0] != "abs" || l[1] != "pla" {
		t.Fatalf("only real materials, in the file's order: %v", m["tipsHidden"])
	}
	if code, _ := e.post("/api/settings", `{"pricePerKg":21}`); code != 204 {
		t.Fatal("costs save failed")
	}
	if g := e.s.jobs.Settings.Get(); !g.PrintTips || len(g.TipsHidden) != 2 {
		t.Fatalf("saving costs changed the tips setting: %+v", g)
	}
	if code, _ := e.post("/api/settings", `{"printTips":false}`); code != 204 {
		t.Fatal("off failed")
	}
	if p, ok := firstEvent(t, e)["printTips"].(bool); !ok || p {
		t.Fatal("off must be sent as an explicit false")
	}
	select {
	case <-c:
	default:
		t.Fatal("turning it off woke nobody")
	}
	// the same values again say nothing
	for len(c) > 0 {
		<-c
	}
	e.post("/api/settings", `{"printTips":false,"tipsHidden":["pla","abs"]}`)
	select {
	case <-c:
		t.Fatal("an unchanged setting woke the streams")
	case <-time.After(100 * time.Millisecond):
	}
	if code, _ := e.post("/api/settings", `{"tipsHidden":"pla"}`); code != 400 {
		t.Fatalf("a list that is not a list must be refused, got %d", code)
	}
}
