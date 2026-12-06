package demo

import (
	"archive/zip"
	"bytes"
	"embed"
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/audit"
	"github.com/JesseWebDotCom/paddy/internal/history"
	"github.com/JesseWebDotCom/paddy/internal/library"
	"github.com/JesseWebDotCom/paddy/internal/people"
	"github.com/JesseWebDotCom/paddy/internal/printjob"
	"github.com/JesseWebDotCom/paddy/internal/queue"
	"github.com/JesseWebDotCom/paddy/internal/settings"
	"github.com/JesseWebDotCom/paddy/internal/snap"
	"github.com/JesseWebDotCom/paddy/internal/timelapse"
)

// Stores is everything Seed fills with example data.
type Stores struct {
	Dir       string // the data folder
	Library   *library.Store
	Queue     *queue.Store
	Snap      *snap.Store
	Timelapse *timelapse.Store
	Audit     *audit.Log
	People    *people.Store
	Settings  *settings.Store
	Files     *Files
}

// objDef is one object on a plate. Its box in the picture comes from the plate's drawing (plates/scenes.json).
type objDef struct {
	ID   int
	Name string
}

type plateDef struct {
	Seconds int
	Grams   float64
	Fils    [][3]string // type, color, grams
	Objs    []objDef
	Scene   string // the drawn plate picture to use: a name from plates/scenes.json (tools/mkdemoplates draws them)
}

// projDef is what a file says about the printer it was sliced for. The zero value means a P1S with a
// 0.4 mm nozzle and a 256 mm plate, the demo printer.
type projDef struct {
	Model   string  // a Bambu code, such as N1 for an A1 mini
	Nozzle  float64 // mm
	Bed     float64 // mm
	Support bool
	Brim    bool
}

func threeMF(plates []plateDef) []byte { return threeMFWith(plates, projDef{}) }

//go:embed plates/*.png plates/scenes.json
var plateFS embed.FS

// scenePicture is the drawn plate picture (a PNG) and the boxes of the n objects on it, in picture pixels.
func scenePicture(scene string, n int) ([]byte, [][4]int) {
	raw, err := plateFS.ReadFile("plates/scenes.json")
	if err != nil {
		panic(err)
	}
	var all map[string]struct {
		Boxes [][4]int `json:"boxes"`
	}
	if err := json.Unmarshal(raw, &all); err != nil {
		panic(err)
	}
	sc, ok := all[scene]
	if !ok || len(sc.Boxes) < n {
		panic("demo: no plate picture named " + scene + " with " + fmt.Sprint(n) + " objects (run go run ./tools/mkdemoplates)")
	}
	pic, err := plateFS.ReadFile("plates/" + scene + ".png")
	if err != nil {
		panic(err)
	}
	return pic, sc.Boxes
}

// threeMFWith builds a small sliced .gcode.3mf with a drawn preview, so the library,
// the start sheet, Skip objects and the "will this work" check can all be tried.
func threeMFWith(plates []plateDef, pr projDef) []byte {
	if pr.Model == "" {
		pr.Model = "C12"
	}
	if pr.Nozzle == 0 {
		pr.Nozzle = 0.4
	}
	if pr.Bed == 0 {
		pr.Bed = 256
	}
	var buf bytes.Buffer
	zw := zip.NewWriter(&buf)
	add := func(name string, b []byte) {
		w, _ := zw.Create(name)
		w.Write(b)
	}
	cfg := "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<config>\n"
	for i, p := range plates {
		n := i + 1
		cfg += fmt.Sprintf("<plate><metadata key=\"printer_model_id\" value=\"%s\"/><metadata key=\"nozzle_diameters\" value=\"%g\"/><metadata key=\"support_used\" value=\"%t\"/>", pr.Model, pr.Nozzle, pr.Support)
		cfg += fmt.Sprintf("<metadata key=\"index\" value=\"%d\"/><metadata key=\"prediction\" value=\"%d\"/><metadata key=\"weight\" value=\"%.1f\"/>\n", n, p.Seconds, p.Grams)
		for _, o := range p.Objs {
			cfg += fmt.Sprintf("<object identify_id=\"%d\" name=\"%s\" skipped=\"false\"/>\n", o.ID, o.Name)
		}
		for k, f := range p.Fils {
			var g float64
			fmt.Sscanf(f[2], "%g", &g)
			cfg += fmt.Sprintf("<filament id=\"%d\" type=\"%s\" color=\"#%s\" used_m=\"%.1f\" used_g=\"%.1f\"/>\n", k+1, f[0], f[1], g/3, g)
		}
		cfg += "</plate>\n"
		pic, boxes := scenePicture(p.Scene, len(p.Objs))
		bb := []map[string]any{}
		for k, o := range p.Objs {
			bb = append(bb, map[string]any{"id": o.ID, "name": o.Name, "bbox": boxes[k]})
		}
		add(fmt.Sprintf("Metadata/plate_%d.png", n), pic)
		add(fmt.Sprintf("Metadata/plate_%d.gcode", n), []byte("; demo\nG1 X0\n"))
		js, _ := json.Marshal(map[string]any{"bbox_objects": bb})
		add(fmt.Sprintf("Metadata/plate_%d.json", n), js)
	}
	cfg += "</config>\n"
	add("Metadata/slice_info.config", []byte(cfg))
	brim := "no_brim"
	if pr.Brim {
		brim = "auto_brim"
	}
	ps, _ := json.Marshal(map[string]any{"nozzle_diameter": []string{fmt.Sprint(pr.Nozzle)}, "brim_type": brim, "curr_bed_type": "Textured PEI Plate",
		"printable_area": []string{"0x0", fmt.Sprintf("%gx0", pr.Bed), fmt.Sprintf("%gx%g", pr.Bed, pr.Bed), fmt.Sprintf("0x%g", pr.Bed)}})
	add("Metadata/project_settings.config", ps)
	zw.Close()
	return buf.Bytes()
}

// SeedHistory writes a few finished and failed prints before the history is opened.
// It does nothing when there is history already.
func SeedHistory(dir string) {
	p := filepath.Join(dir, "history.jsonl")
	if _, err := os.Stat(p); err == nil {
		return
	}
	os.MkdirAll(dir, 0o700)
	now := time.Now()
	rows := []struct {
		name   string
		ago    time.Duration
		secs   int
		result string
		layers int
	}{
		{"Benchy", 5 * time.Hour, 4300, "done", 200},
		{"Gear train", 26 * time.Hour, 1900, "failed", 40},
		{"Cable clip set", 30 * time.Hour, 3100, "done", 120},
		{"Phone stand", 52 * time.Hour, 9400, "done", 310},
		{"Calibration cube", 76 * time.Hour, 1500, "stopped", 30},
		{"Bracket with a very long name that has to be cut off on a small screen", 100 * time.Hour, 6200, "done", 180},
		{"Benchy", 130 * time.Hour, 4400, "done", 200},
		{"Planter", 160 * time.Hour, 21000, "done", 420},
	}
	var out []byte
	for _, r := range rows {
		end := now.Add(-r.ago)
		pr := history.Print{Name: r.name, Start: end.Add(-time.Duration(r.secs) * time.Second), End: end, Seconds: r.secs, Result: r.result, Layers: r.layers, Est: r.secs * 9 / 10}
		b, _ := json.Marshal(pr)
		out = append(out, b...)
		out = append(out, '\n')
	}
	os.WriteFile(p, out, 0o600)
}

var demoFiles = []struct {
	Name   string
	Plates []plateDef
}{
	{"Benchy.gcode.3mf", []plateDef{{4300, 18.4, [][3]string{{"PLA", "1F74FF", "18.4"}}, []objDef{{101, "Hull"}}, "boat"}}},
	{"Calibration cube.gcode.3mf", []plateDef{{1500, 6.2, [][3]string{{"PETG", "E8E8E8", "6.2"}}, []objDef{{201, "Cube"}}, "cube"}}},
	{"Cable clip set.gcode.3mf", []plateDef{
		{3100, 21.0, [][3]string{{"PLA", "E24B4B", "21"}}, []objDef{{301, "Clip A"}, {302, "Clip B"}, {303, "Clip C"}, {304, "Clip D"}}, "clips"},
		{900, 4.0, [][3]string{{"PLA", "E24B4B", "4"}}, []objDef{{311, "Spare"}}, "clip"},
	}},
	{"Phone stand two colors.gcode.3mf", []plateDef{{9400, 52.5, [][3]string{{"PLA", "1F74FF", "40"}, {"PLA", "F5C542", "12.5"}}, []objDef{{401, "Stand"}}, "stand"}}},
}

// demoOther are files that will not simply work on the demo printer (a P1S, 0.4 mm nozzle, PLA and PETG in the
// AMS), so the "will this work?" check has something to say.
var demoOther = []struct {
	Name   string
	Plates []plateDef
	Proj   projDef
}{
	{Name: "Mini bracket (for A1 mini).gcode.3mf", Proj: projDef{Model: "N1", Bed: 180},
		Plates: []plateDef{{1800, 8.0, [][3]string{{"PLA", "1F74FF", "8"}}, []objDef{{501, "Bracket"}}, "bracket-blue"}}},
	{Name: "Big vase (needs 900 g).gcode.3mf",
		Plates: []plateDef{{30000, 900, [][3]string{{"PLA", "E8E8E8", "900"}}, []objDef{{511, "Vase"}}, "vase"}}},
	{Name: "Sturdy gear (0.6 nozzle).gcode.3mf", Proj: projDef{Nozzle: 0.6},
		Plates: []plateDef{{5400, 35, [][3]string{{"PLA", "1F74FF", "35"}}, []objDef{{521, "Gear"}}, "gear"}}},
	{Name: "ABS bracket.gcode.3mf",
		Plates: []plateDef{{7200, 40, [][3]string{{"ABS", "808080", "40"}}, []objDef{{531, "Bracket"}}, "bracket-gray"}}},
	{Name: "Tree with supports.gcode.3mf", Proj: projDef{Support: true, Brim: true},
		Plates: []plateDef{{4000, 22, [][3]string{{"PLA", "1F74FF", "22"}}, []objDef{{541, "Tree"}}, "tree"}}},
}

// Seed fills the stores with example data the first time the demo runs: a few
// sliced files, a queue, photos, timelapses, an activity log, two people and
// costs. It does nothing when the library already has files.
func Seed(st Stores) {
	if st.Library == nil || len(st.Library.List()) > 0 {
		return
	}
	for _, f := range demoFiles {
		st.Library.Save(f.Name, bytes.NewReader(threeMF(f.Plates)))
	}
	for _, f := range demoOther {
		st.Library.Save(f.Name, bytes.NewReader(threeMFWith(f.Plates, f.Proj)))
	}
	// A file that was never sliced shows the "not sliced" state. Save refuses such a
	// file, so it is written straight into the library folder.
	{
		var bad bytes.Buffer
		zw := zip.NewWriter(&bad)
		w, _ := zw.Create("3D/3dmodel.model")
		w.Write([]byte("<model/>"))
		zw.Close()
		os.WriteFile(filepath.Join(st.Dir, "library", "Not sliced yet.3mf"), bad.Bytes(), 0o600)
	}
	if st.Files != nil {
		st.Files.Store("Benchy.gcode.3mf", bytes.NewReader(make([]byte, 3<<20)))
		st.Files.Store("Calibration cube.gcode.3mf", bytes.NewReader(make([]byte, 1<<20)))
	}
	if st.Settings != nil {
		st.Settings.Set(settings.Values{PricePerKg: 22, KWhPrice: 0.15, Watts: 110, Currency: "$", TLFetch: true, TLKeepDays: 30, TLMaxMB: 2048, PrintTips: true, AutoBright: true, DarkFrom: 19, DarkTo: 7})
	}
	if st.Snap != nil {
		clock := time.Now()
		for i, s := range []struct {
			label, job string
			frame      int // how far the print got: the finished boat, half way, almost done
		}{{"done", "Benchy", FrameCount - 1}, {"failed", "Gear train", 6}, {"runout", "Phone stand", 10}} {
			st.Snap.Now = func() time.Time { return clock.Add(-time.Duration(5+i*20) * time.Hour) }
			st.Snap.Save(s.label, s.job, Frame(s.frame))
		}
		st.Snap.Now = time.Now
	}
	if st.Timelapse != nil {
		for i, name := range []string{"Benchy", "Phone stand"} {
			st.Timelapse.Now = func() time.Time { return time.Now().Add(-time.Duration(6+i*30) * time.Hour) }
			st.Timelapse.Start(name)
			for f := 0; f < FrameCount; f++ {
				st.Timelapse.Frame(Frame(f))
			}
			st.Timelapse.Finish()
		}
		st.Timelapse.Now = time.Now
	}
	if st.Audit != nil {
		clock := time.Now()
		for i, e := range []struct{ who, what string }{
			{"Tab5", "turned the light on"}, {"Sage", "paused the print"}, {"Sage", "resumed the print"},
			{"Quill", "set the speed to Sport"}, {"Someone", "set the nozzle to 215 degrees"},
		} {
			st.Audit.Now = func() time.Time { return clock.Add(-time.Duration(5-i) * 37 * time.Minute) }
			st.Audit.Add(e.who, e.what)
		}
		st.Audit.Now = time.Now
	}
	if st.People != nil {
		st.People.Create("Quill", "2468", "ntfy", "")
		st.People.Create("Rover", "1357", "", "")
	}
	if st.Queue != nil && len(st.Queue.List()) == 0 {
		EnsureQueue(st.Queue)
	}
}

// EnsureQueue puts two prints in the queue when it is empty.
func EnsureQueue(q *queue.Store) {
	if len(q.List()) > 0 {
		return
	}
	opts := printjob.Options{BedLeveling: true, FlowCali: true, VibrationCali: true}
	q.Add(printjob.Request{Name: "Calibration cube.gcode.3mf", Plate: 1, Options: opts, UseAMS: true, AMS: []int{1}}, "Sage")
	q.Add(printjob.Request{Name: "Cable clip set.gcode.3mf", Plate: 1, Options: opts, UseAMS: true, AMS: []int{2}}, "Quill")
}
