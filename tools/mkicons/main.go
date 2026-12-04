// Command mkicons draws the Paddy app icons into web/icons. Run: go run ./tools/mkicons
package main

import (
	"image"
	"image/color"
	"image/png"
	"math"
	"os"
)

func draw(n int, maskable bool) *image.RGBA {
	img := image.NewRGBA(image.Rect(0, 0, n, n))
	bg := color.RGBA{0x10, 0x11, 0x14, 255}
	blue := color.RGBA{0x1f, 0x74, 0xff, 255}
	f := float64(n)
	rad := 0.22 * f
	if maskable {
		rad = 0
	}
	scale := 1.0
	if maskable {
		scale = 0.72 // keep the mark inside the safe zone
	}
	for y := 0; y < n; y++ {
		for x := 0; x < n; x++ {
			px, py := float64(x)+.5, float64(y)+.5
			// rounded square
			dx := math.Max(math.Abs(px-f/2)-(f/2-rad), 0)
			dy := math.Max(math.Abs(py-f/2)-(f/2-rad), 0)
			if math.Hypot(dx, dy) > rad {
				continue
			}
			c := bg
			// progress ring
			cx, cy := f/2, f/2
			r := 0.30 * f * scale
			w := 0.075 * f * scale
			d := math.Hypot(px-cx, py-cy)
			if math.Abs(d-r) < w/2 {
				ang := math.Atan2(py-cy, px-cx) + math.Pi/2
				if ang < 0 {
					ang += 2 * math.Pi
				}
				if ang < 2*math.Pi*0.72 {
					c = blue
				} else {
					c = color.RGBA{0x28, 0x2b, 0x31, 255}
				}
			}
			// center dot
			if d < 0.085*f*scale {
				c = color.RGBA{0xf5, 0xf6, 0xf8, 255}
			}
			img.SetRGBA(x, y, c)
		}
	}
	return img
}

func save(name string, img image.Image) {
	f, err := os.Create(name)
	if err != nil {
		panic(err)
	}
	defer f.Close()
	png.Encode(f, img)
}

func main() {
	os.MkdirAll("web/icons", 0o755)
	save("web/icons/icon-192.png", draw(192, false))
	save("web/icons/icon-512.png", draw(512, false))
	save("web/icons/maskable-512.png", draw(512, true))
	save("web/icons/apple-touch-icon.png", draw(180, true))
}
