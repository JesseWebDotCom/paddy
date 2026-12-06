package main

import (
	"encoding/binary"
	"fmt"
	"image/png"
	"os"
	"path/filepath"
	"strings"
)

// writeThumbs reads the plate pictures in src and writes, for each, the picture as the Tab5 holds it after the server has
// shrunk it to 256 px (a box average, as internal/server/thumbjpeg.go does): "PDYT", width and height (16 bits each,
// little endian), then the pixels as RGB565. The host simulator (tab5/sim) shows these in its picture card.
func writeThumbs(src, dst string) error {
	if err := os.MkdirAll(dst, 0o755); err != nil {
		return err
	}
	files, _ := filepath.Glob(filepath.Join(src, "*.png"))
	if len(files) == 0 {
		return fmt.Errorf("no plate pictures in %s", src)
	}
	for _, f := range files {
		fh, err := os.Open(f)
		if err != nil {
			return err
		}
		img, err := png.Decode(fh)
		fh.Close()
		if err != nil {
			return fmt.Errorf("%s: %v", f, err)
		}
		const max = 256
		sb := img.Bounds()
		w, h := sb.Dx(), sb.Dy()
		if w >= h {
			h, w = h*max/w, max
		} else {
			w, h = w*max/h, max
		}
		out := make([]byte, 8, 8+w*h*2)
		copy(out, "PDYT")
		binary.LittleEndian.PutUint16(out[4:], uint16(w))
		binary.LittleEndian.PutUint16(out[6:], uint16(h))
		for y := 0; y < h; y++ {
			y0, y1 := sb.Min.Y+y*sb.Dy()/h, sb.Min.Y+(y+1)*sb.Dy()/h
			for x := 0; x < w; x++ {
				x0, x1 := sb.Min.X+x*sb.Dx()/w, sb.Min.X+(x+1)*sb.Dx()/w
				var r, g, b, n uint32
				for yy := y0; yy < y1; yy++ {
					for xx := x0; xx < x1; xx++ {
						cr, cg, cb, _ := img.At(xx, yy).RGBA()
						r, g, b, n = r+cr>>8, g+cg>>8, b+cb>>8, n+1
					}
				}
				r, g, b = r/n, g/n, b/n
				v := uint16(r>>3)<<11 | uint16(g>>2)<<5 | uint16(b>>3)
				out = binary.LittleEndian.AppendUint16(out, v)
			}
		}
		name := strings.TrimSuffix(filepath.Base(f), ".png") + ".thumb"
		if err := os.WriteFile(filepath.Join(dst, name), out, 0o644); err != nil {
			return err
		}
	}
	return nil
}
