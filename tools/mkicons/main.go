// Command mkicons draws the Paddy app icons into web/icons from the mascot PNG.
//
//	go run ./tools/mkicons [-src brand/Paddy-Touchscreen-Mascot-1024.png]
//
// The mascot is cropped, scaled and placed on the brand background. It is never redrawn. If a new mascot file
// arrives, run this and tools/mkmascot.py again with its path.
package main

import (
	"flag"
	"image"
	"image/color"
	"image/draw"
	"image/png"
	"math"
	"os"
)

var navy = color.RGBA{0x12, 0x21, 0x44, 255}

// crop returns the part of img that has any ink in it.
func crop(img image.Image) *image.NRGBA {
	b := img.Bounds()
	minx, miny, maxx, maxy := b.Max.X, b.Max.Y, b.Min.X, b.Min.Y
	for y := b.Min.Y; y < b.Max.Y; y++ {
		for x := b.Min.X; x < b.Max.X; x++ {
			if _, _, _, a := img.At(x, y).RGBA(); a > 0 {
				minx, miny = min(minx, x), min(miny, y)
				maxx, maxy = max(maxx, x+1), max(maxy, y+1)
			}
		}
	}
	out := image.NewNRGBA(image.Rect(0, 0, maxx-minx, maxy-miny))
	draw.Draw(out, out.Bounds(), img, image.Pt(minx, miny), draw.Src)
	return out
}

// scale resizes by area averaging in premultiplied colour, which stays sharp and has no dark fringe.
func scale(src *image.NRGBA, w int) *image.RGBA {
	h := int(math.Round(float64(src.Bounds().Dy()) * float64(w) / float64(src.Bounds().Dx())))
	out := image.NewRGBA(image.Rect(0, 0, w, h))
	sx, sy := float64(src.Bounds().Dx())/float64(w), float64(src.Bounds().Dy())/float64(h)
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			x0, x1, y0, y1 := float64(x)*sx, float64(x+1)*sx, float64(y)*sy, float64(y+1)*sy
			var r, g, b, a, wt float64
			for yy := int(y0); float64(yy) < y1 && yy < src.Bounds().Dy(); yy++ {
				for xx := int(x0); float64(xx) < x1 && xx < src.Bounds().Dx(); xx++ {
					fw := (math.Min(x1, float64(xx+1)) - math.Max(x0, float64(xx))) * (math.Min(y1, float64(yy+1)) - math.Max(y0, float64(yy)))
					c := src.NRGBAAt(xx, yy)
					al := float64(c.A) / 255 * fw
					r, g, b, a, wt = r+float64(c.R)*al, g+float64(c.G)*al, b+float64(c.B)*al, a+al, wt+fw
				}
			}
			if a > 0 {
				out.SetRGBA(x, y, color.RGBA{uint8(r/wt + .5), uint8(g/wt + .5), uint8(b/wt + .5), uint8(a/wt*255 + .5)})
			}
		}
	}
	return out
}

// icon puts the mascot, width frac of the icon, on the navy brand background. A rounded square for the "any" icons,
// full bleed for the maskable and Apple ones (the system cuts their shape).
func icon(m *image.NRGBA, n int, frac float64, round bool) *image.RGBA {
	img := image.NewRGBA(image.Rect(0, 0, n, n))
	f := float64(n)
	rad := 0.22 * f
	for y := 0; y < n; y++ {
		for x := 0; x < n; x++ {
			dx := math.Max(math.Abs(float64(x)+.5-f/2)-(f/2-rad), 0)
			dy := math.Max(math.Abs(float64(y)+.5-f/2)-(f/2-rad), 0)
			if !round || math.Hypot(dx, dy) <= rad {
				img.SetRGBA(x, y, navy)
			}
		}
	}
	s := scale(m, int(math.Round(f*frac)))
	at := image.Pt((n-s.Bounds().Dx())/2, (n-s.Bounds().Dy())/2)
	draw.Draw(img, s.Bounds().Add(at), s, image.Point{}, draw.Over)
	return img
}

func save(name string, img image.Image) {
	f, err := os.Create(name)
	if err != nil {
		panic(err)
	}
	defer f.Close()
	if err := png.Encode(f, img); err != nil {
		panic(err)
	}
}

func main() {
	srcPath := flag.String("src", "brand/Paddy-Touchscreen-Mascot-1024.png", "the mascot PNG")
	flag.Parse()
	f, err := os.Open(*srcPath)
	if err != nil {
		panic(err)
	}
	src, err := png.Decode(f)
	f.Close()
	if err != nil {
		panic(err)
	}
	m := crop(src)
	os.MkdirAll("web/icons", 0o755)
	save("web/icons/icon-192.png", icon(m, 192, 0.84, true))
	save("web/icons/icon-512.png", icon(m, 512, 0.84, true))
	save("web/icons/maskable-512.png", icon(m, 512, 0.62, false)) // inside the 80% safe circle
	save("web/icons/apple-touch-icon.png", icon(m, 180, 0.78, false))
}
