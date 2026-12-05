package bambu

import "testing"

func TestDoorFromHomeFlag(t *testing.T) {
	st := NewStore("X1C")
	st.Apply([]byte(`{"print":{"home_flag":8388608}}`)) // bit 23
	if !st.Snapshot().Door {
		t.Fatal("door should be open")
	}
	st.Apply([]byte(`{"print":{"home_flag":0}}`))
	if st.Snapshot().Door {
		t.Fatal("door should be closed")
	}
	// A report without the field leaves the door as it was.
	st.Apply([]byte(`{"print":{"home_flag":8388608}}`))
	st.Apply([]byte(`{"print":{"mc_percent":3}}`))
	if !st.Snapshot().Door {
		t.Fatal("door state lost by an unrelated report")
	}
	for _, bad := range []string{`"x"`, `-5`, `1e30`, `null`, `[]`} {
		st.Apply([]byte(`{"print":{"home_flag":` + bad + `}}`)) // must not panic
	}
}

func TestFirmwareUpdateAvailable(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"sw_ver":"01.08.02.00","upgrade_state":{"new_version_state":1,"ota_new_version_number":"01.09.00.00"}}}`))
	if s := st.Snapshot(); s.FirmwareNew != "01.09.00.00" {
		t.Fatalf("%+v", s)
	}
	st.Apply([]byte(`{"print":{"upgrade_state":{"new_version_state":0,"ota_new_version_number":""}}}`))
	if st.Snapshot().FirmwareNew != "" {
		t.Fatal("update should be gone")
	}
	// The same version as the one installed is not an update.
	st.Apply([]byte(`{"print":{"upgrade_state":{"new_version_state":1,"ota_new_version_number":"01.08.02.00"}}}`))
	if st.Snapshot().FirmwareNew != "" {
		t.Fatal("same version offered")
	}
	for _, bad := range []string{`"x"`, `5`, `null`, `{"new_version_state":"1"}`, `{"ota_new_version_number":5}`} {
		st.Apply([]byte(`{"print":{"upgrade_state":` + bad + `}}`))
	}
}

func TestResetTraysForgetsEverySlot(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"0","ams":[{"id":"0","tray":[{"id":"0","tray_type":"PLA"},{"id":"1","tray_type":"PETG"}]}]}}}`))
	if len(st.Snapshot().Trays) != 2 {
		t.Fatal("setup")
	}
	st.ResetTrays()
	if n := len(st.Snapshot().Trays); n != 0 {
		t.Fatalf("%d trays left", n)
	}
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"0","ams":[{"id":"0","tray":[{"id":"2","tray_type":"PLA"}]}]}}}`))
	if n := len(st.Snapshot().Trays); n != 1 {
		t.Fatalf("%d trays after a new report", n)
	}
}
