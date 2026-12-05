package bambu

import "testing"

// Reports from the printer change between firmware versions and can be damaged on the way. Whatever arrives, the
// state must stay usable and nothing may panic.
func TestOddReportsNeverPanic(t *testing.T) {
	reports := []string{
		``, `null`, `[]`, `5`, `"x"`, `{}`, `{"print":null}`, `{"print":[]}`, `{"print":"x"}`, `{"print":{}}`,
		`{"print":{"gcode_state":5,"mc_percent":"abc","layer_num":null,"total_layer_num":[],"mc_remaining_time":{}}}`,
		`{"print":{"mc_percent":1e999,"layer_num":-1e999,"nozzle_temper":"NaN","bed_temper":4294967296}}`,
		`{"print":{"nozzle_temp_packed":1e30,"bed_temp_packed":-5}}`,
		`{"print":{"print_error":-1,"hms":[{"attr":-1,"code":"x"},null,5,{"attr":4294967296}]}}`,
		`{"print":{"hms":"x"}}`,
		`{"print":{"s_obj":[1,"a",null,1e99]}}`,
		`{"print":{"gcode_file":"plate_99999999999999999999.gcode"}}`,
		`{"print":{"lights_report":[null,5,{"node":5}]}}`,
		`{"print":{"cooling_fan_speed":"x","big_fan1_speed":-5,"big_fan2_speed":1e99,"spd_lvl":"9"}}`,
		`{"print":{"ams":null}}`, `{"print":{"ams":"x"}}`, `{"print":{"ams":{"ams":"x"}}}`,
		`{"print":{"ams":{"tray_now":"zz","ams":[{"id":"q","tray":[{"id":"-1","remain":"x"},{"id":"99999","tray_color":"zz"},{"id":"7","tray_color":"#"}]}]}}}`,
		`{"print":{"ams":{"ams":[{"id":"-5","tray":[{"id":"3","remain":1e99}]}]}}}`,
		`{"print":{"home_flag":"x","upgrade_state":[1,2]}}`,
		`{"print":{"wifi_signal":5,"sw_ver":[]}}`,
		`{"print":{"gcode_state":"RUNNING"},"print":{"gcode_state":"PAUSE"}}`,
		"{\"print\":{\"subtask_name\":\"" + string(make([]byte, 5000)) + "\"}}",
	}
	st := NewStore("P1S")
	st.SetOnline(true)
	for _, r := range reports {
		func() {
			defer func() {
				if p := recover(); p != nil {
					t.Errorf("panic on %.80q: %v", r, p)
				}
			}()
			st.Apply([]byte(r))
			s := st.Snapshot()
			if s.Phase == "" {
				t.Errorf("empty phase after %.60q", r)
			}
		}()
	}
}

func FuzzApply(f *testing.F) {
	f.Add(`{"print":{"gcode_state":"RUNNING","mc_percent":42,"ams":{"tray_now":"1","ams":[{"id":"0","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF","remain":80}]}]},"hms":[{"attr":1,"code":2}]}}`)
	f.Add(`{"print":{"home_flag":8388608,"upgrade_state":{"new_version_state":1,"ota_new_version_number":"1.2"}}}`)
	f.Add(`not json`)
	f.Fuzz(func(t *testing.T, s string) {
		st := NewStore("X1C")
		st.SetOnline(true)
		st.Apply([]byte(s))
		if st.Snapshot().Phase == "" {
			t.Fatal("empty phase")
		}
	})
}
