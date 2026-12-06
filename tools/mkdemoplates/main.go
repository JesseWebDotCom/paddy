// mkdemoplates draws the plate pictures the demo uses: small models of our own, shaded properly and drawn on a plate,
// the way a slicer draws Metadata/plate_N.png. The demo (internal/demo) embeds the pictures and puts one in every demo
// .gcode.3mf, so the library, the running print, the web app and the Tab5 simulator all show a real picture.
//
//	go run ./tools/mkdemoplates            writes internal/demo/plates/*.png and scenes.json, and internal/demo/frames/*.jpg
//	go run ./tools/mkdemoplates -out DIR   writes them somewhere else
//	go run ./tools/mkdemoplates -thumbs DIR   turns the pictures in internal/demo/plates into what the Tab5 gets from
//	                                       /api/library/thumb?fmt=jpg&w=256 (256 px wide, RGB565) for the host simulator
//
// Everything here is drawn from boxes, lathes and extruded profiles in mesh.go. No one else's model or picture is used.
package main

import (
	"bytes"
	"encoding/json"
	"flag"
	"fmt"
	"image/png"
	"math"
	"os"
	"path/filepath"
)

type obj struct {
	mesh *Mesh
	rot  float64
	pos  V3
}

type scene struct {
	name string
	cols []string
	objs []obj
	az   float64
	el   float64
	fill float64 // how much of the picture the models fill
}

var scenes = []scene{
	{"boat", []string{"1F74FF"}, []obj{{harborBoat(), 0, V3{}}}, 30, 24, 0.80},
	{"cube", []string{"E8E8E8"}, []obj{{calCube(), 0, V3{}}}, 28, 38, 0.55},
	{"clips", []string{"E24B4B"}, []obj{
		{cableClip(), 0, V3{-34, 22, 0}}, {cableClip(), 0, V3{0, 22, 0}}, {cableClip(), 0, V3{34, 22, 0}}, {cableClip(), 0, V3{-17, -16, 0}},
	}, 24, 40, 0.82},
	{"clip", []string{"E24B4B"}, []obj{{cableClip(), 0, V3{}}}, 28, 38, 0.55},
	{"stand", []string{"1F74FF", "F5C542"}, []obj{{phoneStand(), 0, V3{}}}, 32, 36, 0.80},
	{"bracket-blue", []string{"1F74FF"}, []obj{{lBracket(), 0, V3{}}}, 32, 36, 0.78},
	{"bracket-gray", []string{"9A9EA6"}, []obj{{lBracket(), 0, V3{}}}, 32, 36, 0.78},
	{"vase", []string{"E8E8E8"}, []obj{{vase(), 0, V3{}}}, 20, 30, 0.80},
	{"gear", []string{"1F74FF"}, []obj{{spurGear(), 0, V3{}}}, 20, 42, 0.74},
	{"tree", []string{"1F74FF"}, []obj{{tree(), 0, V3{}}}, 24, 32, 0.80},
}

type sceneInfo struct {
	W     int      `json:"w"`
	H     int      `json:"h"`
	Boxes [][4]int `json:"boxes"` // one per model, in the order the demo lists them: x1, y1, x2, y2 in picture pixels
}

func main() {
	out := flag.String("out", "internal/demo/plates", "folder for the pictures (with -thumbs: where to read them)")
	frames := flag.String("frames", "internal/demo/frames", "folder for the demo camera's pictures (empty: do not draw them)")
	thumbs := flag.String("thumbs", "", "write the Tab5 simulator's picture files to this folder instead of drawing")
	flag.Parse()
	if *thumbs != "" {
		if err := writeThumbs(*out, *thumbs); err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
		return
	}
	if err := os.MkdirAll(*out, 0o755); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	if *frames != "" {
		if err := writeFrames(*frames); err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
	}
	info := map[string]sceneInfo{}
	for _, sc := range scenes {
		all := &Mesh{}
		var parts []*Mesh
		var pts []V3
		for _, o := range sc.objs {
			m := o.mesh.transform(o.rot, o.pos)
			parts = append(parts, m)
			all.add(m)
			for _, t := range m.T {
				pts = append(pts, t.P[:]...)
			}
		}
		cam := newCamera(sc.az, sc.el)
		cam.fit(pts, sc.fill, sc.fill*0.92)
		var cols []rgb
		for _, c := range sc.cols {
			cols = append(cols, hex(c))
		}
		for len(cols) < 2 {
			cols = append(cols, cols[0])
		}
		img := render(all, cols, cam)
		var buf bytes.Buffer
		enc := png.Encoder{CompressionLevel: png.BestCompression}
		if err := enc.Encode(&buf, quantize(img, 128)); err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
		if err := os.WriteFile(filepath.Join(*out, sc.name+".png"), buf.Bytes(), 0o644); err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
		si := sceneInfo{W: imgW, H: imgH}
		for _, m := range parts {
			x0, y0, x1, y1 := math.Inf(1), math.Inf(1), math.Inf(-1), math.Inf(-1)
			for _, t := range m.T {
				for _, p := range t.P {
					x, y, _ := cam.project(p)
					x0, x1, y0, y1 = math.Min(x0, x), math.Max(x1, x), math.Min(y0, y), math.Max(y1, y)
				}
			}
			si.Boxes = append(si.Boxes, [4]int{int(math.Floor(x0)) - 2, int(math.Floor(y0)) - 2, int(math.Ceil(x1)) + 2, int(math.Ceil(y1)) + 2})
		}
		info[sc.name] = si
		fmt.Printf("%-13s %6d bytes\n", sc.name+".png", buf.Len())
	}
	js, _ := json.MarshalIndent(info, "", " ")
	os.WriteFile(filepath.Join(*out, "scenes.json"), append(js, '\n'), 0o644)
}
