package demo

import (
	"archive/zip"
	"bytes"
	"encoding/json"
	"fmt"
	"image"
	"image/color"
	"image/png"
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

type objDef struct {
	ID   int
	Name string
	Box  [4]float64 // x1, y1, x2, y2 in picture pixels
}

type plateDef struct {
	Seconds int
	Grams   float64
	Fils    [][3]string // type, color, grams
	Objs    []objDef
}

// threeMF builds a small sliced .gcode.3mf with a drawn preview, so the library,
// the start sheet and Skip objects can all be tried.
func threeMF(plates []plateDef) []byte {
	var buf bytes.Buffer
	zw := zip.NewWriter(&buf)
	add := func(name string, b []byte) {
		w, _ := zw.Create(name)
		w.Write(b)
	}
	cfg := "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<config>\n"
	for i, p := range plates {
		n := i + 1
		cfg += fmt.Sprintf("<plate><metadata key=\"index\" value=\"%d\"/><metadata key=\"prediction\" value=\"%d\"/><metadata key=\"weight\" value=\"%.1f\"/>\n", n, p.Seconds, p.Grams)
		for _, o := range p.Objs {
			cfg += fmt.Sprintf("<object identify_id=\"%d\" name=\"%s\" skipped=\"false\"/>\n", o.ID, o.Name)
		}
		for k, f := range p.Fils {
			var g float64
			fmt.Sscanf(f[2], "%g", &g)
			cfg += fmt.Sprintf("<filament id=\"%d\" type=\"%s\" color=\"#%s\" used_m=\"%.1f\" used_g=\"%.1f\"/>\n", k+1, f[0], f[1], g/3, g)
		}
		cfg += "</plate>\n"
		img := image.NewRGBA(image.Rect(0, 0, 512, 384))
		for y := 0; y < 384; y++ {
			for x := 0; x < 512; x++ {
				img.Set(x, y, color.RGBA{0x2a, 0x2d, 0x33, 255})
			}
		}
		boxes := []map[string]any{}
		for k, o := range p.Objs {
			c := color.RGBA{0x1f, 0x74, 0xff, 255}
			if k%2 == 1 {
				c = color.RGBA{0xe2, 0x4b, 0x4b, 255}
			}
			for y := int(o.Box[1]); y < int(o.Box[3]); y++ {
				for x := int(o.Box[0]); x < int(o.Box[2]); x++ {
					img.Set(x, y, c)
				}
			}
			boxes = append(boxes, map[string]any{"id": o.ID, "name": o.Name, "bbox": o.Box})
		}
		var pb bytes.Buffer
		png.Encode(&pb, img)
		add(fmt.Sprintf("Metadata/plate_%d.png", n), pb.Bytes())
		add(fmt.Sprintf("Metadata/plate_%d.gcode", n), []byte("; demo\nG1 X0\n"))
		js, _ := json.Marshal(map[string]any{"bbox_objects": boxes})
		add(fmt.Sprintf("Metadata/plate_%d.json", n), js)
	}
	cfg += "</config>\n"
	add("Metadata/slice_info.config", []byte(cfg))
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
	{"Benchy.gcode.3mf", []plateDef{{4300, 18.4, [][3]string{{"PLA", "1F74FF", "18.4"}}, []objDef{{101, "Hull", [4]float64{150, 120, 330, 260}}}}}},
	{"Calibration cube.gcode.3mf", []plateDef{{1500, 6.2, [][3]string{{"PETG", "E8E8E8", "6.2"}}, []objDef{{201, "Cube", [4]float64{200, 140, 300, 240}}}}}},
	{"Cable clip set.gcode.3mf", []plateDef{
		{3100, 21.0, [][3]string{{"PLA", "E24B4B", "21"}}, []objDef{{301, "Clip A", [4]float64{60, 90, 150, 170}}, {302, "Clip B", [4]float64{200, 90, 290, 170}}, {303, "Clip C", [4]float64{340, 90, 430, 170}}, {304, "Clip D", [4]float64{130, 220, 220, 300}}}},
		{900, 4.0, [][3]string{{"PLA", "E24B4B", "4"}}, []objDef{{311, "Spare", [4]float64{200, 150, 300, 240}}}},
	}},
	{"Phone stand two colors.gcode.3mf", []plateDef{{9400, 52.5, [][3]string{{"PLA", "1F74FF", "40"}, {"PLA", "F5C542", "12.5"}}, []objDef{{401, "Stand", [4]float64{120, 100, 380, 280}}}}}},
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
		st.Settings.Set(settings.Values{PricePerKg: 22, KWhPrice: 0.15, Watts: 110, Currency: "$"})
	}
	if st.Snap != nil {
		clock := time.Now()
		for i, s := range []struct{ label, job string }{{"done", "Benchy"}, {"failed", "Gear train"}, {"runout", "Phone stand"}} {
			st.Snap.Now = func() time.Time { return clock.Add(-time.Duration(5+i*20) * time.Hour) }
			st.Snap.Save(s.label, s.job, Frame(i*7))
		}
		st.Snap.Now = time.Now
	}
	if st.Timelapse != nil {
		for i, name := range []string{"Benchy", "Phone stand"} {
			st.Timelapse.Now = func() time.Time { return time.Now().Add(-time.Duration(6+i*30) * time.Hour) }
			st.Timelapse.Start(name)
			for f := 0; f < 14; f++ {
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
