package settings

import (
	"os"
	"path/filepath"
	"testing"
)

func TestDefaultsValidateAndPersist(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	if g := s.Get(); g.Watts != 100 || g.Currency != "$" || g.Timelapse {
		t.Fatalf("defaults: %+v", g)
	}
	if err := s.Set(Values{PricePerKg: -1}); err == nil {
		t.Fatal("accepted a negative price")
	}
	if err := s.Set(Values{PricePerKg: 20, KWhPrice: 0.3, Watts: 90, Currency: "EUR", Timelapse: true}); err != nil {
		t.Fatal(err)
	}
	s2, _ := Open(dir)
	if g := s2.Get(); g.PricePerKg != 20 || !g.Timelapse || g.Currency != "EUR" {
		t.Fatalf("not saved: %+v", g)
	}
}

// "Wake when someone is near" is off until the owner turns it on, and its sensitivity is always 1, 2 or 3.
func TestPresenceDefaultsOffAndLevelIsKept(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	if g := s.Get(); g.Presence || g.PresenceLevel != 2 {
		t.Fatalf("it must start off at Medium: %+v", g)
	}
	v := s.Get()
	v.Presence, v.PresenceLevel = true, 3
	if err := s.Set(v); err != nil {
		t.Fatal(err)
	}
	s2, _ := Open(dir)
	if g := s2.Get(); !g.Presence || g.PresenceLevel != 3 {
		t.Fatalf("not saved: %+v", g)
	}
	for _, bad := range []int{0, 4, -1, 99} {
		v := s2.Get()
		v.PresenceLevel = bad
		if err := s2.Set(v); err != nil {
			t.Fatal(err)
		}
		if g := s2.Get(); g.PresenceLevel != 2 {
			t.Fatalf("level %d was kept as %d, want Medium", bad, g.PresenceLevel)
		}
	}
	// A settings file from before this setting existed opens with it off.
	old := t.TempDir()
	os.WriteFile(filepath.Join(old, "settings.json"), []byte(`{"pricePerKg":20,"watts":90,"currency":"$"}`), 0o600)
	s3, _ := Open(old)
	if g := s3.Get(); g.Presence || g.PresenceLevel != 2 || g.PricePerKg != 20 {
		t.Fatalf("an older file: %+v", g)
	}
}
