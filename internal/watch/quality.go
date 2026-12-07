package watch

import (
	"bytes"
	"image"
	"image/jpeg"
)

// Frame quality: a cheap check before a picture is sent to the model. It looks only at the lower two thirds of the picture, where the build plate and
// the part are: the toolhead and the gantry at the top are normally blurred while they move, so they never count (and never cause a retake).
// Sharpness is the variance of the Laplacian over the grayscale of that area (a flat or smeared picture scores near zero, a sharp one far higher);
// brightness is its mean, 0 to 255.
const (
	SharpMin = 8.0  // under this the whole area is smeared or flat: the part cannot be judged
	DarkMean = 22.0 // under this the area is too dark to judge
)

// Quality says how sharp and how bright the part area of a JPEG is.
func Quality(jpg []byte) (sharp, mean float64, err error) {
	img, err := jpeg.Decode(bytes.NewReader(jpg))
	if err != nil {
		return 0, 0, err
	}
	b := img.Bounds()
	y0 := b.Min.Y + (b.Dy() / 3) // the lower two thirds
	w, h := b.Dx(), b.Max.Y-y0
	if w < 3 || h < 3 {
		return 0, 0, nil
	}
	g := make([]float64, w*h)
	var sum float64
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			r, gg, bb, _ := img.At(b.Min.X+x, y0+y).RGBA()
			l := (0.299*float64(r) + 0.587*float64(gg) + 0.114*float64(bb)) / 257
			g[y*w+x] = l
			sum += l
		}
	}
	mean = sum / float64(w*h)
	var s, s2 float64
	n := 0
	for y := 1; y < h-1; y++ {
		for x := 1; x < w-1; x++ {
			lap := 4*g[y*w+x] - g[y*w+x-1] - g[y*w+x+1] - g[(y-1)*w+x] - g[(y+1)*w+x]
			s += lap
			s2 += lap * lap
			n++
		}
	}
	m := s / float64(n)
	return s2/float64(n) - m*m, mean, nil
}

var _ = image.Rect
