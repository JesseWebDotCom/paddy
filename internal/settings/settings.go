// Package settings holds the few options an owner changes from a screen:
// what filament and power cost, and whether to record timelapses.
package settings

import (
	"encoding/json"
	"errors"
	"net"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/help"
	"github.com/JesseWebDotCom/paddy/internal/region"
)

type Values struct {
	PricePerKg float64 `json:"pricePerKg"` // 0: do not show filament cost
	KWhPrice   float64 `json:"kwhPrice"`   // 0: do not show power cost
	// Control is "Printer control": "" follows the printer (view only in cloud mode), "full" or "view".
	Control   string  `json:"control"`
	Watts     float64 `json:"watts"`     // average power while printing
	Currency  string  `json:"currency"`  // a symbol such as $
	Timelapse bool    `json:"timelapse"` // keep the camera on during prints and record
	// The printer's own timelapse videos (the P1S writes MP4 files to its SD card).
	TLFetch       bool `json:"tlFetch"`       // download them when a print ends and at start-up
	TLKeepDays    int  `json:"tlKeepDays"`    // purge copies older than this; 0 keeps them forever
	TLMaxMB       int  `json:"tlMaxMB"`       // total size cap for the copies, in MB; 0 for no cap
	TLDeleteOnPrn bool `json:"tlDeleteOnPrn"` // remove the printer's copy after a good download
	// LightOff turns the printer's light off by itself once the printer has been idle for LightOffMin minutes (1, 5 or 15).
	LightOff    bool `json:"lightOff"`
	LightOffMin int  `json:"lightOffMin"`
	// Zone is the time zone the screens show (an IANA name such as America/New_York); empty means automatic: the zone the first
	// browser that signed in reported (ZoneHint), else the zone of the machine Paddy runs on.
	Zone     string `json:"zone"`
	ZoneHint string `json:"zoneHint"`
	// Presence is "Wake when someone is near": the Tab5 watches with its own front camera while its screen is off, dim or on the
	// idle screen, and lights up when someone walks up. Off by default. The server keeps the setting and every Tab5 follows it.
	// The camera and its pictures never leave the Tab5. PresenceLevel is how easily it notices: 1 Low, 2 Medium, 3 High.
	Presence      bool `json:"presence"`
	PresenceLevel int  `json:"presenceLevel"`
	// AutoBright and DarkFrom/DarkTo belong to the Tab5's Appearance: Auto. With Auto the Tab5 uses its front camera as a light sensor (the
	// camera and its pictures never leave the Tab5): light or dark by the room, and the backlight by the room when AutoBright is on. With no
	// usable camera it uses the time of day on this server's clock: dark from DarkFrom to DarkTo (hours 0..23; 19 to 7 means 19:00 up to
	// 06:59). The choice of Light, Dark or Auto itself stays on each screen (a Tab5 keeps its own, so does each browser). On by default.
	AutoBright bool `json:"autoBright"`
	DarkFrom   int  `json:"darkFrom"`
	DarkTo     int  `json:"darkTo"`
	// PrintTips is "Show print tips": material-aware advice (door, plate, nozzle, drying) on the start sheet, the printing screen and the
	// Filaments page. On by default. TipsHidden lists the materials (keys of help/materials.json, such as "pla") whose start card was told
	// "don't show again". The server keeps both and sends them with every state, so every screen follows.
	PrintTips  bool     `json:"printTips"`
	TipsHidden []string `json:"tipsHidden"`
	// MWPics is "Look up pictures on MakerWorld": when a print file came from MakerWorld and has no usable picture of its own, Paddy asks
	// Bambu's public design service once for the model's cover and keeps it on disk. On by default; off means Paddy never contacts it.
	MWPics bool `json:"mwPics"`
	// LearnedFinish is "Use my learned finish times": off by default, so every screen shows exactly the printer's own estimate (what the
	// Bambu app shows). On adjusts it by how long this printer's finished prints really took (history.Store.View).
	LearnedFinish bool `json:"learnedFinish"`
	// Region is a country code the owner picked ("" means detected from the server's time zone: see internal/region). TempUnit ("C" or "F"),
	// Clock ("12" or "24") and DateOrder ("mdy" or "dmy") override what the region says; "" means follow the region. Currency "" follows the region
	// too. WeightOz shows filament weights in ounces (off by default; grams are the printing standard). Every screen and the Tab5 use these.
	Region    string `json:"region"`
	TempUnit  string `json:"tempUnit"`
	Clock     string `json:"clock"`
	DateOrder string `json:"dateOrder"`
	WeightOz  bool   `json:"weightOz"`
	// Sites is the owner's own list of model sites. Empty means the standard list (help.DefaultSites).
	Sites []help.Site `json:"sites,omitempty"`
}

type Store struct {
	path string
	mu   sync.Mutex
	v    Values
}

func Open(dir string) (*Store, error) {
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return nil, err
	}
	s := &Store{path: filepath.Join(dir, "settings.json"), v: Values{Watts: 100, TLKeepDays: 30, TLMaxMB: 2048, LightOff: true, LightOffMin: 5, PresenceLevel: 2, AutoBright: true, DarkFrom: 19, DarkTo: 7, PrintTips: true, MWPics: true, TipsHidden: []string{}}}
	if b, err := os.ReadFile(s.path); err == nil {
		json.Unmarshal(b, &s.v)
	}
	s.v.TipsHidden = cleanTipKeys(s.v.TipsHidden)
	return s, nil
}

// Get answers a copy: the list of hidden tips is copied too, so a caller that decodes into it cannot change what the store holds.
func (s *Store) Get() Values {
	s.mu.Lock()
	defer s.mu.Unlock()
	v := s.v
	v.TipsHidden = append([]string{}, v.TipsHidden...)
	return v
}

func (s *Store) Set(v Values) error {
	if v.PricePerKg < 0 || v.PricePerKg > 10000 || v.KWhPrice < 0 || v.KWhPrice > 100 || v.Watts < 0 || v.Watts > 5000 {
		return errors.New("Those numbers are out of range.")
	}
	if v.TLKeepDays < 0 || v.TLKeepDays > 3650 || v.TLMaxMB < 0 || v.TLMaxMB > 1000000 {
		return errors.New("Those timelapse limits are out of range.")
	}
	if v.LightOffMin != 1 && v.LightOffMin != 5 && v.LightOffMin != 10 && v.LightOffMin != 15 && v.LightOffMin != 30 {
		v.LightOffMin = 5
	}
	if v.PresenceLevel < 1 || v.PresenceLevel > 3 {
		v.PresenceLevel = 2
	}
	if v.DarkFrom < 0 || v.DarkFrom > 23 || v.DarkTo < 0 || v.DarkTo > 23 || v.DarkFrom == v.DarkTo {
		v.DarkFrom, v.DarkTo = 19, 7 // a window needs two different hours between 0 and 23
	}
	v.TipsHidden = cleanTipKeys(v.TipsHidden)
	for _, z := range []*string{&v.Zone, &v.ZoneHint} {
		*z = strings.TrimSpace(*z)
		if *z != "" {
			if _, err := time.LoadLocation(*z); err != nil {
				return errors.New("That time zone is not known. Pick one from the list, such as America/New_York.")
			}
		}
	}
	v.Region = strings.ToUpper(strings.TrimSpace(v.Region))
	if v.Region != "" && region.Name(v.Region) == "" {
		return errors.New("That country is not known. Pick one from the list.")
	}
	if v.Control != "" && v.Control != "full" && v.Control != "view" {
		return errors.New("Printer control is automatic, full control or view only.")
	}
	if v.TempUnit != "" && v.TempUnit != "C" && v.TempUnit != "F" {
		return errors.New("The temperature unit is C or F.")
	}
	if v.Clock != "" && v.Clock != "12" && v.Clock != "24" {
		return errors.New("The clock is 12 or 24 hours.")
	}
	if v.DateOrder != "" && v.DateOrder != "mdy" && v.DateOrder != "dmy" {
		return errors.New("The date order is month first or day first.")
	}
	v.Currency = strings.TrimSpace(v.Currency)
	if len(v.Currency) > 4 {
		return errors.New("The currency symbol is too long.")
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	s.v = v
	b, _ := json.Marshal(v)
	return os.WriteFile(s.path, b, 0o600)
}

// cleanTipKeys keeps the materials that exist, once each, in the order of materials.json. A key a later version of the list no longer has
// is dropped here, so an old settings file never blocks a save.
func cleanTipKeys(in []string) []string {
	have := map[string]bool{}
	for _, k := range in {
		have[strings.TrimSpace(k)] = true
	}
	out := []string{}
	for _, k := range help.TipKeys() {
		if have[k] {
			out = append(out, k)
		}
	}
	return out
}

// Sites is the list of model sites in use: the owner's, or the standard one.
func (s *Store) Sites() (sites []help.Site, custom bool) {
	s.mu.Lock()
	defer s.mu.Unlock()
	if len(s.v.Sites) > 0 {
		return append([]help.Site(nil), s.v.Sites...), true
	}
	return help.DefaultSites(), false
}

// SetSites replaces the owner's list. An empty list goes back to the standard one.
func (s *Store) SetSites(list []help.Site) error {
	if len(list) > 12 {
		return errors.New("Twelve sites is the most.")
	}
	clean := make([]help.Site, 0, len(list))
	for _, st := range list {
		st.Name = strings.TrimSpace(st.Name)
		st.URL = strings.TrimSpace(st.URL)
		if st.Name == "" || len(st.Name) > 24 {
			return errors.New("Each site needs a name of up to 24 characters.")
		}
		u, err := url.Parse(st.URL)
		if err != nil || u.Scheme != "https" || u.Host == "" || u.User != nil || len(st.URL) > 200 {
			return errors.New("The link for " + st.Name + " must start with https and be a normal web address.")
		}
		if net.ParseIP(u.Hostname()) != nil || !strings.Contains(u.Hostname(), ".") {
			return errors.New("Use the name of the site, not a number address.")
		}
		st.Hosts = []string{strings.ToLower(u.Hostname())} // an owner's own site is fetched from its own host only
		if len(st.Note) > 120 {
			st.Note = st.Note[:120]
		}
		clean = append(clean, st)
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	s.v.Sites = clean
	b, _ := json.Marshal(s.v)
	return os.WriteFile(s.path, b, 0o600)
}

// FetchHosts is every host Paddy may download model files from: the hosts of the sites in use.
func (s *Store) FetchHosts() []string {
	sites, _ := s.Sites()
	var out []string
	for _, st := range sites {
		out = append(out, st.Hosts...)
	}
	return out
}

// Location is the time zone to show: the owner's choice, else the first browser's, else the machine's.
func (v Values) Location() *time.Location {
	for _, z := range []string{v.Zone, v.ZoneHint} {
		if z == "" {
			continue
		}
		if l, ok := zoneCache.Load(z); ok {
			return l.(*time.Location)
		}
		if l, err := time.LoadLocation(z); err == nil {
			zoneCache.Store(z, l)
			return l
		}
	}
	return time.Local
}

// zoneCache keeps parsed zones by name: the event stream asks for the zone on every state it sends.
var zoneCache sync.Map

// Resolved is the region and the units to show, after the owner's overrides.
type Resolved struct {
	Region    region.Info `json:"region"`
	Temp      string      `json:"temp"`
	Clock24   bool        `json:"clock24"`
	DateOrder string      `json:"dateOrder"`
	Currency  string      `json:"currency"`
	WeightOz  bool        `json:"weightOz"`
}

// Resolve works out the region (the owner's pick, else the configured time zone, else the system's, else the language) and the units for it, with
// each override applied. env is where the system answers come from.
func (v Values) Resolve(env region.Env) Resolved {
	info := region.Detect(v.Region, v.Zone, v.ZoneHint, env)
	u := region.For(info.Code)
	r := Resolved{Region: info, Temp: u.Temp, Clock24: u.Clock24, DateOrder: u.DateOrder, Currency: u.Currency, WeightOz: v.WeightOz}
	if v.TempUnit != "" {
		r.Temp = v.TempUnit
	}
	if v.Clock != "" {
		r.Clock24 = v.Clock == "24"
	}
	if v.DateOrder != "" {
		r.DateOrder = v.DateOrder
	}
	if v.Currency != "" {
		r.Currency = v.Currency
	}
	return r
}

// ViewOnly says whether Paddy may only watch the printer: the setting decides, and automatic follows what the printer says.
func ViewOnly(control string, signed bool) bool {
	return control == "view" || control != "full" && signed
}
