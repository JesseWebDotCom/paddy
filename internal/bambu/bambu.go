// Package bambu turns Bambu Lab printer MQTT reports into one simple State and
// builds the commands the printer accepts. Reports are partial and fields move
// between firmware versions, so every field is optional and merged in place.
package bambu

import (
	"encoding/json"
	"fmt"
	"github.com/JesseWebDotCom/paddy/internal/spools"
	"log"
	"math"
	"regexp"
	"strconv"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/hms"
)

// Model describes what a printer family can do. Only the P1S is tested.
type Model struct {
	Name    string
	Chamber bool   // chamber temperature sensor or heater
	Door    bool   // door sensor
	Lights  int    // number of lights paddy can switch (1 = chamber light)
	Camera  string // "jpeg6000" or "rtsp322"
	Tested  bool
	BedMM   float64 // the plate is this many millimeters square (the long side)
	// Enclosed models have a lid or a door; only Chamber models also heat the chamber.
	Enclosed bool
}

var Models = map[string]Model{
	"P1S": {Name: "P1S", Chamber: false, Door: false, Lights: 1, Camera: "jpeg6000", Tested: true, BedMM: 256, Enclosed: true},
	"P1P": {Name: "P1P", Lights: 1, Camera: "jpeg6000", BedMM: 256},
	"A1":  {Name: "A1", Lights: 1, Camera: "jpeg6000", BedMM: 256},
	"A1M": {Name: "A1 mini", Lights: 1, Camera: "jpeg6000", BedMM: 180},
	"X1C": {Name: "X1 Carbon", Chamber: true, Door: true, Lights: 1, Camera: "rtsp322", BedMM: 256, Enclosed: true},
	"X1E": {Name: "X1E", Chamber: true, Door: true, Lights: 1, Camera: "rtsp322", BedMM: 256, Enclosed: true},
	"H2D": {Name: "H2D", Chamber: true, Door: true, Lights: 2, Camera: "rtsp322", BedMM: 350, Enclosed: true},
}

// ModelKey turns the printer model a sliced file names (a Bambu code such as C12, or a name such as
// "Bambu Lab P1S") into a key of Models. It returns "" when it does not know.
func ModelKey(s string) string {
	s = strings.ToLower(strings.TrimSpace(s))
	switch s {
	case "c12", "bambu lab p1s", "p1s":
		return "P1S"
	case "c11", "bambu lab p1p", "p1p":
		return "P1P"
	case "n2s", "bambu lab a1", "a1":
		return "A1"
	case "n1", "bambu lab a1 mini", "a1 mini", "a1m":
		return "A1M"
	case "bl-p001", "bl-p002", "bambu lab x1 carbon", "bambu lab x1", "x1 carbon", "x1", "x1c":
		return "X1C"
	case "c13", "bambu lab x1e", "x1e":
		return "X1E"
	case "o1d", "bambu lab h2d", "h2d":
		return "H2D"
	}
	return ""
}

var plateRe = regexp.MustCompile(`plate_(\d+)\.gcode`)

// Alert is a printer notice (an HMS entry) in plain words.
type Alert struct {
	Code string `json:"code"`
	Text string `json:"text"`
}

// Issue is one problem the watchdogs found, in the words a screen shows: Title is the card's first line, Sub its second, Word the status
// word in capitals. Level is "error" (look at the printer now) or "warning" (worth a look soon).
type Issue struct {
	ID    string `json:"id"`
	Level string `json:"level"`
	Word  string `json:"word"`
	Title string `json:"title"`
	Sub   string `json:"sub"`
	Code  string `json:"code,omitempty"` // the printer's own code, when it reported one
	Link  string `json:"link,omitempty"` // where that code is explained
	Since int64  `json:"since,omitempty"`
}

// Caps is what this model can show, so the screens hide what it doesn't have.
type Caps struct {
	Chamber bool   `json:"chamber"`
	Door    bool   `json:"door"`
	Lights  int    `json:"lights"`
	Camera  string `json:"camera"`
	Tested  bool   `json:"tested"`
}

// SetModel records the model and what it can do.
func (st *Store) SetModel(m Model) {
	st.mu.Lock()
	defer st.mu.Unlock()
	st.s.Caps = Caps{m.Chamber, m.Door, m.Lights, m.Camera, m.Tested}
}

// Temp is a current and target temperature in Celsius.
type Temp struct {
	Now    float64 `json:"now"`
	Target float64 `json:"target"`
}

type Tray struct {
	Unit   int    `json:"unit"`
	Slot   int    `json:"slot"`
	Type   string `json:"type"`
	Color  string `json:"color"`  // #rrggbb
	Remain int    `json:"remain"` // percent, -1 unknown
	Active bool   `json:"active"`
	// Humidity is the AMS unit's dryness reading, 1 to 5 as the printer reports it (5 is the driest); 0 when it did not say.
	Humidity int `json:"humidity,omitempty"`
	// Weight is the spool's full weight in grams as its tag says (0 when unknown); with Remain it gives about how many grams are left.
	Weight int `json:"weight,omitempty"`
	// Temp is the AMS unit's own temperature in degrees C, when the unit reports one.
	Temp float64 `json:"temp,omitempty"`
	// Sub is the maker's product line ("Bambu PLA Basic"), Profile the printer's profile id ("GFA00" is Bambu PLA Basic), and TempMin/TempMax the
	// nozzle range the spool's tag asks for. They help tell a family when the plain type is generic or missing.
	Sub     string `json:"sub,omitempty"`
	Profile string `json:"profile,omitempty"`
	TempMin int    `json:"tempMin,omitempty"`
	TempMax int    `json:"tempMax,omitempty"`
	// Spool is a short private id of the spool's own tag (never the raw tag), empty when the printer says unknown (all zeros). New is true the
	// first time Paddy sees that spool.
	Spool string `json:"spool,omitempty"`
	New   bool   `json:"new,omitempty"`
}

// State is everything the UI needs, and nothing it does not.
// WatchInfo is what the screens show about AI Watch.
type WatchInfo struct {
	On        bool   `json:"on"`
	Status    string `json:"status,omitempty"`  // the last verdict: ok, warning or failing; empty before the first
	Problem   string `json:"problem,omitempty"` // spaghetti, detached, blob, layer-shift, no-extrusion, smoke, flame, other or none
	Reason    string `json:"reason,omitempty"`
	At        int64  `json:"at,omitempty"`        // when that verdict was made (unix seconds)
	AlertAt   int64  `json:"alertAt,omitempty"`   // when the last alert was raised (unix seconds); 0 for none
	Alert     string `json:"alert,omitempty"`     // the status of that alert: warning or failing
	Checking  bool   `json:"checking,omitempty"`  // a look is being taken right now, or a doubt is waiting for a second look (the quiet "checking again" state)
	LightAuto bool   `json:"lightAuto,omitempty"` // AI Watch turned the chamber light on and will turn it off at the end of the print
	Class     string `json:"class,omitempty"`     // what kind of finding the last look was: print, safety, camera, light or unclear
	Frames    int    `json:"frames,omitempty"`    // how many pictures the last look compared (2 for a re-check)
	Votes     int    `json:"votes,omitempty"`     // agreeing verdicts so far on a doubt or a confirmed state
	Need      int    `json:"need,omitempty"`      // how many the next level needs
	Conf      int    `json:"conf,omitempty"`      // how sure the model said it was in the last verdict, percent (0 when it gave none)
	Down      bool   `json:"down,omitempty"`      // the last look failed (the model or the camera did not answer); cleared by the next good one
	Every     int    `json:"every,omitempty"`     // minutes between looks
	Model     string `json:"model,omitempty"`     // which AI looks: its model name
}

type State struct {
	// Signed is true when the printer says it only takes signed commands (cloud mode): Paddy can read it but not drive it.
	Signed bool `json:"signed"`
	// ViewOnly is filled in by the server for each screen: what Signed and the "Printer control" setting come to.
	ViewOnly bool   `json:"viewOnly"`
	Online   bool   `json:"online"`
	Model    string `json:"model"`
	Name     string `json:"name"` // what the owner calls it, defaults to the model
	Caps     Caps   `json:"caps"`
	PrintID  string `json:"printId,omitempty"` // changes with each print
	// Now and UTCOffset are filled in for each screen as the state is sent: the server's clock and its zone, DST included.
	Now       int64  `json:"now,omitempty"`
	UTCOffset *int   `json:"utcOffset,omitempty"`
	Zone      string `json:"zone,omitempty"`
	ZoneName  string `json:"zoneName,omitempty"` // the IANA name of that zone, such as America/New_York

	// Presence and PresenceLevel are the "Wake when someone is near" setting, filled in for each screen as the state is sent (the
	// Tab5 follows them). Presence is a pointer so an explicit false is sent: a Tab5 that sees none knows the server is older.
	Presence      *bool `json:"presence,omitempty"`
	PresenceLevel int   `json:"presenceLevel,omitempty"`

	// AutoBright, DarkFrom and DarkTo are the Tab5's Auto appearance settings (Auto brightness, and the dark hours Auto uses when no camera
	// works), filled in for each screen as the state is sent. Pointers, so an explicit false and an hour of 0 are sent.
	AutoBright *bool `json:"autoBright,omitempty"`
	DarkFrom   *int  `json:"darkFrom,omitempty"`
	DarkTo     *int  `json:"darkTo,omitempty"`

	// PrintTips and TipsHidden are the "Show print tips" setting and the materials whose start card was told "don't show again",
	// filled in for each screen as the state is sent. PrintTips is a pointer so an explicit false is sent.
	PrintTips  *bool    `json:"printTips,omitempty"`
	TipsHidden []string `json:"tipsHidden,omitempty"`

	// Watch is AI Watch, filled in for each screen as the state is sent: whether it is on, the last verdict, and when it last raised an alert
	// (a screen plays its warning tone when AlertAt changes). Nil on a server with no AI Watch.
	Watch *WatchInfo `json:"watch,omitempty"`

	// Issues are what the safety and mechanical watchdogs see right now (heat, a stalled print, a printer fault), filled in for each screen
	// as the state is sent, worst first. Empty when all is well. See internal/safety.
	Issues []Issue `json:"issues,omitempty"`

	// Health is the worst row of the Health page ("ok", "warn" or "bad"), filled in for each screen as the state is sent; the header icon follows it.
	Health string `json:"health,omitempty"`

	AlertsTo  string `json:"alertsTo,omitempty"` // where every alert goes when the owner set one shared address ("Bark"); empty: people choose their own
	AskAlerts bool   `json:"askAlerts"`          // a print just started and nobody has answered "want alerts?"
	Plate     int    `json:"plate,omitempty"`    // which plate is printing
	Skipped   []int  `json:"skipped"`            // object ids already skipped
	Phase     string `json:"phase"`              // idle, prepare, printing, paused, done, failed, offline
	// SoundTest is when (unix milliseconds) someone asked the Tab5 to play its test chime; a screen plays it when the number changes.
	SoundTest int64 `json:"soundTest,omitempty"`
	// EndedAt is when the server saw the print finish or fail (unix seconds); 0 when it did not see it happen, so the result is old news.
	EndedAt int64  `json:"endedAt,omitempty"`
	Job     string `json:"job"`
	Percent int    `json:"percent"`
	Layer   int    `json:"layer"`
	Layers  int    `json:"layers"`
	Minutes int    `json:"minutes"` // remaining
	// TempUnit ("C" or "F"), Clock24, DateOrder ("mdy" or "dmy") and RegionName are the units the server chose (its Region and units setting); every
	// screen shows temperatures and times with them. All temperatures in the state stay in degrees C.
	// RanMin is how many minutes the print that just ended ran (done or failed); the finished card says "Print took 2 h 31 m".
	RanMin     int    `json:"ranMin,omitempty"`
	TempUnit   string `json:"tempUnit,omitempty"`
	Clock24    *bool  `json:"clock24,omitempty"`
	DateOrder  string `json:"dateOrder,omitempty"`
	RegionName string `json:"regionName,omitempty"`
	LightOffIn int    `json:"lightOffIn,omitempty"` // seconds until the light goes off by itself while the printer is idle; 0 when it is not counting down
	Nozzle     Temp   `json:"nozzle"`
	Bed        Temp   `json:"bed"`
	Chamber    Temp   `json:"chamber"`
	Part       int    `json:"fanPart"` // percent
	Aux        int    `json:"fanAux"`
	Exhaust    int    `json:"fanExhaust"`
	Speed      int    `json:"speed"` // 1 silent .. 4 ludicrous
	Light      bool   `json:"light"`
	Trays      []Tray `json:"trays"`
	// Ext is the external spool (the one that feeds without an AMS); nil when the printer does not report one.
	Ext *Tray `json:"ext,omitempty"`
	// Changing is true while the printer is swapping filament (tray_tar names a tray other than the one loaded).
	Changing bool `json:"changing,omitempty"`
	// Stage is the printer's own step number (stg_cur: 1 is bed leveling, 2 bed heating, 7 nozzle heating and so on, 0 printing, -1 none) and
	// StageWord says it in a few plain words (see stages.go). Prepare is the file preparation percent while a job is being sent or sliced.
	Stage     int    `json:"stage"`
	StageWord string `json:"stageWord,omitempty"`
	Prepare   int    `json:"prepare,omitempty"`
	// PrinterAI is what the printer itself says about its own detectors (xcam and print_option); nil when it reports none. Read only.
	PrinterAI *PrinterAI `json:"printerAI,omitempty"`
	// CmdEcho is the plain failure when the printer did not confirm the last temperature command; empty when it did or nothing was sent.
	CmdEcho string `json:"cmdEcho,omitempty"`
	// SpoolChanged is "Spool changed in slot 2" when a tray's spool id differs from the last one seen there, with the unix time; clients show it
	// once per time stamp.
	SpoolChanged   string `json:"spoolChanged,omitempty"`
	SpoolChangedAt int64  `json:"spoolChangedAt,omitempty"`
	// LightMode is the chamber light's own word (on, off or flashing); WorkLight is the work light's, only when the printer has one.
	LightMode string  `json:"lightMode,omitempty"`
	WorkLight string  `json:"workLight,omitempty"`
	Error     string  `json:"error,omitempty"`
	ErrorCode string  `json:"errorCode,omitempty"` // for searching, like 0300 400C
	Alerts    []Alert `json:"alerts"`
	Firmware  string  `json:"firmware,omitempty"`
	// FirmwareNew is the newer printer firmware the printer says it can install, if any.
	FirmwareNew string `json:"firmwareNew,omitempty"`
	// Door is true while the door sensor (X1 and H2 models) reports the door open.
	Door bool `json:"door"`
	// NozzleMM is the nozzle diameter in millimeters the printer reports, 0 when it has not said.
	NozzleMM float64 `json:"nozzleMM,omitempty"`
	Wifi     string  `json:"wifi,omitempty"`
	LastSeen int64   `json:"lastSeen"`          // unix seconds of the last report, 0 if never
	Problem  string  `json:"problem,omitempty"` // when offline: "network" or "code"
}

// Store holds the latest State and merges reports into it.
type Store struct {
	sawFun    bool // "fun" wins over "flag3" once the printer has sent it
	mu        sync.Mutex
	s         State
	trays     map[int]Tray
	trayNow   int // the last tray_now the printer said (see applyAMS)
	trayTar   int // the last tray_tar: the tray a filament change is heading for, -1 none
	echoSeen  bool
	OnSpool   func(id string, slot int, now int64) bool // set once at start: records a spool and says whether it is new
	slotSpool map[int]string
	echo      []echoLine                 // the last 20 printer log lines about gcode it ran; memory only, never written to disk or logged
	rawFan    map[string]json.RawMessage // the last raw fan fields the printer sent, for /api/debug/ams (see RawAMS)
	rawAMS    json.RawMessage            // the last ams and vt_tray objects as the printer sent them, for /api/debug/ams (see RawAMS)
	rawExt    json.RawMessage
	state     string
	errCode   int
	// prepUntil: a print is being sent and sliced (the printer answers project_file and project_slicing) before its state says so;
	// until then a finished print's phase would read done and the screens would offer to move or heat it.
	prepUntil time.Time
}

func NewStore(model string) *Store {
	return &Store{s: State{Model: model, Name: model, Phase: "offline", Speed: 2, Trays: []Tray{}}, trays: map[int]Tray{}, trayNow: -1, trayTar: -1}
}

func (st *Store) Snapshot() State {
	st.mu.Lock()
	defer st.mu.Unlock()
	return st.s
}

// SetName sets the display name (ignored when empty).
func (st *Store) SetName(n string) {
	st.mu.Lock()
	defer st.mu.Unlock()
	if n = strings.TrimSpace(n); n != "" {
		st.s.Name = n
	}
}

// SetPrint records a new print and whether to ask about alerts.
func (st *Store) SetPrint(id string, ask bool) {
	st.mu.Lock()
	defer st.mu.Unlock()
	st.s.PrintID, st.s.AskAlerts = id, ask
}

// SetAlertsTo says where the owner sent every alert (shown in Menu, Alerts).
func (st *Store) SetAlertsTo(d string) {
	st.mu.Lock()
	defer st.mu.Unlock()
	st.s.AlertsTo = d
}

// ClearAsk stops asking about alerts for the current print.
func (st *Store) ClearAsk() {
	st.mu.Lock()
	defer st.mu.Unlock()
	st.s.AskAlerts = false
}

// SetProblem says why the printer is unreachable: "network" or "code" (bad access code).
func (st *Store) SetProblem(p string) {
	st.mu.Lock()
	defer st.mu.Unlock()
	st.s.Problem = p
}

func (st *Store) SetOnline(on bool) {
	st.mu.Lock()
	defer st.mu.Unlock()
	st.s.Online = on
	if on {
		st.s.Problem = ""
	}
	if !on {
		st.setPhase("offline")
	} else {
		st.setPhase(st.phaseNow())
	}
}

// setPhase changes the phase and keeps EndedAt honest: stamped only when a print is seen ending, cleared when the result goes away.
func (st *Store) setPhase(p string) {
	was := st.s.Phase
	ended := func(x string) bool { return x == "done" || x == "failed" }
	switch {
	case ended(p) && !ended(was) && was != "offline": // seen happening, not already there when the server came up
		st.s.EndedAt = time.Now().Unix()
	case ended(p) && ended(was):
		if was == "done" && p == "failed" || was == "failed" && p == "done" {
			st.s.EndedAt = time.Now().Unix()
		}
	case !ended(p) && p != "offline":
		st.s.EndedAt = 0
	}
	st.s.Phase = p
}

// ResetTrays forgets every filament slot, so the next report starts the list over.
func (st *Store) ResetTrays() {
	st.mu.Lock()
	defer st.mu.Unlock()
	st.trays = map[int]Tray{}
	st.s.Trays = []Tray{}
}

// Temp values: new firmware packs current in the low 16 bits and target in the
// high 16 bits of one integer; older firmware sends a plain float.
func unpack(v float64) (now, target float64) {
	if v > 65535 {
		n := int64(v)
		return float64(n & 0xffff), float64(n >> 16)
	}
	return v, -1
}

// refusedText says why the printer rejected a command: it was starting a print (prepare), or it is the authorization check.
func refusedText(phase string) string {
	if phase == "prepare" {
		return hms.RefusedBusyText
	}
	return hms.RefusedAuthText
}

// phaseNow is the phase from the printer's state, except that a print being sent shows as prepare.
func (st *Store) phaseNow() string {
	p := phase(st.state, st.errCode)
	if (p == "idle" || p == "done" || p == "failed") && time.Now().Before(st.prepUntil) {
		return "prepare"
	}
	return p
}

func phase(gcode string, errCode int) string {
	switch gcode {
	case "RUNNING":
		return "printing"
	case "PREPARE", "SLICING":
		return "prepare"
	case "PAUSE":
		return "paused"
	case "FINISH":
		return "done"
	case "FAILED":
		return "failed"
	}
	return "idle"
}

func pct15(v float64) int { return int(math.Round(v / 15 * 100)) }

// Apply merges one raw report. It returns false if it was not a status report.
func (st *Store) Apply(raw []byte) bool {
	var env struct {
		Print map[string]json.RawMessage `json:"print"`
		Info  struct {
			Command string `json:"command"`
			Module  []struct {
				Name  string `json:"name"`
				SwVer string `json:"sw_ver"`
			} `json:"module"`
		} `json:"info"`
	}
	if json.Unmarshal(raw, &env) != nil {
		return false
	}
	if env.Print == nil {
		if env.Info.Command == "get_version" { // the printer's firmware is the "ota" module's sw_ver
			for _, m := range env.Info.Module {
				if m.Name == "ota" && m.SwVer != "" {
					st.mu.Lock()
					st.s.Firmware = m.SwVer
					st.mu.Unlock()
					return true
				}
			}
		}
		return false
	}
	st.mu.Lock()
	defer st.mu.Unlock()
	p := env.Print
	num := func(k string) (float64, bool) {
		b, ok := p[k]
		if !ok {
			return 0, false
		}
		var f float64
		if json.Unmarshal(b, &f) == nil {
			return f, true
		}
		var s string // some firmware sends numbers as strings
		if json.Unmarshal(b, &s) == nil {
			if _, err := fmt.Sscanf(s, "%g", &f); err == nil {
				return f, true
			}
		}
		return 0, false
	}
	str := func(k string) (string, bool) {
		var s string
		b, ok := p[k]
		return s, ok && json.Unmarshal(b, &s) == nil
	}
	s := &st.s
	s.LastSeen = time.Now().Unix()
	if cmd, ok := str("command"); ok && cmd != "push_status" && cmd != "pushall" {
		// the printer's own answer to a command Paddy sent: what it was called and whether it took it (nothing secret in it)
		res, _ := str("result")
		why, _ := str("reason")
		par, _ := str("param")
		if cmd == "project_file" || cmd == "project_slicing" {
			st.prepUntil = time.Now().Add(45 * time.Second)
		}
		log.Printf("printer replied to %s %q: result=%q reason=%q", cmd, strings.TrimSpace(par), res, why)
	}
	if v, ok := str("gcode_state"); ok {
		st.state = v
	}
	if v, ok := num("print_error"); ok {
		st.errCode = int(v)
		if st.errCode != 0 {
			c := hms.ErrorCode(st.errCode)
			s.Error, s.ErrorCode = hms.Text(c), hms.Spaced(c)
		} else {
			s.Error, s.ErrorCode = "", ""
		}
	}
	if b, ok := p["hms"]; ok {
		var hs []struct {
			Attr, Code uint32
			Timestamp  int64
		}
		if json.Unmarshal(b, &hs) == nil {
			s.Alerts = []Alert{}
			for _, h := range hs {
				if len(s.Alerts) == 5 {
					break
				}
				c := hms.HMSCode(h.Attr, h.Code)
				if hms.CommandRefused(c) {
					// The printer says it rejected one command. Say it plainly, and only while it is fresh: a
					// standing entry from minutes ago blocks nothing, because later commands are accepted.
					if h.Timestamp > 0 && time.Since(time.Unix(h.Timestamp, 0)) > 10*time.Minute {
						continue
					}
					s.Alerts = append(s.Alerts, Alert{Code: hms.Spaced(c), Text: refusedText(st.phaseNow())})
					continue
				}
				s.Alerts = append(s.Alerts, Alert{Code: hms.Spaced(c), Text: hms.Text(c)})
			}
		}
	}
	if v, ok := str("gcode_file"); ok {
		if m := plateRe.FindStringSubmatch(v); m != nil {
			s.Plate, _ = strconv.Atoi(m[1])
		}
	}
	if b, ok := p["s_obj"]; ok {
		var ids []int
		if json.Unmarshal(b, &ids) == nil {
			s.Skipped = ids
		}
	}
	if v, ok := str("subtask_name"); ok && v != "" {
		s.Job = strings.TrimSuffix(v, ".3mf")
	} else if v, ok := str("gcode_file"); ok && s.Job == "" {
		s.Job = strings.TrimSuffix(v, ".gcode")
	}
	if v, ok := num("mc_percent"); ok {
		s.Percent = int(v)
	}
	if v, ok := num("layer_num"); ok {
		s.Layer = int(v)
	}
	if v, ok := num("total_layer_num"); ok {
		s.Layers = int(v)
	}
	if v, ok := num("mc_remaining_time"); ok {
		s.Minutes = int(v)
	}
	temp := func(t *Temp, packed, legacy, legacyTarget string) {
		if v, ok := num(packed); ok {
			now, target := unpack(v)
			t.Now = now
			if target >= 0 {
				t.Target = target
			}
			return
		}
		if v, ok := num(legacy); ok {
			t.Now = v
		}
		if v, ok := num(legacyTarget); ok {
			t.Target = v
		}
	}
	temp(&s.Nozzle, "nozzle_temp_packed", "nozzle_temper", "nozzle_target_temper")
	temp(&s.Bed, "bed_temp_packed", "bed_temper", "bed_target_temper")
	if v, ok := num("chamber_temper"); ok {
		s.Chamber.Now = v
	}
	for _, k := range []string{"cooling_fan_speed", "big_fan1_speed", "big_fan2_speed", "heatbreak_fan_speed", "fan_gear", "aux_part_fan"} {
		if b, ok := p[k]; ok { // keep what the printer said, as it said it: a partial push that leaves a fan out keeps the last value, here and in the state
			if st.rawFan == nil {
				st.rawFan = map[string]json.RawMessage{}
			}
			st.rawFan[k] = append(json.RawMessage(nil), b...)
		}
	}
	if v, ok := num("cooling_fan_speed"); ok {
		s.Part = pct15(v)
	}
	if v, ok := num("big_fan1_speed"); ok {
		s.Aux = pct15(v)
	}
	if v, ok := num("big_fan2_speed"); ok {
		s.Exhaust = pct15(v)
	}
	if v, ok := num("spd_lvl"); ok && v >= 1 && v <= 4 {
		s.Speed = int(v)
	}
	if b, ok := p["lights_report"]; ok {
		var ls []struct{ Node, Mode string }
		if json.Unmarshal(b, &ls) == nil {
			for _, l := range ls {
				switch l.Node {
				case "chamber_light":
					s.Light = l.Mode == "on"
					s.LightMode = l.Mode
				case "work_light":
					s.WorkLight = l.Mode
				}
			}
		}
	}
	st.readEcho(p)
	st.readPrinterAI(p)
	if v, ok := str("fun"); ok && v != "" {
		if n, err := strconv.ParseUint(v, 16, 64); err == nil {
			st.sawFun, s.Signed = true, n&0x20000000 != 0
		}
	} else if v, ok := num("flag3"); ok && !st.sawFun {
		s.Signed = int64(v)&0x10000 != 0
	}
	if v, ok := num("stg_cur"); ok {
		s.Stage = int(v)
		s.StageWord = StageWord(s.Stage)
	}
	if v, ok := num("gcode_file_prepare_percent"); ok && v >= 0 && v <= 100 {
		s.Prepare = int(v)
	}
	if v, ok := str("wifi_signal"); ok {
		s.Wifi = v
	}
	if v, ok := num("nozzle_diameter"); ok && v > 0 && v < 3 {
		s.NozzleMM = v
	}
	if v, ok := str("sw_ver"); ok {
		s.Firmware = v
	}
	if v, ok := num("home_flag"); ok && v >= 0 && v < 1<<32 {
		s.Door = int64(v)>>23&1 == 1
	}
	if b, ok := p["upgrade_state"]; ok {
		var u struct {
			State   int    `json:"new_version_state"`
			Version string `json:"ota_new_version_number"`
		}
		if json.Unmarshal(b, &u) == nil {
			s.FirmwareNew = ""
			if u.State == 1 && u.Version != "" && u.Version != s.Firmware {
				s.FirmwareNew = u.Version
			}
		}
	}
	if b, ok := p["ams"]; ok {
		st.applyAMS(b)
	}
	if b, ok := p["vt_tray"]; ok {
		st.applyExt(b)
	}
	if !s.Online {
		st.setPhase("offline")
	} else {
		st.setPhase(st.phaseNow())
	}
	return true
}

func (st *Store) applyAMS(b json.RawMessage) {
	st.rawAMS = append(json.RawMessage(nil), b...)
	var a struct {
		TrayNow json.RawMessage `json:"tray_now"` // text or a number, and absent from some partial pushes
		TrayTar json.RawMessage `json:"tray_tar"`
		Units   []struct {
			ID       string `json:"id"`
			Humidity string `json:"humidity"`
			Temp     string `json:"temp"`
			Trays    []struct {
				ID      string      `json:"id"`
				Weight  string      `json:"tray_weight"`
				Type    *string     `json:"tray_type"`
				Color   *string     `json:"tray_color"`
				Remain  json.Number `json:"remain"`
				Sub     *string     `json:"tray_sub_brands"`
				Profile *string     `json:"tray_info_idx"`
				TempMin string      `json:"nozzle_temp_min"`
				TempMax string      `json:"nozzle_temp_max"`
				UUID    string      `json:"tray_uuid"`
				TagUID  string      `json:"tag_uid"`
			} `json:"tray"`
		} `json:"ams"`
	}
	if json.Unmarshal(b, &a) != nil {
		return
	}
	// The tray in use: the printer says it as text ("3") or a number, 254 is the external spool and 255 none. A push that does not carry it (the
	// printer sends partial ams updates) leaves what was last said, so the active spool does not blink out between pushes.
	if n, ok := trayNum(a.TrayNow); ok {
		st.trayNow = n
	}
	if n, ok := trayNum(a.TrayTar); ok {
		st.trayTar = n
	}
	now := st.trayNow
	for _, u := range a.Units {
		var unit, hum int
		fmt.Sscanf(u.ID, "%d", &unit)
		fmt.Sscanf(u.Humidity, "%d", &hum)
		if hum < 1 || hum > 5 {
			hum = 0
		}
		var utemp float64
		fmt.Sscanf(u.Temp, "%g", &utemp)
		if utemp < 0 || utemp > 100 {
			utemp = 0
		}
		for _, t := range u.Trays {
			var slot int
			fmt.Sscanf(t.ID, "%d", &slot)
			// A partial push names only what changed, so each field keeps its last value unless this push carries it.
			cur, had := st.trays[unit*4+slot]
			if !had {
				cur = Tray{Unit: unit, Slot: slot, Remain: -1}
			}
			if rem, err := t.Remain.Int64(); err == nil {
				cur.Remain = int(rem)
			}
			if t.Type != nil {
				cur.Type = trayType(*t.Type)
			}
			if t.Color != nil {
				cur.Color = trayColor(*t.Color)
			}
			if t.Sub != nil {
				cur.Sub = trayType(*t.Sub)
			}
			if t.Profile != nil {
				cur.Profile = trayType(*t.Profile)
			}
			if t.TempMin != "" {
				cur.TempMin = tempC(t.TempMin)
			}
			if t.TempMax != "" {
				cur.TempMax = tempC(t.TempMax)
			}
			if t.Weight != "" {
				var wt int
				fmt.Sscanf(t.Weight, "%d", &wt)
				if wt < 0 || wt > 20000 {
					wt = 0
				}
				cur.Weight = wt
			}
			if u.Humidity != "" {
				cur.Humidity = hum
			}
			if u.Temp != "" {
				cur.Temp = utemp
			}
			if t.UUID != "" || t.TagUID != "" {
				id := spools.ID(t.UUID, t.TagUID)
				idx := unit*4 + slot
				if id == "" { // the tag says unknown: the spool left or has no tag
					cur.Spool, cur.New = "", false
				} else {
					now := time.Now().Unix()
					if prev := st.slotSpool[idx]; prev != "" && prev != id {
						st.s.SpoolChanged, st.s.SpoolChangedAt = fmt.Sprintf("Spool changed in slot %d", idx+1), now
					}
					if st.slotSpool == nil {
						st.slotSpool = map[int]string{}
					}
					st.slotSpool[idx] = id
					isNew := false
					if st.OnSpool != nil {
						isNew = st.OnSpool(id, idx, now)
					}
					cur.Spool = id
					cur.New = isNew
				}
			}
			st.trays[unit*4+slot] = cur
		}
	}
	out := make([]Tray, 0, len(st.trays))
	for i := 0; i < 64; i++ {
		if t, ok := st.trays[i]; ok {
			t.Active = i == now
			out = append(out, t)
		}
	}
	st.s.Trays = out
	st.s.Changing = st.trayTar >= 0 && st.trayTar != 255 && st.trayTar != now
	st.markExt()
}

// trayNum reads tray_now or tray_tar, which arrive as text or a number.
func trayNum(b json.RawMessage) (int, bool) {
	t := strings.Trim(string(b), `" `)
	if t == "" {
		return 0, false
	}
	var n int
	if _, err := fmt.Sscanf(t, "%d", &n); err != nil {
		return 0, false
	}
	return n, true
}

// tempC reads a nozzle temperature the printer sent as text; anything outside 0 to 500 is dropped.
func tempC(t string) int {
	var n int
	fmt.Sscanf(t, "%d", &n)
	if n < 0 || n > 500 {
		return 0
	}
	return n
}

// markExt marks the external spool active when the printer says 254.
func (st *Store) markExt() {
	if st.s.Ext != nil {
		st.s.Ext.Active = st.trayNow == 254
	}
}

// RawAMS returns the last ams and vt_tray objects as the printer sent them, with serials and spool identifiers removed, for the debug route.
func (st *Store) RawAMS() map[string]any {
	st.mu.Lock()
	defer st.mu.Unlock()
	out := map[string]any{}
	fans := map[string]any{}
	for k, b := range st.rawFan {
		var v any
		if json.Unmarshal(b, &v) == nil {
			fans[k] = v
		}
	}
	if len(fans) > 0 {
		out["fans"] = fans
	}
	for k, b := range map[string]json.RawMessage{"ams": st.rawAMS, "vt_tray": st.rawExt} {
		var v any
		if len(b) > 0 && json.Unmarshal(b, &v) == nil {
			out[k] = redactAMS(v)
		}
	}
	return out
}

func redactAMS(v any) any {
	switch x := v.(type) {
	case map[string]any:
		for k, e := range x {
			switch k {
			case "sn", "tray_uuid", "tag_uid", "tray_id_name", "dev_id", "ams_id", "chip_id":
				x[k] = "redacted"
			default:
				x[k] = redactAMS(e)
			}
		}
	case []any:
		for i := range x {
			x[i] = redactAMS(x[i])
		}
	}
	return v
}

var hex6 = regexp.MustCompile(`^[0-9a-fA-F]{6}`)

// trayColor turns the printer's RRGGBBAA text into "#rrggbb", or "" when it is not hex. It reaches pages and CSS, so nothing else passes.
func trayColor(c string) string {
	if !hex6.MatchString(c) {
		return ""
	}
	return "#" + strings.ToLower(c[:6])
}

// trayType keeps a filament name short (the real ones are a few letters).
func trayType(t string) string {
	if r := []rune(t); len(r) > 32 {
		return string(r[:32])
	}
	return t
}

// applyExt reads the external spool the printer reports next to the AMS.
func (st *Store) applyExt(b json.RawMessage) {
	st.rawExt = append(json.RawMessage(nil), b...)
	var t struct {
		Type    *string     `json:"tray_type"`
		Color   *string     `json:"tray_color"`
		Remain  json.Number `json:"remain"`
		Sub     *string     `json:"tray_sub_brands"`
		Profile *string     `json:"tray_info_idx"`
		TempMin string      `json:"nozzle_temp_min"`
		TempMax string      `json:"nozzle_temp_max"`
	}
	if json.Unmarshal(b, &t) != nil {
		return
	}
	cur := Tray{Unit: -1, Slot: 0, Remain: -1}
	if st.s.Ext != nil {
		cur = *st.s.Ext
	}
	if rem, err := t.Remain.Int64(); err == nil {
		cur.Remain = int(rem)
	}
	if t.Type != nil {
		cur.Type = trayType(*t.Type)
	}
	if t.Color != nil {
		cur.Color = trayColor(*t.Color)
	}
	if t.Sub != nil {
		cur.Sub = trayType(*t.Sub)
	}
	if t.Profile != nil {
		cur.Profile = trayType(*t.Profile)
	}
	if t.TempMin != "" {
		cur.TempMin = tempC(t.TempMin)
	}
	if t.TempMax != "" {
		cur.TempMax = tempC(t.TempMax)
	}
	st.s.Ext = &cur
	st.markExt()
}

// ---- commands ----

func req(group, command string, extra map[string]any) []byte {
	m := map[string]any{"sequence_id": "0", "command": command}
	for k, v := range extra {
		m[k] = v
	}
	b, _ := json.Marshal(map[string]any{group: m})
	return b
}

func PushAll() []byte { return req("pushing", "pushall", nil) }

// GetVersion asks for the module versions, which is where the printer reports its firmware. Read only.
func GetVersion() []byte { return req("info", "get_version", nil) }
func Pause() []byte      { return req("print", "pause", nil) }
func Resume() []byte     { return req("print", "resume", nil) }
func Stop() []byte       { return req("print", "stop", nil) }

func Speed(level int) []byte {
	if level < 1 || level > 4 {
		level = 2
	}
	return req("print", "print_speed", map[string]any{"param": fmt.Sprint(level)})
}

func Light(on bool) []byte {
	mode := "off"
	if on {
		mode = "on"
	}
	return req("system", "ledctrl", map[string]any{"led_node": "chamber_light", "led_mode": mode,
		"led_on_time": 500, "led_off_time": 500, "loop_times": 0, "interval_time": 0})
}

func GCode(line string) []byte {
	return req("print", "gcode_line", map[string]any{"param": line + "\n"})
}

// Fan returns the gcode for fan 1 part, 2 aux, 3 exhaust, rounded to 10%.
func Fan(fan, percent int) []byte {
	if percent < 0 {
		percent = 0
	}
	if percent > 100 {
		percent = 100
	}
	percent = (percent + 5) / 10 * 10
	return GCode(fmt.Sprintf("M106 P%d S%d", fan, percent*255/100))
}

// Heat builds M104 nozzle, M140 bed. Targets are clamped to safe ranges.
func Heat(kind string, c int) ([]byte, error) {
	switch kind {
	case "nozzle":
		if c < 0 || c > 300 {
			return nil, fmt.Errorf("nozzle target must be 0 to 300")
		}
		return GCode(fmt.Sprintf("M104 S%d", c)), nil
	case "bed":
		if c < 0 || c > 110 {
			return nil, fmt.Errorf("bed target must be 0 to 110")
		}
		return GCode(fmt.Sprintf("M140 S%d", c)), nil
	}
	return nil, fmt.Errorf("unknown heater %q", kind)
}

// Home sends all axes home.
func Home() []byte { return GCode("G28") }

// Move jogs one axis by a relative distance in millimetres.
func Move(axis string, mm int) ([]byte, error) {
	limit, feed := 100, 3000
	switch axis {
	case "X", "Y":
	case "Z":
		limit, feed = 50, 600
	default:
		return nil, fmt.Errorf("unknown axis %q", axis)
	}
	if mm == 0 || mm > limit || mm < -limit {
		return nil, fmt.Errorf("move %s by 1 to %d mm", axis, limit)
	}
	return GCode(fmt.Sprintf("G91\nG1 %s%d F%d\nG90", axis, mm, feed)), nil
}

// Extrude pushes (positive) or pulls (negative) filament by millimetres.
func Extrude(mm int) ([]byte, error) {
	if mm == 0 || mm > 100 || mm < -100 {
		return nil, fmt.Errorf("extrude 1 to 100 mm")
	}
	return GCode(fmt.Sprintf("M83\nG1 E%d F300", mm)), nil
}

// PrinterAI is the printer's own detection settings. Flags keeps each on/off switch it reports (spaghetti_detector, first_layer_inspector,
// buildplate_marker_detector, printing_monitor, pileup, clump and airprint detectors, allow_skip_parts, auto_recovery, filament_tangle_detect,
// nozzle_blob_detect); Sensitivity is halt_print_sensitivity. Partial pushes keep what an earlier one said.
type PrinterAI struct {
	Flags       map[string]bool `json:"flags"`
	Sensitivity string          `json:"sensitivity,omitempty"`
}

var aiFlagNames = map[string]bool{
	"spaghetti_detector": true, "first_layer_inspector": true, "buildplate_marker_detector": true, "printing_monitor": true,
	"pileup_detector": true, "clump_detector": true, "airprint_detector": true, "allow_skip_parts": true,
	"auto_recovery": true, "filament_tangle_detect": true, "nozzle_blob_detect": true,
}

func (st *Store) readPrinterAI(p map[string]json.RawMessage) {
	for _, key := range []string{"xcam", "print_option"} {
		b, ok := p[key]
		if !ok {
			continue
		}
		var m map[string]json.RawMessage
		if json.Unmarshal(b, &m) != nil {
			continue
		}
		for k, v := range m {
			var on bool
			switch {
			case aiFlagNames[k] && json.Unmarshal(v, &on) == nil:
				st.aiFlag(k, on)
			case aiFlagNames[k]: // some firmware sends 0/1 or "true"
				var n int
				var t string
				if json.Unmarshal(v, &n) == nil {
					st.aiFlag(k, n != 0)
				} else if json.Unmarshal(v, &t) == nil {
					st.aiFlag(k, t == "true" || t == "1")
				}
			case k == "halt_print_sensitivity":
				var t string
				if json.Unmarshal(v, &t) == nil && len(t) <= 16 {
					st.s.PrinterAI = st.aiCopy()
					st.s.PrinterAI.Sensitivity = t
				}
			}
		}
	}
}

func (st *Store) aiFlag(k string, on bool) {
	st.s.PrinterAI = st.aiCopy()
	st.s.PrinterAI.Flags[k] = on
}

// aiCopy returns a private copy of the detector settings (snapshots share the old one, so it is never changed in place).
func (st *Store) aiCopy() *PrinterAI {
	n := &PrinterAI{Flags: map[string]bool{}}
	if o := st.s.PrinterAI; o != nil {
		n.Sensitivity = o.Sensitivity
		for k, v := range o.Flags {
			n.Flags[k] = v
		}
	}
	return n
}

type echoLine struct {
	at   time.Time
	text string
}

// readEcho keeps the printer's own log lines about gcode it ran ("[LINK] GcodeLine ... ok: M140 S60"), the last 20, in memory only.
func (st *Store) readEcho(p map[string]json.RawMessage) {
	var lines []string
	for _, b := range []json.RawMessage{p["push_info"], p["mc_print"]} {
		if len(b) == 0 {
			continue
		}
		var t string
		if json.Unmarshal(b, &t) == nil {
			lines = append(lines, t)
			continue
		}
		var o struct {
			Push string `json:"push_info"`
		}
		if json.Unmarshal(b, &o) == nil && o.Push != "" {
			lines = append(lines, o.Push)
		}
	}
	for _, l := range lines {
		for _, one := range strings.Split(l, "\n") {
			if strings.Contains(one, "GcodeLine") {
				st.echoSeen = true
				st.echo = append(st.echo, echoLine{time.Now(), strings.TrimSpace(one)})
				if len(st.echo) > 20 {
					st.echo = st.echo[len(st.echo)-20:]
				}
			}
		}
	}
}

// Echo says whether the printer confirmed a gcode line since a time: "ok" when its log has "ok: <gcode>", "failed" when it names the line without
// ok, "" when it said nothing.
func (st *Store) Echo(gcode string, since time.Time) string {
	st.mu.Lock()
	defer st.mu.Unlock()
	res := ""
	for _, e := range st.echo {
		if e.at.Before(since) || !strings.Contains(e.text, gcode) {
			continue
		}
		if strings.Contains(e.text, "ok: "+gcode) || strings.Contains(e.text, "ok:"+gcode) {
			return "ok"
		}
		res = "failed"
	}
	return res
}

// SetCmdEcho records or clears the plain failure shown when a command was not confirmed.
func (st *Store) SetCmdEcho(msg string) {
	st.mu.Lock()
	st.s.CmdEcho = msg
	st.mu.Unlock()
}

// SawEcho says whether the printer has ever sent a gcode log line since Paddy started. A printer that never does cannot confirm anything, so a
// missing confirmation is only a problem when it does.
func (st *Store) SawEcho() bool {
	st.mu.Lock()
	defer st.mu.Unlock()
	return st.echoSeen
}

// IsRead says a request only asks the printer to report (PushAll, GetVersion): those are allowed in view only mode.
func IsRead(payload []byte) bool {
	var q map[string]json.RawMessage
	if json.Unmarshal(payload, &q) != nil || len(q) != 1 {
		return false
	}
	_, push := q["pushing"]
	_, info := q["info"]
	return push || info
}

// IsLight says whether a request only switches a light: cloud mode firmware takes that one unsigned.
func IsLight(payload []byte) bool {
	var q map[string]struct {
		Command string `json:"command"`
	}
	return json.Unmarshal(payload, &q) == nil && len(q) == 1 && q["system"].Command == "ledctrl"
}
