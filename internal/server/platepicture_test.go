package server

import (
	"archive/zip"
	"bytes"
	"image"
	"image/color"
	"image/jpeg"
	"image/png"
	"net/http/httptest"
	"os"
	"testing"
)

// benchyLikePicture draws a recognizable plate picture (grey plate, red hull, blue cabin, yellow stack) so a test can tell
// the real picture from a generic one by its colors at known places.
func benchyLikePicture() []byte {
	im := image.NewRGBA(image.Rect(0, 0, 512, 384))
	fill := func(r image.Rectangle, c color.RGBA) {
		for y := r.Min.Y; y < r.Max.Y; y++ {
			for x := r.Min.X; x < r.Max.X; x++ {
				im.SetRGBA(x, y, c)
			}
		}
	}
	fill(im.Bounds(), color.RGBA{200, 200, 200, 255})
	fill(image.Rect(96, 220, 416, 300), color.RGBA{220, 30, 30, 255})  // hull
	fill(image.Rect(200, 140, 330, 220), color.RGBA{30, 60, 220, 255}) // cabin
	fill(image.Rect(250, 80, 290, 140), color.RGBA{240, 220, 20, 255}) // stack
	var b bytes.Buffer
	png.Encode(&b, im)
	return b.Bytes()
}

func threeMFWith(picture []byte) []byte {
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	w, _ := zw.Create("Metadata/slice_info.config")
	w.Write([]byte(`<config><plate><metadata key="index" value="1"/><metadata key="prediction" value="3600"/>
<object identify_id="1" name="Benchy"/><filament id="1" type="PLA" color="#dc1e1e" used_g="10" used_m="3"/></plate></config>`))
	w, _ = zw.Create("Metadata/plate_1.gcode")
	w.Write([]byte("G1"))
	if picture != nil {
		w, _ = zw.Create("Metadata/plate_1.png")
		w.Write(picture)
	}
	zw.Close()
	return b.Bytes()
}

func near(c color.Color, r, g, b uint32) bool {
	cr, cg, cb, _ := c.RGBA()
	d := func(a, b uint32) bool {
		a >>= 8
		if a > b {
			return a-b < 40
		}
		return b-a < 40
	}
	return d(cr, r) && d(cg, g) && d(cb, b)
}

// The Tab5 asks /api/library/thumb with fmt=jpg. A file with a plate picture must answer with a JPEG of that very picture; a file
// without one must answer 404 (the screens then show no picture, never a stand-in).
func TestTheTab5GetsTheRealPlatePicture(t *testing.T) {
	e := newEnv(t)
	if code, out := e.upload(t, "Benchy.gcode.3mf", threeMFWith(benchyLikePicture())); code != 200 {
		t.Fatalf("upload: %d %s", code, out)
	}
	if code, out := e.upload(t, "NoPic.gcode.3mf", threeMFWith(nil)); code != 200 {
		t.Fatalf("upload: %d %s", code, out)
	}

	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/library/thumb?name=Benchy.gcode.3mf&plate=1&fmt=jpg&w=256", nil))
	if w.Code != 200 || w.Header().Get("Content-Type") != "image/jpeg" {
		t.Fatalf("a JPEG comes back: %d %s", w.Code, w.Header().Get("Content-Type"))
	}
	im, err := jpeg.Decode(bytes.NewReader(w.Body.Bytes()))
	if err != nil {
		t.Fatal(err)
	}
	if b := im.Bounds(); b.Dx() != 256 || b.Dy() != 192 {
		t.Fatalf("scaled to fit 256, got %v", b)
	}
	// the colors of the real picture at the same places, halved
	for _, c := range []struct {
		name    string
		x, y    int
		r, g, b uint32
	}{{"plate", 10, 10, 200, 200, 200}, {"hull", 128, 130, 220, 30, 30}, {"cabin", 130, 90, 30, 60, 220}, {"stack", 135, 55, 240, 220, 20}} {
		if !near(im.At(c.x, c.y), c.r, c.g, c.b) {
			t.Errorf("%s at %d,%d is %v, not the picture inside the file", c.name, c.x, c.y, im.At(c.x, c.y))
		}
	}
	if p := os.Getenv("PADDY_DUMP_THUMB"); p != "" { // for the simulator screenshot: write what the Tab5 would have downloaded
		os.WriteFile(p, w.Body.Bytes(), 0o644)
	}

	// the job name the printer reports has no extension: the same picture
	w2 := httptest.NewRecorder()
	e.h.ServeHTTP(w2, httptest.NewRequest("GET", "/api/library/thumb?name=Benchy&plate=1&fmt=jpg&w=256", nil))
	if w2.Code != 200 || !bytes.Equal(w2.Body.Bytes(), w.Body.Bytes()) {
		t.Fatalf("the job name finds the same picture: %d", w2.Code)
	}

	// a file with no picture: no stand-in
	w3 := httptest.NewRecorder()
	e.h.ServeHTTP(w3, httptest.NewRequest("GET", "/api/library/thumb?name=NoPic.gcode.3mf&plate=1&fmt=jpg&w=256", nil))
	if w3.Code != 404 {
		t.Fatalf("no picture in the file means 404, got %d", w3.Code)
	}
}
