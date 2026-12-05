// Package demo is a fake printer so you can try Paddy with no hardware.
// It produces the same kind of reports a real printer does, so the real
// parser and the real UI are what you are looking at.
package demo

import (
	"encoding/json"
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
}

func New(apply func([]byte)) *Sim {
	return &Sim{state: "RUNNING", percent: 37, job: "Benchy", nozzle: 220, nTarget: 220, bed: 60, bTarget: 60, light: true, speed: 2, part: 100, apply: apply}
}

// Send understands the same JSON commands the real printer does.
func (s *Sim) Send(b []byte) error {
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
			s.state, s.percent, s.skipped = "RUNNING", 0, nil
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
			s.state = "RUNNING"
		case "stop":
			s.state = "FAILED"
			s.percent = 0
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
	r := map[string]any{"print": map[string]any{
		"gcode_state": s.state, "mc_percent": s.percent, "layer_num": s.percent * 2, "total_layer_num": 200,
		"mc_remaining_time": (100 - s.percent) * 2, "subtask_name": s.job + ".3mf", "gcode_file": "Metadata/plate_1.gcode", "s_obj": s.skipped,
		"nozzle_temper": s.nozzle, "nozzle_target_temper": s.nTarget, "bed_temper": s.bed, "bed_target_temper": s.bTarget,
		"cooling_fan_speed": fmt.Sprint(s.part * 15 / 100), "big_fan1_speed": "6", "big_fan2_speed": "9",
		"spd_lvl": s.speed, "lights_report": []map[string]string{{"node": "chamber_light", "mode": map[bool]string{true: "on", false: "off"}[s.light]}},
		"ams": map[string]any{"tray_now": "0", "ams": []any{map[string]any{"id": "0", "tray": []any{
			map[string]any{"id": "0", "tray_type": "PLA", "tray_color": "1F74FFFF", "remain": 78},
			map[string]any{"id": "1", "tray_type": "PETG", "tray_color": "E8E8E8FF", "remain": 41},
			map[string]any{"id": "2", "tray_type": "PLA", "tray_color": "E24B4BFF", "remain": 12},
			map[string]any{"id": "3", "tray_type": "TPU", "tray_color": "2EBF6BFF", "remain": 95},
		}}}},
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
				s.state = "FINISH"
				if s.idle++; s.idle > 20 { // start over so the demo never sits finished
					s.state, s.percent, s.idle = "RUNNING", 3, 0
				}
			}
			s.nozzle += (s.nTarget - s.nozzle) * 0.3
			s.bed += (s.bTarget - s.bed) * 0.1
			s.report()
			s.mu.Unlock()
		}
	}
}
