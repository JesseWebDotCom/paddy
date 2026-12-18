package settings

import (
	"github.com/JesseWebDotCom/paddy/internal/region"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestDefaultsValidateAndPersist(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	if g := s.Get(); g.Watts != 100 || g.Currency != "" || g.Timelapse {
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

// "Show print tips" is on until the owner turns it off, and the list of materials whose start card was told "don't show again"
// holds only real materials, once each.
func TestPrintTipsDefaultsAndHiddenList(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	if g := s.Get(); !g.PrintTips || g.TipsHidden == nil || len(g.TipsHidden) != 0 {
		t.Fatalf("tips start on with nothing hidden: %+v", g)
	}
	v := s.Get()
	v.TipsHidden = []string{"abs", "pla", "abs", " pla ", "nylon", "", "../x"}
	if err := s.Set(v); err != nil {
		t.Fatal(err)
	}
	if g := s.Get(); len(g.TipsHidden) != 2 || g.TipsHidden[0] != "abs" || g.TipsHidden[1] != "pla" {
		t.Fatalf("unknown and repeated keys must go, the order is the file's: %q", g.TipsHidden)
	}
	v = s.Get()
	v.PrintTips = false
	v.TipsHidden = nil
	if err := s.Set(v); err != nil {
		t.Fatal(err)
	}
	s2, _ := Open(dir)
	if g := s2.Get(); g.PrintTips || g.TipsHidden == nil || len(g.TipsHidden) != 0 {
		t.Fatalf("off was not kept, or the list is null: %+v", g)
	}
	// What Get answers is a copy.
	v = s2.Get()
	v.TipsHidden = []string{"pla"}
	s2.Set(v)
	g := s2.Get()
	g.TipsHidden[0] = "abs"
	if s2.Get().TipsHidden[0] != "pla" {
		t.Fatal("Get shares its list with the store")
	}
	// A file from before the setting existed opens with tips on, and a stale key in it is dropped.
	old := t.TempDir()
	os.WriteFile(filepath.Join(old, "settings.json"), []byte(`{"pricePerKg":20,"tipsHidden":["pla","gone"]}`), 0o600)
	s3, _ := Open(old)
	if g := s3.Get(); !g.PrintTips || len(g.TipsHidden) != 1 || g.TipsHidden[0] != "pla" {
		t.Fatalf("an older file: %+v", g)
	}
}

// Every state sent to every screen asks for the zone; it is parsed once per name, not once per event.
func TestLocationIsParsedOncePerName(t *testing.T) {
	v := Values{Zone: "America/New_York"}
	a, b := v.Location(), v.Location()
	if a != b {
		t.Fatal("the zone was parsed again for the same name")
	}
	if a.String() != "America/New_York" {
		t.Fatalf("zone %q", a)
	}
	if (Values{Zone: "Not/AZone"}).Location() != time.Local {
		t.Fatal("an unknown name must fall back to the machine's zone")
	}
}

// Auto appearance (the Tab5's Auto brightness and dark hours): on and 19 to 7 by default, kept for an old file that has none of the
// fields, an hour of 0 is a real hour, and a window that is not two different hours between 0 and 23 becomes 19 to 7.
func TestAutoAppearanceDefaultsAndLimits(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	if g := s.Get(); !g.AutoBright || g.DarkFrom != 19 || g.DarkTo != 7 {
		t.Fatalf("defaults: %+v", g)
	}
	old := t.TempDir()
	os.WriteFile(filepath.Join(old, "settings.json"), []byte(`{"pricePerKg":12,"watts":90,"presence":true}`), 0o600)
	s2, _ := Open(old)
	if g := s2.Get(); !g.AutoBright || g.DarkFrom != 19 || g.DarkTo != 7 || g.PricePerKg != 12 {
		t.Fatalf("an old file lost the defaults: %+v", g)
	}
	v := s2.Get()
	v.AutoBright, v.DarkFrom, v.DarkTo = false, 0, 6
	if err := s2.Set(v); err != nil {
		t.Fatal(err)
	}
	s3, _ := Open(old)
	if g := s3.Get(); g.AutoBright || g.DarkFrom != 0 || g.DarkTo != 6 {
		t.Fatalf("not kept: %+v", g)
	}
	for _, w := range [][2]int{{24, 7}, {19, -1}, {3, 3}, {99, 99}} {
		v.DarkFrom, v.DarkTo = w[0], w[1]
		if err := s3.Set(v); err != nil {
			t.Fatal(err)
		}
		if g := s3.Get(); g.DarkFrom != 19 || g.DarkTo != 7 {
			t.Fatalf("%v: %+v", w, g)
		}
	}
}

func TestLightOffDelays(t *testing.T) {
	st, _ := Open(t.TempDir())
	for _, m := range []int{1, 5, 10, 15, 30} {
		v := st.Get()
		v.LightOffMin = m
		if err := st.Set(v); err != nil || st.Get().LightOffMin != m {
			t.Fatalf("%d minutes must be allowed: %v %d", m, err, st.Get().LightOffMin)
		}
	}
	v := st.Get()
	v.LightOffMin = 7
	st.Set(v)
	if st.Get().LightOffMin != 5 {
		t.Fatalf("an unknown delay falls back to 5: %d", st.Get().LightOffMin)
	}
}

func TestResolveUnits(t *testing.T) {
	none := region.Env{Getenv: func(string) string { return "" }, LocalZone: func() string { return "" }}
	us := Values{Zone: "America/New_York"}.Resolve(none)
	if us.Region.Code != "US" || us.Temp != "F" || us.Clock24 || us.DateOrder != "mdy" || us.Currency != "$" {
		t.Fatalf("%+v", us)
	}
	de := Values{Zone: "Europe/Berlin"}.Resolve(none)
	if de.Temp != "C" || !de.Clock24 || de.DateOrder != "dmy" || de.Currency != "€" {
		t.Fatalf("%+v", de)
	}
	in := Values{Zone: "Asia/Kolkata"}.Resolve(none)
	if in.Temp != "C" || in.Clock24 {
		t.Fatalf("%+v", in)
	}
	over := Values{Zone: "America/New_York", TempUnit: "C", Clock: "24", DateOrder: "dmy", Currency: "£", WeightOz: true}.Resolve(none)
	if over.Temp != "C" || !over.Clock24 || over.DateOrder != "dmy" || over.Currency != "£" || !over.WeightOz || over.Region.Code != "US" {
		t.Fatalf("%+v", over)
	}
	// an override persists and a bad one is refused
	dir := t.TempDir()
	s, _ := Open(dir)
	if err := s.Set(Values{Watts: 100, LightOffMin: 5, PresenceLevel: 2, DarkFrom: 19, DarkTo: 7, TempUnit: "F", Region: "de"}); err != nil {
		t.Fatal(err)
	}
	s2, _ := Open(dir)
	if g := s2.Get(); g.TempUnit != "F" || g.Region != "DE" {
		t.Fatalf("not saved: %+v", g)
	}
	if s.Set(Values{TempUnit: "K"}) == nil || s.Set(Values{Region: "ZZ"}) == nil || s.Set(Values{Clock: "13"}) == nil {
		t.Fatal("bad values must be refused")
	}
}

func TestBarkAddressMustBeAWebAddress(t *testing.T) {
	st, err := Open(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	v := st.Get()
	v.BarkURL = "not a url"
	if st.Set(v) == nil {
		t.Fatal("a bad Bark address must be refused")
	}
	v.BarkURL = " http://192.168.1.5:8081/notify "
	if err := st.Set(v); err != nil || st.Get().BarkURL != "http://192.168.1.5:8081/notify" {
		t.Fatalf("a good address is kept trimmed: %v %q", err, st.Get().BarkURL)
	}
}
