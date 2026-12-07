// Package safety is the watchdog that needs no AI: it reads the printer's own numbers (temperatures, targets, progress, fault codes) and
// raises an issue when they look wrong. It never sends the printer a command. Paddy is not a safety device (docs/user/safety.md): these
// checks add one more pair of eyes, nothing more, and a printer that is on fire needs a smoke alarm and a person, not a program.
//
// The monitor is pure: Observe takes a printer state and the time and answers the issues active right now. The server calls it every few
// seconds; tests call it with a fake clock and made-up readings.
package safety

import (
	_ "embed"
	"encoding/json"
	"fmt"
	"github.com/JesseWebDotCom/paddy/internal/region"
	"math"
	"regexp"
	"sort"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/hms"
)

// Config is every threshold in one place. The defaults are what a normal Bambu Lab printer never reaches.
type Config struct {
	// Heat (errors).
	OverTarget     float64       // degrees above the target that count as too hot
	OverFor        time.Duration // for how long
	HotWhenOff     float64       // a heater above this with its target at 0 is suspicious...
	HotWhenOffFor  time.Duration // ...when it has not been cooling for this long
	NozzleHeatMax  time.Duration // a nozzle target set and not reached after this long
	BedHeatMax     time.Duration // the same for the bed
	CoolingDegrees float64       // how far a heater must fall to count as cooling down

	// Mechanical (warnings).
	StallAfter      time.Duration // a running print whose layer and percent have not moved
	StallFirstLayer time.Duration // the same during the first layer, which can sit still for a long time
	StallPaused     time.Duration // the same while the printer itself is paused on an error
	UnderTarget     float64       // degrees below the nozzle target that count as cooling
	UnderFor        time.Duration // for how long
}

// DefaultConfig is the shipped setting.
func DefaultConfig() Config {
	return Config{
		OverTarget: 15, OverFor: 30 * time.Second,
		HotWhenOff: 60, HotWhenOffFor: 10 * time.Minute,
		NozzleHeatMax: 10 * time.Minute, BedHeatMax: 30 * time.Minute,
		CoolingDegrees: 3,
		StallAfter:     12 * time.Minute, StallFirstLayer: 25 * time.Minute, StallPaused: 60 * time.Minute,
		UnderTarget: 25, UnderFor: 60 * time.Second,
	}
}

// Levels.
const (
	Error   = "error"
	Warning = "warning"
)

const checkNow = "Check the printer now"

type sample struct {
	at   time.Time
	temp float64
}

// heater follows one heater (nozzle or bed) across observations.
type heater struct {
	name    string // "Nozzle" or "Bed"
	samples []sample
	target  float64

	overSince  time.Time
	offSince   time.Time
	offBase    float64
	heatSince  time.Time
	underSince time.Time
}

// Monitor holds what the watchdogs remember between observations.
type Monitor struct {
	cfg Config

	mu     sync.Mutex
	stall  stallState
	nozzle heater
	bed    heater
	active map[string]time.Time // issue id -> when it first showed
}

// New starts a monitor with the given thresholds.
func New(cfg Config) *Monitor {
	return &Monitor{cfg: cfg, nozzle: heater{name: "Nozzle"}, bed: heater{name: "Bed"}, active: map[string]time.Time{}}
}

// Result is what one observation found.
type Result struct {
	Issues []bambu.Issue // active now, errors first
	New    []bambu.Issue // the ones that were not active at the last observation: raise an alert for these
}

// stallState follows the print's progress.
type stallState struct {
	printID string
	layer   int
	percent int
	moved   time.Time // when the layer or percent last changed (or the print started)
}

// Fahrenheit makes the messages say °F; the server sets it from its Region and units setting. The monitor works in °C either way.
var Fahrenheit atomic.Bool

func unit() string {
	if Fahrenheit.Load() {
		return "F"
	}
	return "C"
}

func deg(f float64) string      { return region.TempText(unit(), f) }
func degDelta(f float64) string { return region.DeltaText(unit(), f) }

// falling says whether the heater has dropped at least by within the last window.
func (h *heater) falling(now time.Time, window time.Duration, by float64) bool {
	for _, s := range h.samples {
		if now.Sub(s.at) <= window {
			return len(h.samples) > 0 && s.temp-h.samples[len(h.samples)-1].temp >= by
		}
	}
	return false
}

func (h *heater) push(now time.Time, temp float64) {
	h.samples = append(h.samples, sample{now, temp})
	cut := 0
	for cut < len(h.samples)-1 && now.Sub(h.samples[cut].at) > 3*time.Minute {
		cut++
	}
	h.samples = h.samples[cut:]
}

// Observe takes the printer's state at a moment and returns the issues active now.
func (m *Monitor) Observe(st bambu.State, now time.Time) Result {
	m.mu.Lock()
	defer m.mu.Unlock()
	var found []bambu.Issue
	if st.Online {
		found = append(found, m.heat(&m.nozzle, st.Nozzle, st.Phase, m.cfg.NozzleHeatMax, now)...)
		found = append(found, m.heat(&m.bed, st.Bed, st.Phase, m.cfg.BedHeatMax, now)...)
		found = append(found, m.cooling(st, now)...)
		found = append(found, m.stuck(st, now)...)
		found = append(found, hmsIssues(st)...)
	} else {
		m.nozzle, m.bed = heater{name: "Nozzle"}, heater{name: "Bed"}
		m.stall = stallState{}
	}
	return m.settle(found, now)
}

// settle stamps the issues, sorts them worst first and finds the new ones.
func (m *Monitor) settle(found []bambu.Issue, now time.Time) Result {
	var res Result
	seen := map[string]bool{}
	for _, is := range found {
		if seen[is.ID] {
			continue
		}
		seen[is.ID] = true
		since, was := m.active[is.ID]
		if !was {
			since = now
			m.active[is.ID] = now
		}
		is.Since = since.Unix()
		res.Issues = append(res.Issues, is)
		if !was {
			res.New = append(res.New, is)
		}
	}
	for id := range m.active {
		if !seen[id] {
			delete(m.active, id)
		}
	}
	sort.SliceStable(res.Issues, func(i, j int) bool {
		a, b := res.Issues[i], res.Issues[j]
		if (a.Level == Error) != (b.Level == Error) {
			return a.Level == Error
		}
		return a.Since < b.Since
	})
	if len(res.Issues) > 3 {
		res.Issues = res.Issues[:3]
	}
	return res
}

// heat runs the three heat rules on one heater. All are errors: the person should go and look.
func (m *Monitor) heat(h *heater, t bambu.Temp, phase string, heatMax time.Duration, now time.Time) []bambu.Issue {
	h.push(now, t.Now)
	if math.Abs(t.Target-h.target) > 2 {
		h.heatSince = time.Time{}
	}
	h.target = t.Target
	key := strings.ToLower(h.name)
	var out []bambu.Issue
	err := func(id, sub string) {
		out = append(out, bambu.Issue{ID: id, Level: Error, Word: "CHECK PRINTER", Title: checkNow, Sub: sub})
	}

	// 1. Hotter than the target by a lot, and not falling back, for a while.
	if t.Target > 0 && t.Now > t.Target+m.cfg.OverTarget && !h.falling(now, 30*time.Second, 1.5) {
		if h.overSince.IsZero() {
			h.overSince = now
		}
		if now.Sub(h.overSince) >= m.cfg.OverFor {
			err("over-"+key, fmt.Sprintf("%s %s is %s above target", h.name, deg(t.Now), degDelta(t.Now-t.Target)))
		}
	} else {
		h.overSince = time.Time{}
	}

	// 2. Hot with the heater off and not cooling down (a print that just ended is cooling: the temperature keeps falling).
	if t.Target < 1 && t.Now > m.cfg.HotWhenOff {
		if h.offSince.IsZero() || t.Now <= h.offBase-m.cfg.CoolingDegrees {
			h.offSince, h.offBase = now, t.Now
		}
		if now.Sub(h.offSince) >= m.cfg.HotWhenOffFor {
			err("hot-off-"+key, fmt.Sprintf("%s %s with the heater off", h.name, deg(t.Now)))
		}
	} else {
		h.offSince = time.Time{}
	}

	// 3. A target set and still not reached after far longer than any heater needs.
	if t.Target > 0 && t.Now < t.Target-5 && phase != "paused" {
		if h.heatSince.IsZero() {
			h.heatSince = now
		}
		if d := now.Sub(h.heatSince); d >= heatMax {
			err("slow-"+key, fmt.Sprintf("%s still at %s of %s after %d min", h.name, deg(t.Now), deg(t.Target), int(d.Minutes())))
		}
	} else {
		h.heatSince = time.Time{}
	}
	return out
}

// cooling: while printing, the nozzle sits far below a target it should hold and is not heating back up. A warning: the heater may have
// failed, but the printer has not said so.
func (m *Monitor) cooling(st bambu.State, now time.Time) []bambu.Issue {
	h := &m.nozzle
	t := st.Nozzle
	if st.Phase == "printing" && t.Target > 0 && t.Target-t.Now > m.cfg.UnderTarget && !h.rising(now, m.cfg.UnderFor, 2) {
		if h.underSince.IsZero() {
			h.underSince = now
		}
		if now.Sub(h.underSince) >= m.cfg.UnderFor {
			return []bambu.Issue{{ID: "cooling-nozzle", Level: Warning, Word: "CHECK PRINT", Title: "Nozzle is cooling", Sub: "Heater may have failed"}}
		}
		return nil
	}
	h.underSince = time.Time{}
	return nil
}

// rising says whether the heater has gained at least by within the last window.
func (h *heater) rising(now time.Time, window time.Duration, by float64) bool {
	if len(h.samples) == 0 {
		return false
	}
	for _, s := range h.samples {
		if now.Sub(s.at) <= window {
			return h.samples[len(h.samples)-1].temp-s.temp >= by
		}
	}
	return false
}

// stuck: a running print whose layer and percent have not moved for too long.
func (m *Monitor) stuck(st bambu.State, now time.Time) []bambu.Issue {
	s := &m.stall
	if st.PrintID != s.printID || st.Layer != s.layer || st.Percent != s.percent || s.moved.IsZero() {
		*s = stallState{printID: st.PrintID, layer: st.Layer, percent: st.Percent, moved: now}
		return nil
	}
	limit := time.Duration(0)
	switch {
	case st.Phase == "printing" && st.Layer <= 1:
		limit = m.cfg.StallFirstLayer
	case st.Phase == "printing":
		limit = m.cfg.StallAfter
	case st.Phase == "paused" && st.Error != "":
		limit = m.cfg.StallPaused
	default:
		s.moved = now // not running: nothing to be stuck on, and the clock starts again when it runs
		return nil
	}
	if d := now.Sub(s.moved); d >= limit {
		return []bambu.Issue{{ID: "stall", Level: Warning, Word: "CHECK PRINT", Title: "Print looks stuck", Sub: fmt.Sprintf("No progress for %d min", int(d.Minutes()))}}
	}
	return nil
}

// ---- the printer's own fault codes ----

//go:embed hms_issues.json
var hmsRaw []byte

type hmsRule struct {
	Prefix string `json:"prefix"`
	Len    int    `json:"len"`  // 8 or 16 limits a prefix rule to codes of that length
	Text   string `json:"text"` // a rule with no prefix: matches the printer's own sentence for the code
	re     *regexp.Regexp
	Kind   string `json:"kind"`
	Level  string `json:"level"`
	Word   string `json:"word"`
	Title  string `json:"title"`
	Sub    string `json:"sub"`
}

type hmsFile struct {
	Source  string    `json:"source"`
	Link    string    `json:"link"`
	Unknown hmsRule   `json:"unknown"`
	Rules   []hmsRule `json:"rules"`
}

var hmsData = func() hmsFile {
	var f hmsFile
	if err := json.Unmarshal(hmsRaw, &f); err != nil {
		panic("safety: hms_issues.json: " + err.Error())
	}
	for i := range f.Rules {
		if f.Rules[i].Text != "" {
			f.Rules[i].re = regexp.MustCompile("(?i)" + f.Rules[i].Text)
		}
	}
	return f
}()

// Rules returns the fault code rules, so a test can check every line.
func Rules() []hmsRule { return hmsData.Rules }

func clean(code string) string { return strings.ToUpper(strings.ReplaceAll(code, " ", "")) }

// severity is the 16 digit code's own seriousness: 1 fatal, 2 serious, 3 common, 4 note. Codes of 8 digits have none (0).
func severity(c string) int {
	if len(c) == 16 && c[8:11] == "000" {
		return int(c[11] - '0')
	}
	return 0
}

func underscored(c string) string {
	var b strings.Builder
	for i := 0; i < len(c); i += 4 {
		if i > 0 {
			b.WriteByte('_')
		}
		j := i + 4
		if j > len(c) {
			j = len(c)
		}
		b.WriteString(c[i:j])
	}
	return b.String()
}

func spaced(c string) string { return strings.ReplaceAll(underscored(c), "_", " ") }

func lookup(c string) (hmsRule, bool) {
	best, ok := hmsRule{}, false
	for _, r := range hmsData.Rules {
		if r.Prefix != "" && strings.HasPrefix(c, r.Prefix) && (r.Len == 0 || r.Len == len(c)) && (!ok || len(r.Prefix) > len(best.Prefix)) {
			best, ok = r, true
		}
	}
	if ok {
		return best, true
	}
	if text, found := hms.Lookup(c); found {
		for _, r := range hmsData.Rules {
			if r.re != nil && r.re.MatchString(text) {
				return r, true
			}
		}
	}
	return hmsRule{}, false
}

// hmsIssues turns the printer's reported codes into issue lines. A serious code with no rule still shows, as "Printer reported a problem".
func hmsIssues(st bambu.State) []bambu.Issue {
	var codes []string
	for _, a := range st.Alerts {
		codes = append(codes, clean(a.Code))
	}
	if st.Error != "" && st.ErrorCode != "" {
		codes = append(codes, clean(st.ErrorCode))
	}
	var out []bambu.Issue
	said := map[string]bool{}
	for _, c := range codes {
		if len(c) != 8 && len(c) != 16 {
			continue
		}
		r, ok := lookup(c)
		if ok && (severity(c) > 2 || r.Level == "ignore") {
			continue // a note, or something the screens already show, not a fault
		}
		if !ok {
			// an unknown 16 digit code must say it is serious; an unknown 8 digit error shows only while the printer is paused on it
			// (a print a person cancelled also leaves an error number behind, and that is not a problem)
			if sv := severity(c); len(c) == 16 && (sv == 0 || sv > 2) || len(c) == 8 && st.Phase != "paused" {
				continue
			}
			r = hmsData.Unknown
			if severity(c) == 1 {
				r.Level = Error
			}
		}
		if said[r.Title+"|"+r.Sub] {
			continue // the same fault reported as an error number and as an HMS entry
		}
		said[r.Title+"|"+r.Sub] = true
		is := bambu.Issue{ID: "hms-" + c, Level: r.Level, Word: r.Word, Title: r.Title, Sub: strings.ReplaceAll(r.Sub, "{code}", spaced(c)), Code: spaced(c),
			Link: strings.ReplaceAll(hmsData.Link, "{code}", underscored(c))}
		out = append(out, is)
	}
	return out
}
