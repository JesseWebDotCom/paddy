package server

import (
	"bytes"
	"image"
	"image/color"
	"image/jpeg"
	"image/png"
	"testing"
)

func TestPngToJPEGShrinksAndFlattens(t *testing.T) {
	im := image.NewNRGBA(image.Rect(0, 0, 512, 256)) // fully transparent
	im.Set(10, 10, color.NRGBA{255, 0, 0, 255})
	var b bytes.Buffer
	png.Encode(&b, im)
	j, err := pngToJPEG(b.Bytes(), 128)
	if err != nil {
		t.Fatal(err)
	}
	out, err := jpeg.Decode(bytes.NewReader(j))
	if err != nil {
		t.Fatal(err)
	}
	if out.Bounds().Dx() != 128 || out.Bounds().Dy() != 64 {
		t.Fatalf("size %v", out.Bounds())
	}
	r, g, bl, _ := out.At(100, 50).RGBA()
	if r>>8 > 40 || g>>8 > 40 || bl>>8 > 40 || r>>8 < 10 {
		t.Fatalf("transparent area should be the dark plate, got %d %d %d", r>>8, g>>8, bl>>8)
	}
}
