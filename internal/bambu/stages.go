package bambu

// stageWords says the printer's step number (stg_cur) in a few plain words, at most 24 characters each. The numbers come from the community
// tables of the printer's MQTT report (the ha-bambulab project's stage list, which follows Bambu Studio's stage enum) and were checked against
// Bambu Studio's wording. A number not listed here is shown as "Working", never guessed. 0 (printing) and -1 (none) say nothing to show.
var stageWords = map[int]string{
	1:  "Leveling the bed",
	2:  "Heating the bed",
	3:  "Checking the rods",
	4:  "Changing filament",
	5:  "Paused (M400)",
	6:  "Out of filament",
	7:  "Heating the nozzle",
	8:  "Calibrating extrusion",
	9:  "Scanning the bed",
	10: "Checking first layer",
	11: "Identifying the plate",
	12: "Calibrating the lidar",
	13: "Homing the toolhead",
	14: "Cleaning the nozzle",
	15: "Checking nozzle heat",
	16: "Paused by you",
	17: "Front cover is open",
	18: "Calibrating the lidar",
	19: "Calibrating flow",
	20: "Nozzle heat problem",
	21: "Bed heat problem",
	22: "Unloading filament",
	23: "Paused, step skipped",
	24: "Loading filament",
	25: "Calibrating motors",
	26: "AMS lost",
	27: "Heat break fan is slow",
	28: "Chamber heat problem",
	29: "Cooling the chamber",
	30: "Paused by the file",
	31: "Motor noise test",
	32: "Nozzle covered",
	33: "Cutter problem",
	34: "First layer problem",
	35: "Nozzle may be clogged",
}

// StageWord is the plain words for a step number: "" for printing (0) or none (-1), "Working" for a number nobody has named.
func StageWord(n int) string {
	if n <= 0 {
		return ""
	}
	if w, ok := stageWords[n]; ok {
		return w
	}
	return "Working"
}
