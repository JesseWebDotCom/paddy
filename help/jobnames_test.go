package help

import "testing"

func TestPlainJobNames(t *testing.T) {
	for in, want := range map[string]string{
		"auto_cali_for_user_param": "Printer calibration", "bed_leveling_test.gcode": "Bed leveling", "Flow_Calibration_Pass1.gcode.3mf": "Flow calibration",
		"nozzle-clean": "Nozzle cleaning", "vibration_compensation": "Vibration calibration",
	} {
		got, ok := PlainJobName(in)
		if !ok || got != want {
			t.Errorf("%q: got %q %v, want %q", in, got, ok, want)
		}
	}
	if _, ok := PlainJobName("california_map"); ok {
		t.Error("california_map is a model, not a calibration")
	}
	if !LooksInternal("purge_line_new_test") || LooksInternal("desk_organizer") || LooksInternal("auto_cali_for_user_param") || LooksInternal("Benchy hull") {
		t.Error("LooksInternal is wrong")
	}
}
