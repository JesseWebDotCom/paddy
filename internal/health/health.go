// Package health is the Health page: one row per check, each green (ok), amber (warn), red (bad) or gray (nothing to check or unknown), with
// a one-line cause and fix. The checks read what Paddy already has (the printer's state, one camera picture, the AI Watch answers) and use
// plain image math, not an AI call. Nothing here sends the printer a command.
package health

import (
	"bytes"
	"fmt"
	"image"
	_ "image/jpeg"
	"math"
	"strings"
	"time"
)

// Status of a row.
const (
	OK   = "ok"   // green
	Warn = "warn" // amber
	Bad  = "bad"  // red: do not start before it is fixed
	Gray = "gray" // nothing to check right now, or not known
)

// Row is one check. Name is the check's own label; Title says how it stands (for an ok row it repeats the name's good news); Sub is one line
// with the cause and the fix.
type Row struct {
	ID     string `json:"id"`
	Group  string `json:"group"` // print, camera, filament, house
	Name   string `json:"name"`
	Status string `json:"status"`
	Title  string `json:"title"`
	Sub    string `json:"sub"`
	// Action names a one-tap fix the page can offer on the row: "light-on" turns the chamber light on.
	Action string `json:"action,omitempty"`
}

// Worst is the status the header icon shows: bad, warn or ok.
func Worst(rows []Row) string {
	w := OK
	for _, r := range rows {
		if r.Status == Bad {
			return Bad
		}
		if r.Status == Warn {
			w = Warn
		}
	}
	return w
}

// Config holds every threshold in one place.
type Config struct {
	LightLowRatio    float64       // a lit-chamber picture darker than this share of the learned baseline is low
	LightMinMean     float64       // and any picture darker than this (0 to 255) is low when no baseline is known yet
	LightLowInARow   int           // low checks in a row before the row turns amber
	NoFramesFor      time.Duration // no picture for this long
	FrozenFor        time.Duration // the very same picture for this long
	BlackMean        float64       // a mean brightness under this is a black picture
	MinSharpness     float64       // a mean edge strength under this is a very blurry picture
	HumidLevel       int           // the AMS dryness level (1 wettest to 5 driest) at or under this is humid
	WifiWeakDBm      int           // Wi-Fi signal at or below this is weak
	Tab5OfflineAfter time.Duration
	DiskLowPercent   float64
}

// DefaultConfig is the shipped setting.
func DefaultConfig() Config {
	return Config{LightLowRatio: 0.5, LightMinMean: 30, LightLowInARow: 3, NoFramesFor: 60 * time.Second, FrozenFor: 2 * time.Minute,
		BlackMean: 6, MinSharpness: 1.0, HumidLevel: 2, WifiWeakDBm: -75, Tab5OfflineAfter: 3 * time.Minute, DiskLowPercent: 10}
}

func row(id, group, name, status, title, sub string) Row {
	return Row{ID: id, Group: group, Name: name, Status: status, Title: title, Sub: sub}
}

// ---- picture math ----

// Stats is what the checks need to know about one camera picture.
type Stats struct {
	Mean      float64 // average brightness, 0 (black) to 255
	Sharpness float64 // average edge strength between neighbouring points: a flat or blurry picture is near 0
}

// Measure reads a JPEG (or PNG) and measures it on a sample of its points. It reports false when the bytes are not a picture.
func Measure(b []byte) (Stats, bool) {
	img, _, err := image.Decode(bytes.NewReader(b))
	if err != nil {
		return Stats{}, false
	}
	r := img.Bounds()
	step := 1
	if w := r.Dx(); w > 320 {
		step = w / 320
	}
	luma := func(x, y int) float64 {
		R, G, B, _ := img.At(x, y).RGBA()
		return (0.299*float64(R) + 0.587*float64(G) + 0.114*float64(B)) / 257
	}
	var sum, edge float64
	var n, m int
	for y := r.Min.Y; y < r.Max.Y; y += step {
		prev := math.NaN()
		for x := r.Min.X; x < r.Max.X; x += step {
			l := luma(x, y)
			sum += l
			n++
			if !math.IsNaN(prev) {
				edge += math.Abs(l - prev)
				m++
			}
			prev = l
		}
	}
	if n == 0 || m == 0 {
		return Stats{}, false
	}
	return Stats{Mean: sum / float64(n), Sharpness: edge / float64(m)}, true
}

// ---- the light ----

// Light compares the camera's brightness with what a lit chamber looked like before. It learns the lit baseline as it goes.
type Light struct {
	cfg      Config
	baseline float64
	low      int
}

func NewLight(cfg Config) *Light { return &Light{cfg: cfg} }

// Observe takes whether the printer says its light is on and the mean brightness of a camera picture (negative when there is none).
func (l *Light) Observe(on bool, mean float64) Row {
	const id, name = "light", "Light"
	if !on {
		l.low = 0
		return row(id, "camera", name, Gray, "Light is off", "Checked when the printer's light is on")
	}
	if mean < 0 {
		return row(id, "camera", name, Gray, "Light not checked", "There is no camera picture to compare")
	}
	floor := l.cfg.LightMinMean
	if l.baseline > 0 && l.baseline*l.cfg.LightLowRatio > floor {
		floor = l.baseline * l.cfg.LightLowRatio
	}
	if mean < floor {
		l.low++
	} else {
		l.low = 0
		if l.baseline == 0 {
			l.baseline = mean
		} else {
			l.baseline = 0.8*l.baseline + 0.2*mean
		}
	}
	if l.low >= l.cfg.LightLowInARow {
		return row(id, "camera", name, Warn, "Light looks off", "The printer says it is on but the camera sees dark")
	}
	return row(id, "camera", name, OK, "Light is on", "The camera sees it")
}

// ---- the camera ----

// Camera watches the picture stream: no pictures, a frozen picture, a black one or a blurry one.
type Camera struct {
	cfg       Config
	failSince time.Time
	hash      string
	sameSince time.Time
}

func NewCamera(cfg Config) *Camera { return &Camera{cfg: cfg} }

// Observe takes one try at a picture: the bytes and their fingerprint (empty with an error when none came).
func (c *Camera) Observe(now time.Time, frame []byte, fingerprint string, err error) Row {
	const id, name = "camera", "Camera"
	if err != nil || len(frame) == 0 {
		c.hash, c.sameSince = "", time.Time{}
		if c.failSince.IsZero() {
			c.failSince = now
		}
		if now.Sub(c.failSince) >= c.cfg.NoFramesFor {
			return row(id, "camera", name, Warn, "Camera is not sending pictures", "Check the printer is on and its camera is switched on")
		}
		return row(id, "camera", name, Gray, "Camera not checked yet", "No picture yet")
	}
	c.failSince = time.Time{}
	if fingerprint != c.hash || c.sameSince.IsZero() {
		c.hash, c.sameSince = fingerprint, now
	}
	if now.Sub(c.sameSince) >= c.cfg.FrozenFor {
		return row(id, "camera", name, Warn, "Camera picture is frozen", "The same picture for 2 min: restart the printer's camera")
	}
	st, ok := Measure(frame)
	switch {
	case !ok:
		return row(id, "camera", name, Warn, "Camera picture is unreadable", "Paddy could not read the picture: restart the camera")
	case st.Mean < c.cfg.BlackMean:
		return row(id, "camera", name, Warn, "Camera picture is black", "The lens may be covered or the light is off")
	case st.Sharpness < c.cfg.MinSharpness:
		return row(id, "camera", name, Warn, "Camera picture is very blurry", "Clean the lens and check nothing covers it")
	}
	return row(id, "camera", name, OK, "Camera is working", "Pictures arrive and look clear")
}

// ---- filament against the job ----

// Tray is one loaded spool as the printer reports it.
type Tray struct {
	Slot     int // 0-based slot in the first AMS
	Type     string
	Color    string // #rrggbb or empty
	Remain   int    // percent, -1 unknown
	Weight   int    // the spool's full weight in grams, 0 unknown
	Humidity int    // AMS dryness 1 (wettest) to 5 (driest), 0 unknown
}

// Need is what the job wants from one filament slot of the slicer (1-based, as the file numbers them).
type Need struct {
	ID    int
	Type  string
	Color string
	Grams float64
}

// family is the filament's base material: "PLA-CF" and "PLA Basic" are both PLA.
func family(t string) string {
	t = strings.ToUpper(strings.TrimSpace(t))
	for i, c := range t {
		if c < 'A' || c > 'Z' {
			if i == 0 {
				return t
			}
			return t[:i]
		}
	}
	return t
}

func rgb(h string) (r, g, b float64, ok bool) {
	h = strings.TrimPrefix(h, "#")
	if len(h) < 6 {
		return
	}
	var ri, gi, bi int
	if _, err := fmt.Sscanf(h[:6], "%02x%02x%02x", &ri, &gi, &bi); err != nil {
		return
	}
	return float64(ri), float64(gi), float64(bi), true
}

// farApart says whether two colors are different enough to be a different spool, not just a different shade.
func farApart(a, b string) bool {
	r1, g1, b1, ok1 := rgb(a)
	r2, g2, b2, ok2 := rgb(b)
	if !ok1 || !ok2 {
		return false
	}
	return math.Sqrt((r1-r2)*(r1-r2)+(g1-g2)*(g1-g2)+(b1-b2)*(b1-b2)) > 150
}

// anyTrayNear is true when some loaded slot holds a color close to the job's.
func anyTrayNear(trays []Tray, want string) bool {
	for _, t := range trays {
		if strings.TrimSpace(t.Type) != "" && !strings.EqualFold(t.Type, "empty") && !farApart(want, t.Color) {
			return true
		}
	}
	return false
}

func lower(s string) string { return strings.ToLower(s) }

// Filaments gives the five filament rows. needs is empty when there is no print (or its file is unknown); percent is how far the print is.
func Filaments(cfg Config, trays []Tray, needs []Need, percent int) []Row {
	bySlot := map[int]Tray{}
	for _, t := range trays {
		bySlot[t.Slot] = t
	}
	hasAMS := len(trays) > 0
	idle := func(id, name string) Row {
		return row(id, "filament", name, Gray, name, "Checked when a print is on its way")
	}
	rows := []Row{}
	if len(needs) == 0 || !hasAMS {
		rows = append(rows, idle("filtype", "Filament type"), idle("filcolor", "Filament color"), idle("filloaded", "Spools loaded"), idle("filleft", "Filament left"))
	} else {
		var typeRow, colorRow, loadedRow, leftRow *Row
		var unknown []string
		for _, n := range needs {
			slot := n.ID - 1
			t, have := bySlot[slot]
			label := fmt.Sprintf("Slot %d", n.ID)
			if !have || strings.TrimSpace(t.Type) == "" || strings.EqualFold(t.Type, "empty") {
				if loadedRow == nil {
					r := row("filloaded", "filament", "Spools loaded", Bad, "Load filament first", label+" is empty, the job needs it")
					loadedRow = &r
				}
				continue
			}
			if n.Type != "" && family(n.Type) != family(t.Type) && typeRow == nil {
				r := row("filtype", "filament", "Filament type", Warn, "Wrong filament loaded", fmt.Sprintf("%s has %s, the job wants %s", label, t.Type, n.Type))
				typeRow = &r
			}
			// The printer may feed a job color from any slot (the job's color number is not the slot number),
			// so a color only looks wrong when no loaded slot is close to it.
			if colorRow == nil && farApart(n.Color, t.Color) && !anyTrayNear(trays, n.Color) {
				r := row("filcolor", "filament", "Filament color", Warn, "Color looks different", fmt.Sprintf("No loaded slot is %s, the job wants it", lower(ColorName(n.Color))))
				colorRow = &r
			}
			if n.Grams > 0 {
				if t.Weight <= 0 || t.Remain < 0 {
					unknown = append(unknown, label)
				} else if left := float64(t.Weight) * float64(t.Remain) / 100; left < n.Grams*float64(100-percent)/100 && leftRow == nil {
					r := row("filleft", "filament", "Filament left", Warn, "Spool may run out", fmt.Sprintf("%s has about %.0f g, the job needs %.0f g", label, left, n.Grams*float64(100-percent)/100))
					leftRow = &r
				}
			}
		}
		pick := func(p *Row, id, name, okTitle, okSub string) Row {
			if p != nil {
				return *p
			}
			return row(id, "filament", name, OK, okTitle, okSub)
		}
		rows = append(rows, pick(typeRow, "filtype", "Filament type", "Filament type matches", "Each slot holds what the job wants"),
			pick(colorRow, "filcolor", "Filament color", "Filament colors match", "Each slot looks like the job's color"),
			pick(loadedRow, "filloaded", "Spools loaded", "Every spool is loaded", "The job's slots all hold filament"))
		if leftRow != nil {
			rows = append(rows, *leftRow)
		} else if len(unknown) > 0 {
			rows = append(rows, row("filleft", "filament", "Filament left", Gray, "Filament left unknown", unknown[0]+" has unknown remaining"))
		} else {
			rows = append(rows, row("filleft", "filament", "Filament left", OK, "Enough filament", "Each spool has enough for the job"))
		}
	}
	// the AMS itself
	hum := 0
	for _, t := range trays {
		if t.Humidity > 0 && (hum == 0 || t.Humidity < hum) {
			hum = t.Humidity
		}
	}
	switch {
	case !hasAMS || hum == 0:
		rows = append(rows, row("amshum", "filament", "AMS humidity", Gray, "AMS humidity unknown", "The printer did not report it"))
	case hum <= cfg.HumidLevel:
		rows = append(rows, row("amshum", "filament", "AMS humidity", Warn, "AMS is humid", fmt.Sprintf("Dryness %d of 5, filament may bubble", hum)))
	default:
		rows = append(rows, row("amshum", "filament", "AMS humidity", OK, "AMS is dry enough", fmt.Sprintf("Dryness %d of 5", hum)))
	}
	return rows
}

// ---- housekeeping ----

// House is what the housekeeping rows read.
type House struct {
	Online      bool
	WifiDBm     int  // 0 when unknown
	Tab5Seen    bool // a Tab5 has ever asked this server for anything
	Tab5Ago     time.Duration
	FirmwareNew string
	AIOn        bool
	AIDown      bool
	AICamera    bool    // AI Watch cannot see the part (a blocked, frozen or blurred camera, or unclear looks, confirmed by several looks)
	AILightOff  bool    // a person turned the light off during the print, so AI Watch cannot see
	AILight     bool    // the picture is too dark for AI Watch to judge
	DiskPercent float64 // free space on the data folder, percent; negative when unknown
}

// Housekeeping gives the rows about the printer, Wi-Fi, the Tab5, firmware, the AI and the disk.
func Housekeeping(cfg Config, h House) []Row {
	var rows []Row
	if h.Online {
		rows = append(rows, row("online", "house", "Printer", OK, "Printer is online", "Paddy is talking to it"))
	} else {
		rows = append(rows, row("online", "house", "Printer", Warn, "Printer is offline", "Check it is on and on your network"))
	}
	switch {
	case h.WifiDBm == 0:
		rows = append(rows, row("wifi", "house", "Wi-Fi", Gray, "Wi-Fi signal unknown", "The printer did not report it"))
	case h.WifiDBm <= cfg.WifiWeakDBm:
		rows = append(rows, row("wifi", "house", "Wi-Fi", Warn, "Wi-Fi is weak", fmt.Sprintf("%d dBm: move the router or printer closer", h.WifiDBm)))
	default:
		rows = append(rows, row("wifi", "house", "Wi-Fi", OK, "Wi-Fi is strong", fmt.Sprintf("%d dBm", h.WifiDBm)))
	}
	switch {
	case !h.Tab5Seen:
		rows = append(rows, row("tab5", "house", "Tab5", Gray, "No Tab5 seen", "Nothing has connected from a Tab5 yet"))
	case h.Tab5Ago > cfg.Tab5OfflineAfter:
		rows = append(rows, row("tab5", "house", "Tab5", Warn, "Tab5 is offline", fmt.Sprintf("Last seen %d min ago: check its power and Wi-Fi", int(h.Tab5Ago.Minutes()))))
	default:
		rows = append(rows, row("tab5", "house", "Tab5", OK, "Tab5 is connected", "It checked in just now"))
	}
	if h.FirmwareNew != "" {
		rows = append(rows, row("firmware", "house", "Printer firmware", Warn, "Printer update available", "Version "+h.FirmwareNew+": update from the printer's screen"))
	} else {
		rows = append(rows, row("firmware", "house", "Printer firmware", OK, "Printer firmware is current", "No newer version reported"))
	}
	switch {
	case !h.AIOn:
		rows = append(rows, row("ai", "house", "AI provider", Gray, "AI Watch is off", "Turn it on in AI Watch to use the AI"))
	case h.AIDown:
		rows = append(rows, row("ai", "house", "AI provider", Warn, "Can't reach the AI", "Check that MaiPai Home is running"))
	case h.AICamera:
		rows = append(rows, row("ai", "house", "AI provider", Warn, "Can't see the part", "Check the camera and its view"))
	case h.AILightOff:
		rows = append(rows, row("ai", "house", "AI provider", Warn, "Light is off", "AI Watch cannot see; turn it on"))
	case h.AILight:
		rows = append(rows, row("ai", "house", "AI provider", Warn, "Light looks off", "Turn the light on to let it see"))
	default:
		rows = append(rows, row("ai", "house", "AI provider", OK, "AI answers", "The last look worked"))
	}
	switch {
	case h.DiskPercent < 0:
		rows = append(rows, row("disk", "house", "Server disk", Gray, "Disk space unknown", "Paddy could not read it"))
	case h.DiskPercent < cfg.DiskLowPercent:
		rows = append(rows, row("disk", "house", "Server disk", Warn, "Server disk is almost full", fmt.Sprintf("%.0f%% free: delete old timelapses or files", h.DiskPercent)))
	default:
		rows = append(rows, row("disk", "house", "Server disk", OK, "Disk has room", fmt.Sprintf("%.0f%% free", h.DiskPercent)))
	}
	return rows
}

// ColorName names a color by its hue and lightness: enough to say Red PLA.
func ColorName(hex string) string {
	hex = strings.TrimPrefix(strings.ToLower(hex), "#")
	if len(hex) < 6 {
		return ""
	}
	var r, g, b int
	if _, err := fmt.Sscanf(hex[:6], "%02x%02x%02x", &r, &g, &b); err != nil {
		return ""
	}
	rf, gf, bf := float64(r)/255, float64(g)/255, float64(b)/255
	mx, mn := math.Max(rf, math.Max(gf, bf)), math.Min(rf, math.Min(gf, bf))
	l, d := (mx+mn)/2, mx-mn
	switch {
	case l < 0.14:
		return "Black"
	case d < 0.10 && l > 0.86:
		return "White"
	case d < 0.12:
		if l > 0.6 {
			return "Light gray"
		}
		return "Gray"
	}
	var h float64
	switch mx {
	case rf:
		h = math.Mod((gf-bf)/d, 6)
	case gf:
		h = (bf-rf)/d + 2
	default:
		h = (rf-gf)/d + 4
	}
	h *= 60
	if h < 0 {
		h += 360
	}
	name := "Red"
	switch {
	case h < 15 || h >= 345:
		name = "Red"
	case h < 40:
		name = "Orange"
	case h < 70:
		name = "Yellow"
	case h < 165:
		name = "Green"
	case h < 200:
		name = "Teal"
	case h < 255:
		name = "Blue"
	case h < 290:
		name = "Purple"
	default:
		name = "Pink"
	}
	if name == "Orange" && l < 0.3 {
		name = "Brown"
	}
	return name
}
