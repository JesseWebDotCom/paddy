// Package demo is a fake printer so you can try Paddy with no hardware.
// It produces the same kind of reports a real printer does, so the real
// parser and the real UI are what you are looking at.
package demo

import (
	"encoding/json"
	"errors"
	"fmt"
	"sync"
	"time"
)

type Sim struct {
	mu      sync.Mutex
	state   string
	percent int
	nozzle  float64
	nTarget float64
	bed     float64
	bTarget float64
	idle    int
	job     string
	skipped []int
	light   bool
	speed   int
	part    int
	apply   func([]byte)

	// What a scenario can change (see scenario.go).
	hold     bool // a scenario is on: do not restart a finished print by itself
	printErr int  // print_error number, 0 for none
	hms      [][2]uint32
	trays    []Tray // nil means the default four slots
	active   int    // active tray (unit*4+slot), -1 for none
	door     bool   // the door is open
	fwNew    string // a newer firmware version, "" for none
	offline  bool   // the fake printer is unplugged: no reports, commands fail

	// Online tells the caller when the fake printer goes offline or comes back. problem is
	// "network" or "code" while offline.
	Online func(on bool, problem string)
	// Reset runs before a scenario changes the filament slots, so slots from a bigger
	// scenario do not linger.
	Reset func()
	// Scenario runs after a scenario is chosen (the caller can fill the queue, for example).
	OnScenario func(name string)
}

// Tray is one filament slot in the fake AMS. Remain is a percent, -1 when unknown.
type Tray struct {
	Unit, Slot  int
	Type, Color string
	Remain      int
}

func New(apply func([]byte)) *Sim {
	return &Sim{state: "RUNNING", percent: 37, job: "Benchy", nozzle: 220, nTarget: 220, bed: 60, bTarget: 60, light: true, speed: 2, part: 100, apply: apply, active: 0}
}

var defaultTrays = []Tray{
	{0, 0, "PLA", "1F74FF", 78},
	{0, 1, "PETG", "E8E8E8", 41},
	{0, 2, "PLA", "E24B4B", 12},
	{0, 3, "TPU", "2EBF6B", 95},
}

// Send understands the same JSON commands the real printer does.
func (s *Sim) Send(b []byte) error {
	s.mu.Lock()
	off := s.offline
	s.mu.Unlock()
	if off {
		return errors.New("the demo printer is offline")
	}
	var m map[string]map[string]any
	if json.Unmarshal(b, &m) != nil {
		return nil
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	if c, ok := m["print"]; ok {
		switch c["command"] {
		case "project_file":
			// Starting a print: the demo just begins a new simulated one.
			if n, ok := c["subtask_name"].(string); ok && n != "" {
				s.job = n
			}
			s.state, s.percent, s.skipped, s.printErr, s.hms, s.hold = "RUNNING", 0, nil, 0, nil, true
			s.nTarget, s.bTarget = 215, 60
		case "skip_objects":
			s.skipped = nil
			if l, ok := c["obj_list"].([]any); ok {
				for _, v := range l {
					if f, ok := v.(float64); ok {
						s.skipped = append(s.skipped, int(f))
					}
				}
			}
		case "pause":
			s.state = "PAUSE"
		case "resume":
			s.state, s.printErr, s.hms, s.door = "RUNNING", 0, nil, false
		case "stop":
			s.state, s.percent, s.printErr = "FAILED", 0, 0x0300400C // "The task was canceled."
		case "print_speed":
			fmt.Sscanf(fmt.Sprint(c["param"]), "%d", &s.speed)
		case "gcode_line":
			var n, v int
			p := fmt.Sprint(c["param"])
			if k, _ := fmt.Sscanf(p, "M104 S%d", &v); k == 1 {
				s.nTarget = float64(v)
			} else if k, _ := fmt.Sscanf(p, "M140 S%d", &v); k == 1 {
				s.bTarget = float64(v)
			} else if k, _ := fmt.Sscanf(p, "M106 P%d S%d", &n, &v); k == 2 && n == 1 {
				s.part = (v*100/255 + 5) / 10 * 10
			}
		}
	}
	if c, ok := m["system"]; ok && c["command"] == "ledctrl" {
		s.light = c["led_mode"] == "on"
	}
	s.report()
	return nil
}

func (s *Sim) report() {
	if s.offline {
		return
	}
	trays := s.trays
	if trays == nil {
		trays = defaultTrays
	}
	units := map[int][]any{}
	maxUnit := -1
	for _, t := range trays {
		m := map[string]any{"id": fmt.Sprint(t.Slot)}
		if t.Type != "" {
			m["tray_type"], m["tray_color"], m["remain"] = t.Type, t.Color+"FF", t.Remain
		}
		units[t.Unit] = append(units[t.Unit], m)
		if t.Unit > maxUnit {
			maxUnit = t.Unit
		}
	}
	var ams []any
	for u := 0; u <= maxUnit; u++ {
		if tr, ok := units[u]; ok {
			ams = append(ams, map[string]any{"id": fmt.Sprint(u), "humidity": "4", "tray": tr})
		}
	}
	now := fmt.Sprint(s.active)
	if s.active < 0 {
		now = "255"
	}
	homeFlag := 0x00000000
	if s.door {
		homeFlag |= 1 << 23
	}
	upgrade := map[string]any{"new_version_state": 0, "ota_new_version_number": "", "status": "IDLE"}
	if s.fwNew != "" {
		upgrade["new_version_state"], upgrade["ota_new_version_number"] = 1, s.fwNew
	}
	var hms []map[string]uint32
	for _, h := range s.hms {
		hms = append(hms, map[string]uint32{"attr": h[0], "code": h[1]})
	}
	if hms == nil {
		hms = []map[string]uint32{}
	}
	left := (100 - s.percent) * 2
	if s.state != "RUNNING" && s.state != "PAUSE" && s.state != "PREPARE" {
		left = 0
	}
	r := map[string]any{"print": map[string]any{
		"gcode_state": s.state, "mc_percent": s.percent, "layer_num": s.percent * 2, "total_layer_num": 200,
		"mc_remaining_time": left, "subtask_name": s.job + ".3mf", "gcode_file": "Metadata/plate_1.gcode", "s_obj": s.skipped,
		"nozzle_temper": s.nozzle, "nozzle_target_temper": s.nTarget, "bed_temper": s.bed, "bed_target_temper": s.bTarget,
		"chamber_temper":    31,
		"cooling_fan_speed": fmt.Sprint(s.part * 15 / 100), "big_fan1_speed": "6", "big_fan2_speed": "9",
		"spd_lvl": s.speed, "lights_report": []map[string]string{{"node": "chamber_light", "mode": map[bool]string{true: "on", false: "off"}[s.light]}},
		"print_error": s.printErr, "hms": hms, "home_flag": homeFlag, "upgrade_state": upgrade,
		"sw_ver": "01.08.02.00", "wifi_signal": "-52dBm", "nozzle_diameter": "0.4",
		"ams":     map[string]any{"tray_now": now, "ams": ams},
		"vt_tray": map[string]any{"tray_type": "", "tray_color": "00000000", "remain": -1},
	}}
	b, _ := json.Marshal(r)
	s.apply(b)
}

// Run advances the fake print once a second until stop is closed.
func (s *Sim) Run(stop <-chan struct{}) {
	t := time.NewTicker(time.Second)
	defer t.Stop()
	s.mu.Lock()
	s.report()
	s.mu.Unlock()
	for {
		select {
		case <-stop:
			return
		case <-t.C:
			s.mu.Lock()
			if s.state == "RUNNING" && s.percent < 100 {
				s.percent++
			}
			if s.percent >= 100 {
				if s.state == "RUNNING" {
					s.nTarget, s.bTarget = 0, 0 // a finished print lets the heaters go
				}
				s.state = "FINISH"
				if s.idle++; s.idle > 20 && !s.hold { // start over so the demo never sits finished
					s.state, s.percent, s.idle = "RUNNING", 3, 0
					s.nTarget, s.bTarget = 220, 60
				}
			}
			s.nozzle += (heatGoal(s.nTarget) - s.nozzle) * 0.3
			s.bed += (heatGoal(s.bTarget) - s.bed) * 0.1
			s.report()
			s.mu.Unlock()
		}
	}
}

// heatGoal is where a heater settles: its target, or the room when it is off.
func heatGoal(target float64) float64 {
	if target <= 0 {
		return 25
	}
	return target
}
