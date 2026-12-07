package demo

import (
	"encoding/json"
	"fmt"
	"net/http"
	"sort"
)

// A scenario puts the fake printer into one known state, so every screen can be
// looked at and tested without a real printer. Pick one with
//
//	curl -X POST 'http://localhost:8080/demo/scenario?name=runout'
//
// while paddy runs with --demo, or with Sim.Set in a Go test. Scenarios never
// start a print by themselves: a running one only counts up and finishes.
type scenario struct {
	About string
	set   func(s *Sim)
}

var scenarios = map[string]scenario{
	"idle": {"Nothing printing, everything cool.", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 26, 0, 25, 0
	}},
	"preparing": {"Heating the plate and the nozzle before the first layer.", func(s *Sim) {
		s.state, s.percent, s.job = "PREPARE", 0, "Benchy"
		s.nozzle, s.nTarget, s.bed, s.bTarget = 90, 215, 45, 60
	}},
	"warming": {"A print is starting: the plate is at 64 of 75 degrees and the nozzle is heating after it (the home screen's warming state).", func(s *Sim) {
		s.state, s.percent, s.job = "PREPARE", 0, "Benchy"
		s.nozzle, s.nTarget, s.bed, s.bTarget = 120, 215, 64, 75
	}},
	"ready-hot": {"Idle, nothing heating, and the plate is still hot (62 degrees) after a print (the home screen's ready state with a warning).", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 30, 0, 62, 0
	}},
	"finished-cool": {"A print just finished and the plate is cool (31 degrees): the home screen asks to remove the part.", func(s *Sim) {
		s.state, s.percent, s.job = "FINISH", 100, "Phone stand"
		s.nozzle, s.nTarget, s.bed, s.bTarget = 30, 0, 31, 0
	}},
	"finished-hot": {"A print just finished and the plate is hot (62 degrees): the home screen warns and does not ask to remove the part.", func(s *Sim) {
		s.state, s.percent, s.job = "FINISH", 100, "Phone stand"
		s.nozzle, s.nTarget, s.bed, s.bTarget = 95, 0, 62, 0
	}},
	"heating-bed": {"Idle, and the plate is heating toward 60 degrees. It reaches the target in about half a minute.", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 26, 0, 30, 60
	}},
	"heating-both": {"Idle, and both the plate and the nozzle are heating.", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 60, 215, 30, 60
	}},
	"heated": {"Idle, with the plate just under its target (58 of 60): it turns ready in a second or two.", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 26, 0, 50, 60
	}},
	"hot-bed": {"Idle, nothing heating, and the plate is still hot (58 degrees, cooling).", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 26, 0, 58, 0
	}},
	"hot-both": {"Idle, nothing heating, and both the plate and the nozzle are hot.", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 120, 0, 58, 0
	}},
	"printing": {"A print at 37 percent.", func(s *Sim) {}},
	"printing-abs": {"A print at 37 percent in ABS (nozzle 260 C, bed 100 C): the home screen adds the ventilation tip.", func(s *Sim) {
		s.state, s.percent, s.job = "RUNNING", 37, "Gear box"
		s.nozzle, s.nTarget, s.bed, s.bTarget = 260, 260, 100, 100
		s.trays = []Tray{{0, 0, "ABS", "202020", 70}, {0, 1, "PETG", "E8E8E8", 41}, {0, 2, "PLA", "E24B4B", 55}, {0, 3, "TPU", "2EBF6B", 95}}
	}},
	"warm-plate": {"Idle, nothing heating, and the plate is cooling from 70 degrees: it passes the warm band (40 to 45 degrees) about 8 seconds in, where the home screen asks you to wait.", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 30, 0, 70, 0
	}},
	"ai-watching":    {"A print at 37 percent; AI Watch is on and the last look was fine.", func(s *Sim) {}},
	"ai-warning":     {"A print at 37 percent; AI Watch saw a possible problem (70 percent sure).", func(s *Sim) {}},
	"ai-error":       {"A print at 37 percent; AI Watch saw the print failing twice in a row.", func(s *Sim) {}},
	"ai-down":        {"A print at 37 percent; AI Watch is on but its AI is not answering.", func(s *Sim) {}},
	"safety-heat":    {"A print at 37 percent; the heat watchdog says the nozzle is 65 degrees above its target (a made-up reading).", func(s *Sim) {}},
	"safety-warning": {"A print at 37 percent; the mechanical watchdog says the print looks stuck (a made-up reading).", func(s *Sim) {}},
	"paused": {"Paused by a person, no error.", func(s *Sim) {
		s.state, s.percent = "PAUSE", 52
	}},
	"finished": {"A print just finished and the plate is still warm.", func(s *Sim) {
		s.state, s.percent, s.job = "FINISH", 100, "Phone stand"
		s.nozzle, s.nTarget, s.bed, s.bTarget = 120, 0, 58, 0
	}},
	"failed": {"A print failed with a clogged nozzle.", func(s *Sim) {
		s.state, s.percent, s.job, s.printErr = "FAILED", 63, "Gear train", 0x03004006
		s.nTarget, s.bTarget = 0, 0
	}},
	"unknown-error": {"A failure whose code is not in the built-in list.", func(s *Sim) {
		s.state, s.percent, s.job, s.printErr = "FAILED", 20, "Gear train", 0x12345678
		s.hms = [][2]uint32{{0x0F00_0100, 0x0002_0009}}
		s.nTarget, s.bTarget = 0, 0
	}},
	"long-error": {"Paused with a very long printer message.", func(s *Sim) {
		s.state, s.percent, s.job, s.printErr = "PAUSE", 71, "Bracket", 0x0300800F
		s.hms = [][2]uint32{{0x0300_9400, 0x0003_0001}, {0x0500_0400, 0x0003_0008}}
	}},
	"runout": {"Filament ran out in the active slot.", func(s *Sim) {
		s.state, s.percent, s.printErr = "PAUSE", 44, 0x07008011
		s.hms = [][2]uint32{{0x0700_2000, 0x0002_0001}}
		s.trays = []Tray{{0, 0, "PLA", "1F74FF", 0}, {0, 1, "PETG", "E8E8E8", 41}, {0, 2, "PLA", "E24B4B", 55}, {0, 3, "", "", -1}}
	}},
	"lowfilament": {"Printing, and the active spool is almost empty.", func(s *Sim) {
		s.state, s.percent = "RUNNING", 61
		s.trays = []Tray{{0, 0, "PLA", "1F74FF", 8}, {0, 1, "PETG", "E8E8E8", 41}, {0, 2, "PLA", "E24B4B", 55}, {0, 3, "TPU", "2EBF6B", 95}}
	}},
	"ams-many": {"Two AMS units, eight slots, one empty and one unknown.", func(s *Sim) {
		s.state, s.percent, s.active = "RUNNING", 25, 5
		s.trays = []Tray{
			{0, 0, "PLA", "1F74FF", 78}, {0, 1, "PETG", "E8E8E8", 41}, {0, 2, "PLA", "E24B4B", 90}, {0, 3, "TPU", "2EBF6B", 95},
			{1, 0, "ABS", "202020", 66}, {1, 1, "PLA", "F5C542", 33}, {1, 2, "", "", -1}, {1, 3, "PLA-CF", "7A5C3B", -1},
		}
	}},
	"short-spool": {"Printing a big file; the active spool has less filament than the print needs.", func(s *Sim) {
		s.state, s.percent, s.job = "RUNNING", 8, "Big vase (needs 900 g)"
		s.trays = []Tray{{0, 0, "PLA", "E8E8E8", 60}, {0, 1, "PETG", "E8E8E8", 41}, {0, 2, "PLA", "E24B4B", 55}, {0, 3, "TPU", "2EBF6B", 95}}
	}},
	"external-spool": {"Printing from the spool holder: the printer does not say what is on it.", func(s *Sim) {
		s.state, s.percent = "RUNNING", 33
		s.active = -1
	}},
	"no-ams": {"A printer with no AMS: no slots at all.", func(s *Sim) {
		s.state, s.percent = "RUNNING", 40
		s.trays = []Tray{}
		s.active = -1
	}},
	"door-open": {"The door was opened during a print (X1 and H2 models).", func(s *Sim) {
		s.state, s.percent, s.printErr, s.door = "PAUSE", 30, 0x0300800F, true
		s.hms = [][2]uint32{{0x0500_0400, 0x0003_0008}}
	}},
	"plate-clear": {"A print is about to finish with files in the queue: Paddy then asks whether the plate is clear.", func(s *Sim) {
		s.state, s.percent, s.job = "RUNNING", 97, "Phone stand"
	}},
	"queue-running": {"A print that came from the queue, with more waiting.", func(s *Sim) {
		s.state, s.percent, s.job = "RUNNING", 12, "Calibration cube"
	}},
	"firmware-update": {"Idle, and a newer printer firmware is available.", func(s *Sim) {
		s.state, s.percent, s.job = "IDLE", 0, ""
		s.nozzle, s.nTarget, s.bed, s.bTarget = 26, 0, 25, 0
		s.fwNew = "01.09.00.00"
	}},
	"offline": {"The printer does not answer on the network.", func(s *Sim) {
		s.state, s.percent = "IDLE", 0
	}},
	"offline-code": {"The printer refuses the access code.", func(s *Sim) {
		s.state, s.percent = "IDLE", 0
	}},
}

// Names lists the scenarios, sorted.
func Names() []string {
	var n []string
	for k := range scenarios {
		n = append(n, k)
	}
	sort.Strings(n)
	return n
}

// Set puts the fake printer into a scenario and tells everyone listening.
func (s *Sim) Set(name string) error {
	sc, ok := scenarios[name]
	if !ok {
		return fmt.Errorf("no scenario %q. Try one of: %v", name, Names())
	}
	s.mu.Lock()
	// Start from a clean, ordinary printing state, then let the scenario change it.
	s.state, s.percent, s.job = "RUNNING", 37, "Benchy"
	s.nozzle, s.nTarget, s.bed, s.bTarget = 220, 220, 60, 60
	s.printErr, s.hms, s.trays, s.active, s.door, s.fwNew = 0, nil, nil, 0, false, ""
	s.skipped, s.idle, s.hold = nil, 0, true
	if s.Reset != nil {
		s.Reset()
	}
	sc.set(s)
	on, problem := true, ""
	switch name {
	case "offline":
		on, problem = false, "network"
	case "offline-code":
		on, problem = false, "code"
	}
	s.offline = !on
	if s.Online != nil {
		s.Online(on, problem)
	}
	s.report()
	hook := s.OnScenario
	s.mu.Unlock()
	if hook != nil {
		hook(name)
	}
	return nil
}

// Handler adds /demo/scenario to a server. It is only mounted in demo mode.
//
//	GET  /demo/scenario            lists the scenarios
//	POST /demo/scenario?name=X     switches to scenario X
func Handler(s *Sim, next http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path != "/demo/scenario" {
			next.ServeHTTP(w, r)
			return
		}
		w.Header().Set("Content-Type", "application/json")
		if r.Method == http.MethodPost {
			if err := s.Set(r.URL.Query().Get("name")); err != nil {
				http.Error(w, err.Error(), 400)
				return
			}
		}
		out := map[string]string{}
		for k, v := range scenarios {
			out[k] = v.About
		}
		json.NewEncoder(w).Encode(out)
	})
}
