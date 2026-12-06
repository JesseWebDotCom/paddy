package server

import (
	"archive/zip"
	"bytes"
	"fmt"
	"image"
	"image/color"
	"image/jpeg"
	"image/png"
	"net/http"
	"net/http/httptest"
	"strings"
	"sync/atomic"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/mwcover"
)

// threeMF builds a 3MF from named parts.
func threeMF(parts map[string][]byte) []byte {
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	for n, d := range parts {
		w, _ := zw.Create(n)
		w.Write(d)
	}
	zw.Close()
	return b.Bytes()
}

func cubeModel(extra string) []byte {
	var m strings.Builder
	m.WriteString(`<model>` + extra + `<resources><object id="1"><mesh><vertices>`)
	for _, v := range [][3]int{{0, 0, 0}, {10, 0, 0}, {10, 10, 0}, {0, 10, 0}, {0, 0, 10}, {10, 0, 10}, {10, 10, 10}, {0, 10, 10}} {
		fmt.Fprintf(&m, `<vertex x="%d" y="%d" z="%d"/>`, v[0], v[1], v[2])
	}
	m.WriteString(`</vertices><triangles>`)
	for _, t := range [][3]int{{0, 2, 1}, {0, 3, 2}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}} {
		fmt.Fprintf(&m, `<triangle v1="%d" v2="%d" v3="%d"/>`, t[0], t[1], t[2])
	}
	m.WriteString(`</triangles></mesh></object></resources><build><item objectid="1"/></build></model>`)
	return []byte(m.String())
}

const sliceCfg = `<config><plate><metadata key="index" value="1"/><filament id="1" type="PLA" color="#dc1e1e" used_g="5" used_m="1"/></plate></config>`

func blankPNG() []byte {
	var b bytes.Buffer
	png.Encode(&b, image.NewNRGBA(image.Rect(0, 0, 128, 128))) // fully see-through
	return b.Bytes()
}

func get(e *env, path string) *httptest.ResponseRecorder {
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", path, nil))
	return w
}

// The ladder: the file's own picture, then MakerWorld's cover, then a picture drawn from the file, then nothing.
func TestPictureLadder(t *testing.T) {
	// a stand-in for the design service and its picture host
	var hits int32
	cover := image.NewNRGBA(image.Rect(0, 0, 200, 200))
	for y := 0; y < 200; y++ {
		for x := 0; x < 200; x++ {
			cover.SetNRGBA(x, y, color.NRGBA{20, 200, 60, 255}) // a green cover
		}
	}
	var coverPNG bytes.Buffer
	png.Encode(&coverPNG, cover)
	var srv *httptest.Server
	srv = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		atomic.AddInt32(&hits, 1)
		if strings.HasSuffix(r.URL.Path, "/777") {
			fmt.Fprintf(w, `{"id":777,"coverUrl":"%s/cover.png"}`, srv.URL)
			return
		}
		if r.URL.Path == "/cover.png" {
			w.Header().Set("Content-Type", "image/png")
			w.Write(coverPNG.Bytes())
			return
		}
		http.NotFound(w, r)
	}))
	defer srv.Close()
	old := mwcover.APIBase
	mwcover.APIBase = srv.URL + "/design/"
	defer func() { mwcover.APIBase = old }()

	e := newEnv(t)
	e.s.SetPictureCache(t.TempDir())
	mw := `<metadata name="DesignModelId">US1</metadata><metadata name="Description">&lt;a href="https://makerworld.com/en/models/777-cube"&gt;x&lt;/a&gt;</metadata>`
	files := map[string][]byte{
		"WithPicture.gcode.3mf":   threeMF(map[string][]byte{"Metadata/slice_info.config": []byte(sliceCfg), "Metadata/plate_1.png": benchyLikePicture(), "3D/3dmodel.model": cubeModel(mw)}),
		"BlankPicture.gcode.3mf":  threeMF(map[string][]byte{"Metadata/slice_info.config": []byte(sliceCfg), "Metadata/plate_1.png": blankPNG(), "3D/3dmodel.model": cubeModel(mw)}),
		"CubeNoPicture.gcode.3mf": threeMF(map[string][]byte{"Metadata/slice_info.config": []byte(sliceCfg), "3D/3dmodel.model": cubeModel("")}),
		"NothingToShow.gcode.3mf": threeMF(map[string][]byte{"Metadata/slice_info.config": []byte(sliceCfg)}),
		"MWNoMeshNoPic.gcode.3mf": threeMF(map[string][]byte{"Metadata/slice_info.config": []byte(sliceCfg), "3D/3dmodel.model": []byte(`<model>` + strings.ReplaceAll(mw, "777", "999") + `<resources></resources></model>`)}),
	}
	for n, d := range files {
		if code, out := e.upload(t, n, d); code != 200 {
			t.Fatalf("upload %s: %d %s", n, code, out)
		}
	}
	rung := func(name string) (string, *httptest.ResponseRecorder) {
		w := get(e, "/api/library/thumb?name="+strings.ReplaceAll(name, " ", "%20")+"&plate=1&fmt=jpg&w=256")
		return w.Header().Get("X-Paddy-Picture"), w
	}
	centre := func(w *httptest.ResponseRecorder) color.Color {
		im, err := jpeg.Decode(bytes.NewReader(w.Body.Bytes()))
		if err != nil {
			t.Fatal(err)
		}
		b := im.Bounds()
		return im.At(b.Dx()/2, b.Dy()/2)
	}

	// 1: the file's own picture wins, even when MakerWorld and a mesh are available
	if r, w := rung("WithPicture.gcode.3mf"); r != "file" || w.Code != 200 {
		t.Fatalf("own picture: rung %q code %d", r, w.Code)
	}
	if n := atomic.LoadInt32(&hits); n != 0 {
		t.Fatalf("MakerWorld was asked (%d) although the file had its own picture", n)
	}

	// 2: a blank own picture is passed over; the cover is used, once, and then comes from disk
	r, w := rung("BlankPicture.gcode.3mf")
	if r != "makerworld" || !near(centre(w), 20, 200, 60) {
		t.Fatalf("blank picture with a MakerWorld model: rung %q centre %v", r, centre(w))
	}
	first := atomic.LoadInt32(&hits)
	if first != 2 { // the design record and the cover
		t.Fatalf("expected 2 requests to MakerWorld, got %d", first)
	}
	e.s.thumbs = nil
	if r, _ := rung("BlankPicture.gcode.3mf"); r != "makerworld" || atomic.LoadInt32(&hits) != first {
		t.Fatalf("the second look must come from the disk: rung %q, requests %d", r, atomic.LoadInt32(&hits))
	}

	// the owner's switch: off means MakerWorld is never asked, and the drawn picture takes over
	set := e.s.jobs.Settings.Get()
	set.MWPics = false
	e.s.jobs.Settings.Set(set)
	e.s.thumbs = nil
	before := atomic.LoadInt32(&hits)
	if r, _ := rung("BlankPicture.gcode.3mf"); r != "render" {
		t.Fatalf("lookup off: rung %q, want render", r)
	}
	// the cover is on disk now, and off means off: nothing is asked and nothing is read from the lookup
	if atomic.LoadInt32(&hits) != before {
		t.Fatal("the lookup is off but MakerWorld was asked")
	}
	set.MWPics = true
	e.s.jobs.Settings.Set(set)

	// 3: no picture and no MakerWorld id: drawn from the mesh, in the filament's red
	e.s.thumbs = nil
	r, w = rung("CubeNoPicture.gcode.3mf")
	if r != "render" || w.Code != 200 {
		t.Fatalf("mesh: rung %q code %d", r, w.Code)
	}
	if !redder(centre(w)) {
		t.Fatalf("the drawn cube should be filament red, centre %v", centre(w))
	}

	// MakerWorld knows no such design (404) and the file has no mesh: nothing at all, and the miss is remembered
	if rg, w := rung("MWNoMeshNoPic.gcode.3mf"); w.Code != 404 {
		t.Logf("rung %q", rg)
		t.Fatalf("a model MakerWorld does not have, and no mesh, should 404, got %d", w.Code)
	}
	asked := atomic.LoadInt32(&hits)
	rung("MWNoMeshNoPic.gcode.3mf")
	if atomic.LoadInt32(&hits) != asked {
		t.Fatal("a miss must not be asked again straight away")
	}

	// 4: nothing to show: 404, never a made-up picture
	if _, w := rung("NothingToShow.gcode.3mf"); w.Code != 404 {
		t.Fatalf("a file with no picture and no model should 404, got %d", w.Code)
	}
}

func redder(c color.Color) bool {
	r, g, b, _ := c.RGBA()
	return r > g+0x3000 && r > b+0x3000
}
