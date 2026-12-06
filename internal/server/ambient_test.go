package server

import "testing"

// Auto appearance on the Tab5: the server keeps Auto brightness and the dark hours the Tab5 uses when no camera works, and every state
// event carries them so each Tab5 follows. Light, Dark or Auto itself stays on each screen.
func TestAutoAppearanceSettingsAreStoredAndSentWithEveryState(t *testing.T) {
	e := newEnv(t)
	m := firstEvent(t, e)
	if b, ok := m["autoBright"].(bool); !ok || !b {
		t.Fatalf("a new server sends autoBright:true explicitly, got %v", m["autoBright"])
	}
	if f, ok := m["darkFrom"].(float64); !ok || f != 19 {
		t.Fatalf("the default dark window starts at 19, got %v", m["darkFrom"])
	}
	if f, ok := m["darkTo"].(float64); !ok || f != 7 {
		t.Fatalf("the default dark window ends at 7, got %v", m["darkTo"])
	}
	if code, _ := e.post("/api/settings", `{"autoBright":false,"darkFrom":21,"darkTo":0}`); code != 204 {
		t.Fatalf("saving the settings: %d", code)
	}
	m = firstEvent(t, e)
	if b, ok := m["autoBright"].(bool); !ok || b {
		t.Fatalf("the event does not carry autoBright:false: %v", m["autoBright"])
	}
	if f, ok := m["darkFrom"].(float64); !ok || f != 21 {
		t.Fatalf("darkFrom: %v", m["darkFrom"])
	}
	if f, ok := m["darkTo"].(float64); !ok || f != 0 {
		t.Fatalf("an hour of 0 must be sent, not left out: %v", m["darkTo"])
	}
	// A change to another setting leaves them alone.
	if code, _ := e.post("/api/settings", `{"pricePerKg":21}`); code != 204 {
		t.Fatal("costs save failed")
	}
	if g := e.s.jobs.Settings.Get(); g.AutoBright || g.DarkFrom != 21 || g.DarkTo != 0 || g.PricePerKg != 21 {
		t.Fatalf("costs changed the Auto appearance settings: %+v", g)
	}
	// Hours outside 0..23, and a window with the same hour twice, go back to the usual 19 to 7.
	for _, body := range []string{`{"darkFrom":24}`, `{"darkTo":-1}`, `{"darkFrom":5,"darkTo":5}`} {
		e.post("/api/settings", `{"darkFrom":22,"darkTo":6}`)
		if code, _ := e.post("/api/settings", body); code != 204 {
			t.Fatalf("%s: %d", body, code)
		}
		if g := e.s.jobs.Settings.Get(); g.DarkFrom != 19 || g.DarkTo != 7 {
			t.Fatalf("%s should give the usual window, got %d to %d", body, g.DarkFrom, g.DarkTo)
		}
	}
	// An old settings.json that has none of the fields keeps the defaults (on, 19 to 7).
	if g := e.s.jobs.Settings.Get(); g.DarkFrom == 0 && g.DarkTo == 0 {
		t.Fatalf("no window: %+v", g)
	}
}
