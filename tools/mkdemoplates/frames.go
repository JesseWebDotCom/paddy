package main

import (
	"bytes"
	"fmt"
	"image/jpeg"
	"math"
	"os"
	"path/filepath"
)

// frameCount is how many pictures the demo camera loops through: the harbor boat growing layer by layer.
const frameCount = 14

// clipZ keeps the part of the mesh at or below z: triangles that cross the plane are cut. The cut is left open, so a print in
// progress shows its hollow inside, like layers that are not filled yet.
func clipZ(m *Mesh, z float64) *Mesh {
	out := &Mesh{}
	for _, t := range m.T {
		var poly []V3
		var nor []V3
		for i := 0; i < 3; i++ {
			j := (i + 1) % 3
			a, b := t.P[i], t.P[j]
			na, nb := t.N[i], t.N[j]
			ain, bin := a.Z <= z, b.Z <= z
			if ain {
				poly, nor = append(poly, a), append(nor, na)
			}
			if ain != bin {
				k := (z - a.Z) / (b.Z - a.Z)
				poly = append(poly, a.Add(b.Sub(a).Mul(k)))
				nor = append(nor, na.Add(nb.Sub(na).Mul(k)).Norm())
			}
		}
		for i := 1; i+1 < len(poly); i++ {
			out.T = append(out.T, Tri{[3]V3{poly[0], poly[i], poly[i+1]}, [3]V3{nor[0], nor[i], nor[i+1]}, t.Col})
		}
	}
	return out
}

// printerHead is the toolhead and the beam it rides on, with the nozzle tip at (x, y, z).
func printerHead(x, y, z float64) *Mesh {
	m := &Mesh{}
	m.add(box(-220, y+16, z+20, 220, y+24, z+32, 3))                                                                // the beam, behind the print
	m.add(box(x-9, y-5, z+4, x+9, y+18, z+16, 2))                                                                   // the carriage
	m.add(lathe([][2]float64{{0, 0}, {1.2, 0}, {3.4, 3.5}, {3.4, 4.5}, {0, 4.5}}, 16, 3).transform(0, V3{x, y, z})) // the nozzle
	m.add(lathe([][2]float64{{3.4, 4.5}, {5, 4.5}, {5, 8}, {3.4, 8}}, 16, 2).transform(0, V3{x, y, z}))
	return m
}

// writeFrames draws the demo camera's pictures: the boat on the plate at 14 stages of its print, from a third of the way up to done, with the toolhead on top.
func writeFrames(dir string) error {
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return err
	}
	imgW, imgH = 640, 360
	darkBack = true
	defer func() { imgW, imgH, darkBack = 512, 384, false }()
	boat := harborBoat()
	var top float64
	for _, t := range boat.T {
		for _, p := range t.P {
			top = math.Max(top, p.Z)
		}
	}
	cam := newCamera(-18, 27)
	// one camera for every frame: the finished boat, a little to the lower left of the middle
	var pts []V3
	for _, t := range boat.T {
		pts = append(pts, t.P[:]...)
	}
	cam.fit(pts, 0.60, 0.70)
	cam.cx -= 20
	cam.cy += 40
	cols := []rgb{hex("1F74FF"), hex("1F74FF"), hex("3A3F47"), hex("8C9199")}
	for f := 0; f < frameCount; f++ {
		h := top * (0.34 + 0.66*float64(f)/(frameCount-1)) // the first picture already shows a hull, the last the finished boat
		m := &Mesh{}
		m.add(clipZ(boat, h))
		m.add(printerHead(22*math.Sin(float64(f)*1.3), 5, h))
		img := render(m, cols, cam)
		var buf bytes.Buffer
		if err := jpeg.Encode(&buf, img, &jpeg.Options{Quality: 74}); err != nil {
			return err
		}
		if err := os.WriteFile(filepath.Join(dir, fmt.Sprintf("f%02d.jpg", f)), buf.Bytes(), 0o644); err != nil {
			return err
		}
	}
	return nil
}
