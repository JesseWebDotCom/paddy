package health

import (
	"bytes"
	"image"
	"image/color"
	"image/jpeg"
	"math/rand"
	"strings"
	"testing"
	"time"
	"unicode/utf8"
)

// pic makes a 320x240 JPEG whose brightness averages about level, with texture of the given strength.
func pic(level, texture int) []byte {
	img := image.NewGray(image.Rect(0, 0, 320, 240))
	r := rand.New(rand.NewSource(int64(level*1000 + texture)))
	for y := 0; y < 240; y++ {
		for x := 0; x < 320; x++ {
			v := level
			if texture > 0 {
				v += r.Intn(2*texture+1) - texture
			}
			if v < 0 {
				v = 0
			}
			if v > 255 {
				v = 255
			}
			img.SetGray(x, y, color.Gray{uint8(v)})
		}
	}
	var b bytes.Buffer
	jpeg.Encode(&b, img, &jpeg.Options{Quality: 95})
	return b.Bytes()
}

var (
	lit    = pic(140, 30)
	dark   = pic(12, 4)
	black  = pic(0, 0)
	blurry = pic(140, 0)
	t0     = time.Date(2026, 12, 6, 10, 0, 0, 0, time.UTC)
	cfg    = DefaultConfig()
)

func fp(b []byte) string { return string(b[:16]) + string(rune(len(b))) }

func TestMeasureTellsLitDarkBlackAndBlurry(t *testing.T) {
	for _, c := range []struct {
		name         string
		b            []byte
		lo, hi       float64
		sharp0, flat bool
	}{{"lit", lit, 120, 160, false, false}, {"dark", dark, 5, 20, false, false}, {"black", black, 0, 3, false, true}, {"blurry", blurry, 130, 150, false, true}} {
		s, ok := Measure(c.b)
		if !ok || s.Mean < c.lo || s.Mean > c.hi {
			t.Errorf("%s: %+v %v", c.name, s, ok)
		}
		if c.flat && s.Sharpness >= cfg.MinSharpness {
			t.Errorf("%s should be flat, sharpness %.2f", c.name, s.Sharpness)
		}
	}
	if s, _ := Measure(lit); s.Sharpness < cfg.MinSharpness*5 {
		t.Errorf("a textured picture should be sharp: %.2f", s.Sharpness)
	}
	if _, ok := Measure([]byte("not a picture")); ok {
		t.Error("garbage must not measure")
	}
}

func TestLightRowTurnsAmberAfterThreeLowChecksInARow(t *testing.T) {
	l := NewLight(cfg)
	if r := l.Observe(false, 5); r.Status != Gray {
		t.Fatal("light off must be gray")
	}
	for i := 0; i < 4; i++ {
		if r := l.Observe(true, 140); r.Status != OK {
			t.Fatalf("lit check %d: %+v", i, r)
		}
	}
	for i := 0; i < 2; i++ {
		if r := l.Observe(true, 12); r.Status != OK {
			t.Fatalf("low check %d must not warn yet: %+v", i+1, r)
		}
	}
	r := l.Observe(true, 12)
	if r.Status != Warn || r.Title != "Light looks off" || r.Sub != "The printer says it is on but the camera sees dark" {
		t.Fatalf("third low check: %+v", r)
	}
	if r := l.Observe(true, 135); r.Status != OK {
		t.Fatal("a lit picture must clear it")
	}
	// a dim but real chamber is judged against its own baseline: 60 is half of 140 -> still fine at 75, low at 50
	l = NewLight(cfg)
	l.Observe(true, 140)
	if r := l.Observe(true, 75); r.Status != OK {
		t.Fatal("75 is fine against 140")
	}
	// one low check in the middle resets the count
	l.Observe(true, 10)
	l.Observe(true, 10)
	l.Observe(true, 140)
	if r := l.Observe(true, 10); r.Status != OK {
		t.Fatal("the count must restart after a good picture")
	}
	// no picture: not checked, not amber
	if r := NewLight(cfg).Observe(true, -1); r.Status != Gray {
		t.Fatal("no picture must be gray")
	}
	// no baseline yet: a dark first picture still counts as low
	l = NewLight(cfg)
	l.Observe(true, 12)
	l.Observe(true, 12)
	if r := l.Observe(true, 12); r.Status != Warn {
		t.Fatal("three dark pictures with no baseline must warn")
	}
}

func TestCameraRows(t *testing.T) {
	c := NewCamera(cfg)
	if r := c.Observe(t0, lit, fp(lit), nil); r.Status != OK || r.Title != "Camera is working" {
		t.Fatalf("lit: %+v", r)
	}
	// frozen: the same picture for two minutes
	c = NewCamera(cfg)
	var r Row
	for s := 0; s <= 130; s += 30 {
		r = c.Observe(t0.Add(time.Duration(s)*time.Second), lit, fp(lit), nil)
	}
	if r.Status != Warn || r.Title != "Camera picture is frozen" {
		t.Fatalf("frozen: %+v", r)
	}
	if r := c.Observe(t0.Add(160*time.Second), pic(141, 30), "other", nil); r.Status != OK {
		t.Fatalf("a new picture must clear frozen: %+v", r)
	}
	// no frames for a minute
	c = NewCamera(cfg)
	if r := c.Observe(t0, nil, "", errTest); r.Status != Gray {
		t.Fatalf("first miss: %+v", r)
	}
	if r := c.Observe(t0.Add(61*time.Second), nil, "", errTest); r.Status != Warn || r.Title != "Camera is not sending pictures" {
		t.Fatalf("a minute without pictures: %+v", r)
	}
	// black and blurry
	if r := NewCamera(cfg).Observe(t0, black, fp(black), nil); r.Status != Warn || r.Title != "Camera picture is black" {
		t.Fatalf("black: %+v", r)
	}
	if r := NewCamera(cfg).Observe(t0, blurry, fp(blurry), nil); r.Status != Warn || r.Title != "Camera picture is very blurry" {
		t.Fatalf("blurry: %+v", r)
	}
	if r := NewCamera(cfg).Observe(t0, []byte("junk"), "j", nil); r.Status != Warn {
		t.Fatalf("junk: %+v", r)
	}
}

type testErr struct{}

func (testErr) Error() string { return "no picture" }

var errTest error = testErr{}

func tray(slot int, typ, col string, remain, weight, hum int) Tray {
	return Tray{Slot: slot, Type: typ, Color: col, Remain: remain, Weight: weight, Humidity: hum}
}

func get(rows []Row, id string) Row {
	for _, r := range rows {
		if r.ID == id {
			return r
		}
	}
	return Row{}
}

func TestFilamentRowsAgainstTheJob(t *testing.T) {
	trays := []Tray{tray(0, "PETG", "#e24b4b", 80, 1000, 4), tray(1, "PLA", "#2255dd", 90, 1000, 4), tray(2, "", "", -1, 0, 4)}
	needs := []Need{{ID: 1, Type: "PLA", Color: "#e24b4b", Grams: 30}, {ID: 2, Type: "PLA", Color: "#22aa22", Grams: 20}}
	rows := Filaments(cfg, trays, needs, 0)
	if r := get(rows, "filtype"); r.Status != Warn || r.Title != "Wrong filament loaded" || r.Sub != "Slot 1 has PETG, the job wants PLA" {
		t.Errorf("type: %+v", r)
	}
	if r := get(rows, "filcolor"); r.Status != Warn || r.Title != "Color looks different" || r.Sub != "No loaded slot is green, the job wants it" {
		t.Errorf("color: %+v", r)
	}
	if r := get(rows, "filloaded"); r.Status != OK {
		t.Errorf("loaded: %+v", r)
	}
	// a near shade and a family match are fine
	ok := Filaments(cfg, []Tray{tray(0, "PLA-CF", "#e24b4b", 80, 1000, 4)}, []Need{{ID: 1, Type: "PLA", Color: "#ee5555", Grams: 10}}, 0)
	if get(ok, "filtype").Status != OK || get(ok, "filcolor").Status != OK {
		t.Errorf("a match warned: %+v", ok)
	}
	// a job color held by a different slot than its own number is fine (the printer maps colors to slots)
	moved := Filaments(cfg, []Tray{tray(0, "PLA", "#e24b4b", 80, 1000, 4), tray(1, "PLA", "#22aa22", 80, 1000, 4)}, []Need{{ID: 1, Type: "PLA", Color: "#22aa22", Grams: 10}}, 0)
	if get(moved, "filcolor").Status != OK {
		t.Errorf("a color in another slot warned: %+v", get(moved, "filcolor"))
	}
	// unknown colors never warn
	unk := Filaments(cfg, []Tray{tray(0, "PLA", "", 80, 1000, 4)}, []Need{{ID: 1, Type: "PLA", Color: "#e24b4b", Grams: 10}}, 0)
	if get(unk, "filcolor").Status != OK {
		t.Error("an unknown tray color must not warn")
	}
	// an empty or missing tray the job needs is red
	red := Filaments(cfg, trays, []Need{{ID: 3, Type: "PLA", Grams: 5}}, 0)
	if r := get(red, "filloaded"); r.Status != Bad || r.Title != "Load filament first" || r.Sub != "Slot 3 is empty, the job needs it" {
		t.Errorf("empty: %+v", r)
	}
	if r := get(Filaments(cfg, trays, []Need{{ID: 4, Type: "PLA", Grams: 5}}, 0), "filloaded"); r.Status != Bad {
		t.Errorf("missing: %+v", r)
	}
}

func TestSpoolMayRunOutAndUnknownRemaining(t *testing.T) {
	low := Filaments(cfg, []Tray{tray(0, "PLA", "#e24b4b", 5, 1000, 4)}, []Need{{ID: 1, Type: "PLA", Color: "#e24b4b", Grams: 80}}, 0)
	if r := get(low, "filleft"); r.Status != Warn || r.Title != "Spool may run out" || r.Sub != "Slot 1 has about 50 g, the job needs 80 g" {
		t.Errorf("low: %+v", r)
	}
	// halfway through, only half the grams are still needed
	if r := get(Filaments(cfg, []Tray{tray(0, "PLA", "#e24b4b", 5, 1000, 4)}, []Need{{ID: 1, Type: "PLA", Color: "#e24b4b", Grams: 80}}, 50), "filleft"); r.Status != OK {
		t.Errorf("halfway: %+v", r)
	}
	unk := Filaments(cfg, []Tray{tray(0, "PLA", "#e24b4b", -1, 0, 4)}, []Need{{ID: 1, Type: "PLA", Color: "#e24b4b", Grams: 80}}, 0)
	if r := get(unk, "filleft"); r.Status != Gray || r.Title != "Filament left unknown" || !strings.Contains(r.Sub, "unknown remaining") {
		t.Errorf("unknown: %+v", r)
	}
}

func TestHumidityAndNoJob(t *testing.T) {
	rows := Filaments(cfg, []Tray{tray(0, "PLA", "#e24b4b", 80, 1000, 2)}, nil, 0)
	if r := get(rows, "amshum"); r.Status != Warn || r.Title != "AMS is humid" || r.Sub != "Dryness 2 of 5, filament may bubble" {
		t.Errorf("humid: %+v", r)
	}
	if get(rows, "filtype").Status != Gray {
		t.Error("no job: the compare rows are gray")
	}
	if r := get(Filaments(cfg, []Tray{tray(0, "PLA", "", 80, 1000, 4)}, nil, 0), "amshum"); r.Status != OK {
		t.Errorf("dry: %+v", r)
	}
	if r := get(Filaments(cfg, nil, nil, 0), "amshum"); r.Status != Gray {
		t.Errorf("no AMS: %+v", r)
	}
}

func TestHousekeepingRows(t *testing.T) {
	good := Housekeeping(cfg, House{Online: true, WifiDBm: -50, Tab5Seen: true, Tab5Ago: time.Minute, AIOn: true, DiskPercent: 50})
	for _, r := range good {
		if r.Status != OK {
			t.Errorf("a healthy house: %+v", r)
		}
	}
	bad := Housekeeping(cfg, House{Online: false, WifiDBm: -80, Tab5Seen: true, Tab5Ago: time.Hour, FirmwareNew: "01.09.00.00", AIOn: true, AIDown: true, DiskPercent: 4})
	for _, id := range []string{"online", "wifi", "tab5", "firmware", "ai", "disk"} {
		if r := get(bad, id); r.Status != Warn {
			t.Errorf("%s should be amber: %+v", id, r)
		}
	}
	gray := Housekeeping(cfg, House{Online: true, DiskPercent: -1})
	for _, id := range []string{"wifi", "tab5", "ai", "disk"} {
		if r := get(gray, id); r.Status != Gray {
			t.Errorf("%s should be gray: %+v", id, r)
		}
	}
}

func TestWorstAndEveryLineIsShort(t *testing.T) {
	if Worst([]Row{{Status: OK}, {Status: Gray}}) != OK || Worst([]Row{{Status: OK}, {Status: Warn}}) != Warn || Worst([]Row{{Status: Warn}, {Status: Bad}}) != Bad {
		t.Fatal("worst is wrong")
	}
	all := append(Housekeeping(cfg, House{Online: false, WifiDBm: -80, Tab5Seen: true, Tab5Ago: time.Hour, FirmwareNew: "01.09.00.00", AIOn: true, AIDown: true, DiskPercent: 4}),
		Filaments(cfg, []Tray{tray(0, "PETG", "#e24b4b", 5, 1000, 1), tray(1, "", "", -1, 0, 1)}, []Need{{ID: 1, Type: "PLA", Color: "#2255dd", Grams: 900}, {ID: 2, Type: "PLA", Grams: 1}}, 0)...)
	for _, r := range all {
		for _, s := range []string{r.Title, r.Sub} {
			if utf8.RuneCountInString(s) > 62 || strings.ContainsAny(s, "—") || strings.Contains(s, "...") {
				t.Errorf("%s: %q is too long or not plain", r.ID, s)
			}
		}
	}
}
