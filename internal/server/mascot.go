package server

import (
	"bytes"
	"embed"
	"encoding/binary"
	"image"
	_ "image/png"
	"net/http"
	"regexp"
	"strconv"
	"strings"
	"sync"
)

// The mascot poses for the Tab5. The Tab5's app is nearly as big as its update slot, so the poses are not built into its
// firmware: it asks for one when a screen needs it (GET /api/mascot/<state>), keeps it in memory until it restarts, and shows
// the small mascot that is in its firmware until the pose arrives or when the server has none.
//
// The answer is raw picture data in the layout LVGL 9 calls LV_COLOR_FORMAT_RGB565A8, behind an 8 byte header:
//
//	offset  size  content
//	0       4     magic "PDYP"
//	4       2     width in pixels, little endian (always PoseBox)
//	6       2     height in pixels, little endian (always PoseBox)
//	8       2*w*h the color plane: RGB565, one little endian 16 bit value per pixel (red in the top 5 bits), rows of w pixels
//	...     w*h   the alpha plane: one byte per pixel, rows of w bytes (0 transparent, 255 opaque)
//
// The color is not premultiplied. The picture is PoseBox x PoseBox pixels: the pose keeps its proportions and sits in the
// middle of that square, the rest is transparent. The Tab5 points an lv_image_dsc_t at the bytes after the header
// (header.cf = LV_COLOR_FORMAT_RGB565A8, stride = 2 * width). The total is 8 + 3*w*h bytes.
//
// The PNGs in poses/ are built from brand/poses by tools/mkmascot.py (go:embed needs them inside this package).

// PoseBox is the width and height of every pose picture the Tab5 receives.
const PoseBox = 256

// PoseMagic starts every pose picture.
const PoseMagic = "PDYP"

//go:embed poses/*.png
var poseFS embed.FS

var (
	poseMu    sync.Mutex
	poseCache = map[string][]byte{} // state -> converted picture, kept for the life of the server
	poseName  = regexp.MustCompile(`^[a-z][a-z-]{0,30}$`)
)

// PoseStates lists the states that have a pose, sorted.
func PoseStates() []string {
	ents, _ := poseFS.ReadDir("poses")
	var out []string
	for _, e := range ents {
		if n := strings.TrimSuffix(e.Name(), ".png"); n != e.Name() {
			out = append(out, n)
		}
	}
	return out
}

// PoseBinary returns the Tab5 picture for a state ("ready", "offline", ...) in the format described above, or false when
// there is no such pose. The answer is converted once and kept in memory.
func PoseBinary(state string) ([]byte, bool) {
	if !poseName.MatchString(state) {
		return nil, false
	}
	poseMu.Lock()
	defer poseMu.Unlock()
	if b, ok := poseCache[state]; ok {
		return b, true
	}
	raw, err := poseFS.ReadFile("poses/" + state + ".png")
	if err != nil {
		return nil, false
	}
	src, _, err := image.Decode(bytes.NewReader(raw))
	if err != nil {
		return nil, false
	}
	b := poseToRGB565A8(src, PoseBox)
	poseCache[state] = b
	return b, true
}

// poseToRGB565A8 shrinks src to fit a box x box square (proportions kept, centered, never enlarged beyond the box) and
// writes it as the header, the RGB565 plane and the A8 plane.
func poseToRGB565A8(src image.Image, box int) []byte {
	sb := src.Bounds()
	sw, sh := sb.Dx(), sb.Dy()
	w, h := box, box
	if sw >= sh {
		h = max(1, sh*box/sw)
	} else {
		w = max(1, sw*box/sh)
	}
	ox, oy := (box-w)/2, (box-h)/2
	out := make([]byte, 8+3*box*box)
	copy(out, PoseMagic)
	binary.LittleEndian.PutUint16(out[4:], uint16(box))
	binary.LittleEndian.PutUint16(out[6:], uint16(box))
	rgb := out[8 : 8+2*box*box]
	alpha := out[8+2*box*box:]
	for y := 0; y < h; y++ {
		y0, y1 := sb.Min.Y+y*sh/h, sb.Min.Y+(y+1)*sh/h
		if y1 <= y0 {
			y1 = y0 + 1
		}
		for x := 0; x < w; x++ {
			x0, x1 := sb.Min.X+x*sw/w, sb.Min.X+(x+1)*sw/w
			if x1 <= x0 {
				x1 = x0 + 1
			}
			// box average of the premultiplied pixels, then back to straight color
			var r, g, bl, a, n uint64
			for yy := y0; yy < y1; yy++ {
				for xx := x0; xx < x1; xx++ {
					cr, cg, cb, ca := src.At(xx, yy).RGBA()
					r, g, bl, a, n = r+uint64(cr), g+uint64(cg), bl+uint64(cb), a+uint64(ca), n+1
				}
			}
			r, g, bl, a = r/n, g/n, bl/n, a/n
			var r8, g8, b8 uint64
			if a > 0 {
				r8, g8, b8 = min(255, r*255/a), min(255, g*255/a), min(255, bl*255/a)
			}
			i := (y+oy)*box + x + ox
			v := uint16(r8>>3)<<11 | uint16(g8>>2)<<5 | uint16(b8>>3)
			binary.LittleEndian.PutUint16(rgb[2*i:], v)
			a8 := a >> 8
			if a8 >= 250 { // the palette PNGs hold 254 where the art is solid; solid stays solid
				a8 = 255
			}
			alpha[i] = uint8(a8)
		}
	}
	return out
}

// mascot answers GET /api/mascot/<state> with the pose picture, or 404 when the server has no pose for that state.
func (s *Server) mascot(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodGet && r.Method != http.MethodHead {
		http.Error(w, "GET only", http.StatusMethodNotAllowed)
		return
	}
	b, ok := PoseBinary(strings.TrimPrefix(r.URL.Path, "/api/mascot/"))
	if !ok {
		http.NotFound(w, r)
		return
	}
	w.Header().Set("Content-Type", "application/octet-stream")
	w.Header().Set("Cache-Control", "private, max-age=86400")
	w.Header().Set("Content-Length", strconv.Itoa(len(b)))
	if r.Method == http.MethodGet {
		w.Write(b)
	}
}
