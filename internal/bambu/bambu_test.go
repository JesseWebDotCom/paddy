package bambu

import (
	"encoding/json"
	"github.com/JesseWebDotCom/paddy/internal/hms"
	"os"
	"strings"
	"testing"
	"time"
)

func TestPartialReportsMerge(t *testing.T) {
	st := NewStore("P1S")
	st.SetOnline(true)
	st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","mc_percent":42,"layer_num":10,"total_layer_num":100,"mc_remaining_time":75,"subtask_name":"Benchy.3mf"}}`))
	st.Apply([]byte(`{"print":{"nozzle_temper":219.6,"nozzle_target_temper":220,"bed_temper":60,"bed_target_temper":60}}`))
	s := st.Snapshot()
	if s.Phase != "printing" || s.Percent != 42 || s.Layers != 100 || s.Minutes != 75 || s.Job != "Benchy" {
		t.Fatalf("bad merge: %+v", s)
	}
	if s.Nozzle.Now != 219.6 || s.Nozzle.Target != 220 || s.Bed.Target != 60 {
		t.Fatalf("bad temps: %+v", s)
	}
}

func TestPackedTemperatures(t *testing.T) {
	now, target := unpack(float64(220<<16 | 215))
	if now != 215 || target != 220 {
		t.Fatalf("got %v %v", now, target)
	}
	if n, tg := unpack(37.5); n != 37.5 || tg != -1 {
		t.Fatalf("legacy float: %v %v", n, tg)
	}
}

func TestFansSpeedLight(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"cooling_fan_speed":"15","big_fan1_speed":"0","big_fan2_speed":"8","spd_lvl":3,"lights_report":[{"node":"chamber_light","mode":"on"}]}}`))
	s := st.Snapshot()
	if s.Part != 100 || s.Aux != 0 || s.Exhaust != 53 || s.Speed != 3 || !s.Light {
		t.Fatalf("%+v", s)
	}
}

func TestAMSAndActiveTray(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"1","ams":[{"id":"0","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF","remain":80},{"id":"1","tray_type":"PETG","tray_color":"00ff00ff","remain":-1}]}]}}}`))
	s := st.Snapshot()
	if len(s.Trays) != 2 || s.Trays[0].Color != "#ff0000" || !s.Trays[1].Active || s.Trays[1].Remain != -1 {
		t.Fatalf("%+v", s.Trays)
	}
}

func TestAMSHumidityAndExternalSpool(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"0","ams":[{"id":"0","humidity":"4","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF","remain":80}]}]},"vt_tray":{"tray_type":"PETG","tray_color":"00AAFFFF","remain":-1}}}`))
	s := st.Snapshot()
	if s.Trays[0].Humidity != 4 || s.Ext == nil || s.Ext.Type != "PETG" || s.Ext.Color != "#00aaff" || s.Ext.Remain != -1 {
		t.Fatalf("%+v %+v", s.Trays, s.Ext)
	}
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"0","ams":[{"id":"0","humidity":"9","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF","remain":80}]}]}}}`))
	if st.Snapshot().Trays[0].Humidity != 0 {
		t.Fatal("a humidity outside 1 to 5 must read as unknown")
	}
}

func TestOfflineAndErrors(t *testing.T) {
	st := NewStore("P1S")
	st.SetOnline(true)
	st.Apply([]byte(`{"print":{"gcode_state":"PAUSE","print_error":50348044}}`))
	if s := st.Snapshot(); s.Phase != "paused" || s.Error == "" || s.ErrorCode != "0300 400C" || s.Error != "The task was canceled." {
		t.Fatalf("%+v", s)
	}
	st.SetOnline(false)
	if st.Snapshot().Phase != "offline" {
		t.Fatal("should be offline")
	}
	if st.Apply([]byte(`{"info":{}}`)) {
		t.Fatal("non-status report accepted")
	}
}

func TestCommandsAreValidJSON(t *testing.T) {
	heat, err := Heat("nozzle", 220)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := Heat("nozzle", 900); err == nil {
		t.Fatal("unsafe temperature accepted")
	}
	for _, b := range [][]byte{PushAll(), Pause(), Resume(), Stop(), Speed(4), Light(true), Fan(1, 47), heat} {
		var m map[string]map[string]any
		if err := json.Unmarshal(b, &m); err != nil || len(m) != 1 {
			t.Fatalf("bad command %s", b)
		}
	}
	if string(Fan(1, 47)) != `{"print":{"command":"gcode_line","param":"M106 P1 S127\n","sequence_id":"0"}}` {
		t.Fatalf("fan: %s", Fan(1, 47))
	}
}

func TestOfflineKeepsLastSeenAndReason(t *testing.T) {
	st := NewStore("P1S")
	st.SetOnline(true)
	st.Apply([]byte(`{"print":{"mc_percent":5}}`))
	seen := st.Snapshot().LastSeen
	if seen == 0 {
		t.Fatal("lastSeen not set by a report")
	}
	st.SetOnline(false)
	st.SetProblem("code")
	s := st.Snapshot()
	if s.Phase != "offline" || s.Problem != "code" || s.LastSeen != seen {
		t.Fatalf("%+v", s)
	}
	st.SetOnline(true)
	if st.Snapshot().Problem != "" {
		t.Fatal("problem should clear when back online")
	}
}

func TestNameDefaultsToModel(t *testing.T) {
	st := NewStore("P1S")
	if st.Snapshot().Name != "P1S" {
		t.Fatal("default name")
	}
	st.SetName("  ")
	st.SetName("Garage printer")
	if st.Snapshot().Name != "Garage printer" {
		t.Fatal("custom name")
	}
}

func TestCapsFollowModel(t *testing.T) {
	st := NewStore("P1S")
	st.SetModel(Models["P1S"])
	if c := st.Snapshot().Caps; c.Chamber || c.Lights != 1 || !c.Tested {
		t.Fatalf("P1S caps: %+v", c)
	}
	st.SetModel(Models["X1C"])
	if c := st.Snapshot().Caps; !c.Chamber || !c.Door {
		t.Fatalf("X1C caps: %+v", c)
	}
}

func TestMoveAndExtrudeLimits(t *testing.T) {
	if b, err := Move("X", 10); err != nil || string(b) != `{"print":{"command":"gcode_line","param":"G91\nG1 X10 F3000\nG90\n","sequence_id":"0"}}` {
		t.Fatalf("move: %s %v", b, err)
	}
	for _, c := range []struct {
		axis string
		mm   int
	}{{"Z", 51}, {"X", 101}, {"Y", 0}, {"Q", 5}, {"Z", -51}} {
		if _, err := Move(c.axis, c.mm); err == nil {
			t.Fatalf("accepted %s %d", c.axis, c.mm)
		}
	}
	if _, err := Extrude(101); err == nil {
		t.Fatal("accepted a huge extrude")
	}
	if b, err := Extrude(-10); err != nil || !strings.Contains(string(b), "E-10") {
		t.Fatalf("retract: %s %v", b, err)
	}
	if !strings.Contains(string(Home()), "G28") {
		t.Fatal("home")
	}
}

func TestHMSNoticesBecomeSentences(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"hms":[{"attr":117609984,"code":131074},{"attr":1,"code":2}]}}`))
	a := st.Snapshot().Alerts
	if len(a) != 2 || a[0].Code != "0702 9600 0002 0002" || !strings.Contains(a[0].Text, "AMS C") {
		t.Fatalf("alerts: %+v", a)
	}
	if !strings.Contains(a[1].Text, "printer's screen") {
		t.Fatalf("unknown notice fallback: %+v", a[1])
	}
	st.Apply([]byte(`{"print":{"hms":[]}}`))
	if len(st.Snapshot().Alerts) != 0 {
		t.Fatal("cleared notices stayed")
	}
}

func TestPlateAndSkippedObjects(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"gcode_file":"/data/Metadata/plate_3.gcode","s_obj":[206,207]}}`))
	s := st.Snapshot()
	if s.Plate != 3 || len(s.Skipped) != 2 || s.Skipped[0] != 206 {
		t.Fatalf("%+v %+v", s.Plate, s.Skipped)
	}
	st.Apply([]byte(`{"print":{"mc_percent":5}}`))
	if st.Snapshot().Plate != 3 {
		t.Fatal("plate forgotten by a report that did not mention it")
	}
}

func TestAMSWeightAndTemp(t *testing.T) {
	st := NewStore("X1C")
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"0","ams":[{"id":"0","humidity":"4","temp":"24.5","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF","remain":60,"tray_weight":"1000"},{"id":"1","tray_type":"PETG","remain":-1}]}]}}}`))
	s := st.Snapshot()
	if s.Trays[0].Weight != 1000 || s.Trays[0].Temp != 24.5 || s.Trays[1].Weight != 0 || s.Trays[1].Temp != 24.5 {
		t.Fatalf("weight and unit temperature: %+v", s.Trays)
	}
}

func TestGetVersionSetsFirmware(t *testing.T) {
	st := NewStore("P1S")
	if !st.Apply([]byte(`{"info":{"command":"get_version","module":[{"name":"ota","sw_ver":"01.09.00.00"},{"name":"esp32","sw_ver":"1"}]}}`)) {
		t.Fatal("version reply ignored")
	}
	if got := st.Snapshot().Firmware; got != "01.09.00.00" {
		t.Fatalf("firmware %q", got)
	}
}

// The printer (or anything that can publish as the printer) chooses the tray color and type. The color becomes a CSS value and the
// type becomes page text, so a color is kept only when it is six hex digits and a long type is cut.
func TestTrayColorMustBeHexAndTypeIsShort(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"0","ams":[{"id":"0","tray":[
		{"id":"0","tray_type":"PLA","tray_color":"red;background:url(//x)","remain":80},
		{"id":"1","tray_type":"<img src=x onerror=1>AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA","tray_color":"00FF0080","remain":80},
		{"id":"2","tray_type":"PLA","tray_color":"12345","remain":80}]}]},
		"vt_tray":{"tray_type":"PETG","tray_color":"\"><x>zz","remain":-1}}}`))
	s := st.Snapshot()
	if s.Trays[0].Color != "" || s.Trays[1].Color != "#00ff00" || s.Trays[2].Color != "" {
		t.Fatalf("colors %q %q %q", s.Trays[0].Color, s.Trays[1].Color, s.Trays[2].Color)
	}
	if len([]rune(s.Trays[1].Type)) > 32 {
		t.Fatalf("type is %d characters", len([]rune(s.Trays[1].Type)))
	}
	if s.Ext == nil || s.Ext.Color != "" {
		t.Fatalf("external color %+v", s.Ext)
	}
}

// A print that is being sent and sliced shows as prepare before the printer's own state changes, so a finished print's screens do not
// offer to move or heat the printer while the new job takes over (and the printer refuses temperature changes).
func TestSlicingReplyShowsPrepare(t *testing.T) {
	st := NewStore("P1S")
	st.SetOnline(true)
	st.Apply([]byte(`{"print":{"command":"push_status","gcode_state":"FINISH","bed_temper":60,"bed_target_temper":0}}`))
	if st.Snapshot().Phase != "done" {
		t.Fatalf("phase %q, want done", st.Snapshot().Phase)
	}
	st.Apply([]byte(`{"print":{"command":"project_slicing","percent":40,"result":"success","reason":"success","sequence_id":"0"}}`))
	st.Apply([]byte(`{"print":{"command":"push_status","gcode_state":"FINISH","bed_temper":61}}`))
	if st.Snapshot().Phase != "prepare" {
		t.Fatalf("phase %q during slicing, want prepare", st.Snapshot().Phase)
	}
	st.mu.Lock()
	st.prepUntil = time.Now().Add(-time.Second)
	st.mu.Unlock()
	st.Apply([]byte(`{"print":{"command":"push_status","gcode_state":"FINISH","bed_temper":62}}`))
	if st.Snapshot().Phase != "done" {
		t.Fatalf("phase %q after the window, want done", st.Snapshot().Phase)
	}
	st.Apply([]byte(`{"print":{"command":"push_status","gcode_state":"RUNNING"}}`))
	if st.Snapshot().Phase != "printing" {
		t.Fatalf("phase %q, want printing", st.Snapshot().Phase)
	}
}

// The same "command verification failed" report means two different things, and the text says which: busy starting a print, or the
// printer's authorization check. Only the second one points at the docs about what the owner can choose.
func TestRefusalTextSaysWhy(t *testing.T) {
	hmsReport := `{"print":{"command":"push_status","gcode_state":"FINISH","hms":[{"attr":83887360,"code":65543}]}}`
	st := NewStore("P1S")
	st.SetOnline(true)
	st.Apply([]byte(hmsReport))
	al := st.Snapshot().Alerts
	if len(al) != 1 || al[0].Code != "0500 0500 0001 0007" || al[0].Text != hms.RefusedAuthText {
		t.Fatalf("idle refusal: %+v", al)
	}
	if !strings.Contains(al[0].Text, "authorization") || !strings.Contains(al[0].Text, "troubleshooting") {
		t.Fatalf("auth text should name the authorization check and the docs: %q", al[0].Text)
	}
	st.Apply([]byte(`{"print":{"command":"project_slicing","percent":10,"result":"success","reason":"success"}}`))
	st.Apply([]byte(hmsReport))
	al = st.Snapshot().Alerts
	if len(al) != 1 || al[0].Text != hms.RefusedBusyText {
		t.Fatalf("refusal while a print is starting: %+v", al)
	}
	if strings.Contains(strings.ToLower(al[0].Text), "authorization") || strings.Contains(strings.ToLower(al[0].Text), "developer") {
		t.Fatalf("the busy text must not suggest the authorization fix: %q", al[0].Text)
	}
}

func TestActiveTraySurvivesPartialPushesAndNumbers(t *testing.T) {
	st := NewStore("P1S")
	st.SetOnline(true)
	full := `{"print":{"ams":{"tray_now":"3","ams":[{"id":"0","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF"},{"id":"3","tray_type":"ABS","tray_color":"161616FF"}]}]}}}`
	st.Apply([]byte(full))
	act := func() int {
		n := -1
		for i, tr := range st.Snapshot().Trays {
			if tr.Active {
				n = i
			}
		}
		return n
	}
	if act() != 1 {
		t.Fatalf("the spool in use is slot 3: %d", act())
	}
	// a partial push that carries the spools but not tray_now: the active one stays
	st.Apply([]byte(`{"print":{"ams":{"ams":[{"id":"0","humidity":"3","tray":[{"id":"3","remain":80}]}]}}}`))
	if act() != 1 {
		t.Fatalf("a partial push must not blink the active spool out: %d", act())
	}
	// a number instead of text
	st.Apply([]byte(`{"print":{"ams":{"tray_now":0,"ams":[]}}}`))
	if act() != 0 {
		t.Fatalf("tray_now as a number: %d", act())
	}
	// 255 means none
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"255"}}}`))
	if act() != -1 {
		t.Fatalf("255 is none: %d", act())
	}
}

func TestPartialAMSPushesKeepTheTraysAndExternalSpool(t *testing.T) {
	st := NewStore("P1S")
	full := `{"print":{"ams":{"tray_now":"254","tray_tar":"255","ams":[{"id":"0","humidity":"4","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF","remain":80,"tray_sub_brands":"Bambu PLA Basic","tray_info_idx":"GFA00","nozzle_temp_min":"190","nozzle_temp_max":"230","tray_uuid":"A1B2","tag_uid":"C3D4"}]}]},"vt_tray":{"tray_type":"ABS","tray_color":"00FF00FF","nozzle_temp_max":"270"}}}`
	st.Apply([]byte(full))
	s := st.Snapshot()
	if len(s.Trays) != 1 || s.Trays[0].Profile != "GFA00" || s.Trays[0].Sub != "Bambu PLA Basic" || s.Trays[0].TempMax != 230 || s.Trays[0].Active {
		t.Fatalf("%+v", s.Trays)
	}
	if s.Ext == nil || !s.Ext.Active || s.Ext.Type != "ABS" || s.Ext.TempMax != 270 || s.Changing {
		t.Fatalf("254 is the external spool: %+v", s.Ext)
	}
	// a partial push carries only the remain: the type, profile and the 254 survive
	st.Apply([]byte(`{"print":{"ams":{"ams":[{"id":"0","tray":[{"id":"0","remain":79}]}]}}}`))
	s = st.Snapshot()
	if s.Trays[0].Type != "PLA" || s.Trays[0].Profile != "GFA00" || s.Trays[0].Remain != 79 || s.Trays[0].Color != "#ff0000" || !s.Ext.Active {
		t.Fatalf("%+v %+v", s.Trays[0], s.Ext)
	}
	// a filament change: tray_tar names another tray
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"0","tray_tar":"1","ams":[]}}}`))
	s = st.Snapshot()
	if !s.Changing || !s.Trays[0].Active || s.Ext.Active {
		t.Fatalf("%+v changing=%v", s.Trays[0], s.Changing)
	}
	raw := st.RawAMS()
	b, _ := json.Marshal(raw)
	if strings.Contains(string(b), "A1B2") || strings.Contains(string(b), "C3D4") {
		t.Fatalf("spool identifiers must not leave in the debug capture: %s", b)
	}
}

func TestStagesAndLights(t *testing.T) {
	for n, w := range stageWords {
		if len([]rune(w)) > 24 {
			t.Fatalf("stage %d %q is longer than 24 characters", n, w)
		}
	}
	if StageWord(0) != "" || StageWord(-1) != "" || StageWord(99) != "Working" || StageWord(1) != "Leveling the bed" {
		t.Fatal("stage words")
	}
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"stg_cur":14,"gcode_file_prepare_percent":"37","lights_report":[{"node":"chamber_light","mode":"flashing"},{"node":"work_light","mode":"on"}]}}`))
	s := st.Snapshot()
	if s.Stage != 14 || s.StageWord != "Cleaning the nozzle" || s.Prepare != 37 || s.LightMode != "flashing" || s.Light || s.WorkLight != "on" {
		t.Fatalf("%+v", s)
	}
	st.Apply([]byte(`{"print":{"nozzle_temper":20}}`))
	if st.Snapshot().Stage != 14 {
		t.Fatal("a push without stg_cur keeps the stage")
	}
}

func TestEchoAndPrinterAI(t *testing.T) {
	st := NewStore("P1S")
	t0 := time.Now().Add(-time.Second)
	if st.SawEcho() || st.Echo("M140 S60", t0) != "" {
		t.Fatal("no echo yet")
	}
	st.Apply([]byte(`{"print":{"mc_print":{"push_info":"[LINK] GcodeLine x ok: M140 S60"}}}`))
	if !st.SawEcho() || st.Echo("M140 S60", t0) != "ok" {
		t.Fatal("ok echo")
	}
	st.Apply([]byte(`{"print":{"push_info":"[LINK] GcodeLine y failed M104 S300"}}`))
	if st.Echo("M104 S300", t0) != "failed" {
		t.Fatal("failed echo")
	}
	for i := 0; i < 30; i++ {
		st.Apply([]byte(`{"print":{"push_info":"[LINK] GcodeLine z ok: G28"}}`))
	}
	if len(st.echo) != 20 {
		t.Fatalf("keeps 20, has %d", len(st.echo))
	}
	if st.Snapshot().PrinterAI != nil {
		t.Fatal("absent until reported")
	}
	st.Apply([]byte(`{"print":{"xcam":{"spaghetti_detector":true,"halt_print_sensitivity":"medium","first_layer_inspector":false}}}`))
	st.Apply([]byte(`{"print":{"xcam":{"printing_monitor":true},"print_option":{"auto_recovery":1}}}`))
	a := st.Snapshot().PrinterAI
	if a == nil || !a.Flags["spaghetti_detector"] || a.Flags["first_layer_inspector"] || !a.Flags["printing_monitor"] || !a.Flags["auto_recovery"] || a.Sensitivity != "medium" {
		t.Fatalf("%+v", a)
	}
}

func TestSpoolIdentityAndChange(t *testing.T) {
	st := NewStore("P1S")
	seen := map[string]int{}
	st.OnSpool = func(id string, slot int, now int64) bool { seen[id]++; return seen[id] == 1 }
	push := func(uuid string) {
		st.Apply([]byte(`{"print":{"ams":{"ams":[{"id":"0","tray":[{"id":"1","tray_type":"PLA","tray_uuid":"` + uuid + `","tag_uid":"0000000000000000"}]}]}}}`))
	}
	push("00000000000000000000000000000000")
	if s := st.Snapshot(); s.Trays[0].Spool != "" || s.SpoolChanged != "" {
		t.Fatalf("all zeros is unknown: %+v", s.Trays[0])
	}
	push("AAAA1111")
	s := st.Snapshot()
	if s.Trays[0].Spool == "" || s.Trays[0].Spool == "AAAA1111" || !s.Trays[0].New || s.SpoolChanged != "" {
		t.Fatalf("a first spool is new, not a change: %+v %q", s.Trays[0], s.SpoolChanged)
	}
	push("BBBB2222")
	s = st.Snapshot()
	if s.SpoolChanged != "Spool changed in slot 2" || s.SpoolChangedAt == 0 {
		t.Fatalf("%q", s.SpoolChanged)
	}
}

// A real report from a P1S with four AMS trays (three PLA, one ABS) and an empty external spool, saved with serials removed from /api/debug/ams.
func TestRealP1SAMSReport(t *testing.T) {
	raw, err := os.ReadFile("testdata/ams_p1s_redacted.json")
	if err != nil {
		t.Fatal(err)
	}
	var cap map[string]json.RawMessage
	if json.Unmarshal(raw, &cap) != nil {
		t.Fatal("bad capture")
	}
	push, _ := json.Marshal(map[string]any{"print": map[string]json.RawMessage{"ams": cap["ams"], "vt_tray": cap["vt_tray"]}})
	st := NewStore("P1S")
	st.Apply(push)
	s := st.Snapshot()
	if len(s.Trays) != 4 || s.Trays[0].Type != "PLA" || s.Trays[3].Type != "ABS" || s.Trays[3].Profile != "GFB99" || s.Trays[3].TempMax != 280 || s.Trays[0].Color != "#f72323" {
		t.Fatalf("%+v", s.Trays)
	}
	for _, tr := range s.Trays {
		if tr.Active {
			t.Fatal("this capture carries no tray_now: nothing is active yet")
		}
	}
	// the printer says tray 3 is feeding, in a push that carries nothing else; a later partial push with only a remain keeps everything
	st.Apply([]byte(`{"print":{"ams":{"tray_now":"3"}}}`))
	st.Apply([]byte(`{"print":{"ams":{"ams":[{"id":"0","tray":[{"id":"3","remain":88}]}]}}}`))
	s = st.Snapshot()
	if !s.Trays[3].Active || s.Trays[3].Type != "ABS" || s.Trays[3].Remain != 88 || s.Trays[3].Profile != "GFB99" {
		t.Fatalf("%+v", s.Trays[3])
	}
	st.Apply([]byte(`{"print":{"ams":{"ams":[{"id":"0","ams_id":"SERIAL123","chip_id":"CHIP456","tray":[]}]}}}`))
	b, _ := json.Marshal(st.RawAMS())
	if strings.Contains(string(b), "SERIAL123") || strings.Contains(string(b), "CHIP456") {
		t.Fatal("the AMS serial must not leave in the debug capture")
	}
}

func TestFansParseGearsStringsAndPartialPushes(t *testing.T) {
	st := NewStore("P1S")
	// the printer sends the gear 0 to 15 as text or a number; 15 is 100 percent
	st.Apply([]byte(`{"print":{"cooling_fan_speed":"15","big_fan1_speed":"0","big_fan2_speed":7.5,"heatbreak_fan_speed":"13","aux_part_fan":true}}`))
	s := st.Snapshot()
	if s.Part != 100 || s.Aux != 0 || s.Exhaust != 50 {
		t.Fatalf("part %d aux %d exhaust %d", s.Part, s.Aux, s.Exhaust)
	}
	if pct15(0) != 0 || pct15(15) != 100 || pct15(1) != 7 || pct15(13) != 87 {
		t.Fatal("pct15 gears")
	}
	// a partial push that leaves the fans out keeps them (the same bug class as tray_now), here and in the debug capture
	st.Apply([]byte(`{"print":{"nozzle_temper":210}}`))
	s = st.Snapshot()
	if s.Part != 100 || s.Exhaust != 50 {
		t.Fatalf("a push without fans must keep the last values: %d %d", s.Part, s.Exhaust)
	}
	raw := st.RawAMS()
	fans, _ := raw["fans"].(map[string]any)
	if fans == nil || fans["cooling_fan_speed"] != "15" || fans["aux_part_fan"] != true || fans["heatbreak_fan_speed"] != "13" {
		t.Fatalf("raw fans: %+v", fans)
	}
	// only the part fan changes: the others stay
	st.Apply([]byte(`{"print":{"cooling_fan_speed":"3"}}`))
	s = st.Snapshot()
	if s.Part != 20 || s.Exhaust != 50 {
		t.Fatalf("%d %d", s.Part, s.Exhaust)
	}
}
