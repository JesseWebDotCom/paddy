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
	if r>>8 < 64 || r>>8 > 84 || g>>8 < 69 || g>>8 > 89 || bl>>8 < 75 || bl>>8 > 95 {
		t.Fatalf("transparent area should be the grey plate (74 78 85), got %d %d %d", r>>8, g>>8, bl>>8)
	}
}

// A tiny file can claim a huge picture. It is refused before any pixel is decoded.
func TestPngToJPEGRefusesHugePictures(t *testing.T) {
	im := image.NewGray(image.Rect(0, 0, 5000, 5000)) // compresses to a few KB
	var b bytes.Buffer
	png.Encode(&b, im)
	if b.Len() > 200<<10 {
		t.Fatalf("test picture is %d bytes, wanted a small file", b.Len())
	}
	if _, err := pngToJPEG(b.Bytes(), 128); err == nil {
		t.Fatal("a 5000 x 5000 picture was decoded")
	}
}

// Shrinking a large picture to a few pixels adds up millions of values per output pixel; the sums must not wrap.
func TestPngToJPEGLargeAreaAverageDoesNotWrap(t *testing.T) {
	im := image.NewNRGBA(image.Rect(0, 0, 2048, 2048))
	for i := range im.Pix {
		im.Pix[i] = 255 // opaque white
	}
	var b bytes.Buffer
	png.Encode(&b, im)
	j, err := pngToJPEG(b.Bytes(), 1)
	if err != nil {
		t.Fatal(err)
	}
	out, err := jpeg.Decode(bytes.NewReader(j))
	if err != nil {
		t.Fatal(err)
	}
	r, g, bl, _ := out.At(0, 0).RGBA()
	if r>>8 < 240 || g>>8 < 240 || bl>>8 < 240 {
		t.Fatalf("white shrank to %d %d %d", r>>8, g>>8, bl>>8)
	}
}
