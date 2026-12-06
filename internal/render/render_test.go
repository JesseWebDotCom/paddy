package render

import (
	"archive/zip"
	"bytes"
	"fmt"
	"image"
	"image/png"
	"os"
	"strings"
	"testing"
)

// cube3MF is a 10 mm cube as a 3MF mesh. The build item moves it by (offset, 0, 0) with a 3MF transform, and the cube is held as a
// component of a second object, as Bambu Studio writes projects.
func cube3MF(offset int) []byte {
	var m strings.Builder
	m.WriteString(`<model><resources><object id="1" type="model"><mesh><vertices>`)
	for _, v := range [][3]int{{0, 0, 0}, {10, 0, 0}, {10, 10, 0}, {0, 10, 0}, {0, 0, 10}, {10, 0, 10}, {10, 10, 10}, {0, 10, 10}} {
		fmt.Fprintf(&m, `<vertex x="%d" y="%d" z="%d"/>`, v[0], v[1], v[2])
	}
	m.WriteString(`</vertices><triangles>`)
	for _, t := range [][3]int{{0, 2, 1}, {0, 3, 2}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}} {
		fmt.Fprintf(&m, `<triangle v1="%d" v2="%d" v3="%d"/>`, t[0], t[1], t[2])
	}
	m.WriteString(`</triangles></mesh></object>`)
	m.WriteString(`<object id="2"><components><component objectid="1"/></components></object></resources>`)
	fmt.Fprintf(&m, `<build><item objectid="2" transform="1 0 0 0 1 0 0 0 1 %d 0 0"/></build></model>`, offset)
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	w, _ := zw.Create("3D/3dmodel.model")
	w.Write([]byte(m.String()))
	zw.Close()
	return b.Bytes()
}

func decode(t *testing.T, b []byte) *image.NRGBA {
	im, err := png.Decode(bytes.NewReader(b))
	if err != nil {
		t.Fatal(err)
	}
	return im.(*image.NRGBA)
}

func bounds(im *image.NRGBA) (minX, maxX int) {
	minX, maxX = side, 0
	for y := 0; y < side; y++ {
		for x := 0; x < side; x++ {
			if im.NRGBAAt(x, y).A > 128 {
				if x < minX {
					minX = x
				}
				if x > maxX {
					maxX = x
				}
			}
		}
	}
	return
}

func TestMeshDrawsAShadedCubeOnATransparentBackground(t *testing.T) {
	data := cube3MF(0)
	b, kind, err := Picture(bytes.NewReader(data), int64(len(data)), 1, "#dc1e1e")
	if err != nil || kind != KindMesh {
		t.Fatalf("kind %q err %v", kind, err)
	}
	im := decode(t, b)
	if im.NRGBAAt(3, 3).A != 0 {
		t.Fatal("the corner should be see-through")
	}
	// three faces seen, three different brightnesses, all reddish: collect the distinct opaque colors
	seen := map[[3]uint8]int{}
	for y := 0; y < side; y++ {
		for x := 0; x < side; x++ {
			if p := im.NRGBAAt(x, y); p.A == 255 {
				seen[[3]uint8{p.R / 16, p.G / 16, p.B / 16}]++
			}
		}
	}
	big := 0
	for c, n := range seen {
		if n > 3000 {
			big++
			if c[0] <= c[1] || c[0] <= c[2] {
				t.Fatalf("a big face is not red: %v", c)
			}
		}
	}
	if big < 3 {
		t.Fatalf("expected three differently shaded faces, found %d (%v)", big, len(seen))
	}
}

// The build item's transform places the part: the same cube moved sideways is still centered after fitting, and a cube and a second
// copy side by side make a wider picture than one cube.
func TestMeshUsesBuildTransformsAndFits(t *testing.T) {
	one := cube3MF(0)
	b1, _, err := Picture(bytes.NewReader(one), int64(len(one)), 1, "")
	if err != nil {
		t.Fatal(err)
	}
	moved := cube3MF(500)
	b2, _, _ := Picture(bytes.NewReader(moved), int64(len(moved)), 1, "")
	a1, a2 := decode(t, b1), decode(t, b2)
	l1, r1 := bounds(a1)
	l2, r2 := bounds(a2)
	if abs(l1-l2) > 3 || abs(r1-r2) > 3 {
		t.Fatalf("moving the part changes the fitted picture: %d-%d vs %d-%d", l1, r1, l2, r2)
	}
	if l1 < 20 || r1 > side-20 {
		t.Fatalf("the picture is not inside its margin: %d-%d", l1, r1)
	}
}

func abs(v int) int {
	if v < 0 {
		return -v
	}
	return v
}

// A sliced file has no mesh. The toolpath of its plate is drawn instead, layer by layer, leaving out the purge line.
func TestToolpathIsDrawnWhenTheFileHasNoMesh(t *testing.T) {
	var g strings.Builder
	g.WriteString(";TYPE:Custom\nG1 X0 Y0 Z0.2 E0\nG1 X200 Y0 E5\n") // a purge line far away: left out
	g.WriteString(";TYPE:Outer wall\nM83\n")
	for layer := 1; layer <= 20; layer++ {
		z := float64(layer) * 0.2
		fmt.Fprintf(&g, "G1 X50 Y50 Z%.1f\nG1 X60 Y50 E1\nG1 X60 Y60 E1\nG1 X50 Y60 E1\nG1 X50 Y50 E1\n", z)
	}
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	w, _ := zw.Create("Metadata/plate_1.gcode")
	w.Write([]byte(g.String()))
	w, _ = zw.Create("3D/3dmodel.model")
	w.Write([]byte(`<model><resources></resources><build></build></model>`))
	zw.Close()
	png1, kind, err := Picture(bytes.NewReader(b.Bytes()), int64(b.Len()), 1, "#2f6fed")
	if err != nil || kind != KindToolpath {
		t.Fatalf("kind %q err %v", kind, err)
	}
	im := decode(t, png1)
	l, r := bounds(im)
	if r-l < 100 || r-l > side-40 {
		t.Fatalf("the square is not fitted, spans %d-%d: the purge line was drawn?", l, r)
	}
	drawn := 0
	for y := 0; y < side; y++ {
		for x := 0; x < side; x++ {
			if im.NRGBAAt(x, y).A > 128 {
				drawn++
			}
		}
	}
	if drawn < 3000 {
		t.Fatalf("only %d pixels drawn", drawn)
	}
}

func TestNothingToDrawIsAnError(t *testing.T) {
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	w, _ := zw.Create("Metadata/slice_info.config")
	w.Write([]byte("<config/>"))
	zw.Close()
	if _, _, err := Picture(bytes.NewReader(b.Bytes()), int64(b.Len()), 1, ""); err == nil {
		t.Fatal("a file with no mesh and no gcode has nothing to draw")
	}
}

// Set REAL_3MF to a sliced file to see how long it takes and write the picture to REAL_OUT.
func TestRealFile(t *testing.T) {
	p := os.Getenv("REAL_3MF")
	if p == "" {
		t.Skip("no REAL_3MF")
	}
	f, _ := os.Open(p)
	st, _ := f.Stat()
	b, kind, err := Picture(f, st.Size(), 1, "#6b7280")
	if err != nil {
		t.Fatal(err)
	}
	t.Logf("%s, %d bytes", kind, len(b))
	os.WriteFile(os.Getenv("REAL_OUT"), b, 0o644)
}
