package demo

import (
	"bytes"
	"image/png"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

// Every demo file carries a real drawn plate picture (shaded models on a plate), never a flat shape, and the
// boxes Skip objects draws sit inside it.
func TestDemoPlatePicturesAreDrawn(t *testing.T) {
	var all []plateDef
	for _, f := range demoFiles {
		all = append(all, f.Plates...)
	}
	for _, f := range demoOther {
		all = append(all, f.Plates...)
	}
	all = append(all, plateDef{1500, 6.2, [][3]string{{"PLA", "1F74FF", "6.2"}}, []objDef{{601, "Cube"}}, "cube"})
	for _, p := range all {
		data := threeMF([]plateDef{p})
		pic, err := threemf.Thumbnail(data, 1)
		if err != nil {
			t.Fatalf("%s: %v", p.Scene, err)
		}
		img, err := png.Decode(bytes.NewReader(pic))
		if err != nil {
			t.Fatalf("%s: %v", p.Scene, err)
		}
		b := img.Bounds()
		if b.Dx() != 512 || b.Dy() != 384 {
			t.Errorf("%s: picture is %dx%d, want 512x384", p.Scene, b.Dx(), b.Dy())
		}
		colors := map[[3]uint32]int{}
		for y := 0; y < b.Dy(); y += 2 {
			for x := 0; x < b.Dx(); x += 2 {
				r, g, bl, _ := img.At(x, y).RGBA()
				colors[[3]uint32{r, g, bl}]++
			}
		}
		if len(colors) < 40 {
			t.Errorf("%s: only %d distinct colors, this looks like a flat shape", p.Scene, len(colors))
		}
		if len(pic) < 8000 || len(pic) > 60000 {
			t.Errorf("%s: picture is %d bytes", p.Scene, len(pic))
		}
		_, boxes := scenePicture(p.Scene, len(p.Objs))
		for i, bx := range boxes[:len(p.Objs)] {
			if bx[0] < -4 || bx[1] < -4 || bx[2] > 516 || bx[3] > 388 || bx[2]-bx[0] < 20 || bx[3]-bx[1] < 20 {
				t.Errorf("%s object %d: box %v does not fit the picture", p.Scene, i, bx)
			}
		}
	}
}
