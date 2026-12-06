package server

import (
	"bytes"
	"image"
	"image/png"
	"testing"
)

func TestThumbJPEGIsCached(t *testing.T) {
	var buf bytes.Buffer
	png.Encode(&buf, image.NewRGBA(image.Rect(0, 0, 64, 64)))
	s := &Server{}
	a, err := s.thumbJPEG(buf.Bytes(), "Benchy.gcode.3mf", 1, 32)
	if err != nil || len(a) < 4 || a[0] != 0xff || a[1] != 0xd8 {
		t.Fatalf("a JPEG comes back: %v", err)
	}
	b, _ := s.thumbJPEG(buf.Bytes(), "Benchy.gcode.3mf", 1, 32)
	if &a[0] != &b[0] {
		t.Fatal("the second ask answers from the cache")
	}
}
