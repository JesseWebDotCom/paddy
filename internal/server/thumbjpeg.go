package server

import (
	"bytes"
	"image"
	"image/color"
	"image/draw"
	"image/jpeg"
	_ "image/png"
)

// pngToJPEG flattens a plate picture onto the dark plate color and shrinks it to fit max pixels (0 keeps the size),
// as a JPEG the Tab5's hardware decoder reads.
func pngToJPEG(b []byte, max int) ([]byte, error) {
	src, _, err := image.Decode(bytes.NewReader(b))
	if err != nil {
		return nil, err
	}
	sb := src.Bounds()
	w, h := sb.Dx(), sb.Dy()
	if max > 0 && (w > max || h > max) {
		if w >= h {
			h, w = h*max/w, max
		} else {
			w, h = w*max/h, max
		}
	}
	if w < 1 {
		w = 1
	}
	if h < 1 {
		h = 1
	}
	dst := image.NewRGBA(image.Rect(0, 0, w, h))
	draw.Draw(dst, dst.Bounds(), image.NewUniform(color.RGBA{0x15, 0x17, 0x1a, 0xff}), image.Point{}, draw.Src)
	// box average: every output pixel is the mean of the source pixels it covers, composited over the plate color
	for y := 0; y < h; y++ {
		y0, y1 := sb.Min.Y+y*sb.Dy()/h, sb.Min.Y+(y+1)*sb.Dy()/h
		if y1 <= y0 {
			y1 = y0 + 1
		}
		for x := 0; x < w; x++ {
			x0, x1 := sb.Min.X+x*sb.Dx()/w, sb.Min.X+(x+1)*sb.Dx()/w
			if x1 <= x0 {
				x1 = x0 + 1
			}
			var r, g, bl, a, n uint32
			for yy := y0; yy < y1; yy++ {
				for xx := x0; xx < x1; xx++ {
					cr, cg, cb, ca := src.At(xx, yy).RGBA() // premultiplied
					r, g, bl, a, n = r+cr, g+cg, bl+cb, a+ca, n+1
				}
			}
			r, g, bl, a = r/n, g/n, bl/n, a/n
			bg := dst.RGBAAt(x, y)
			inv := 0xffff - a
			dst.SetRGBA(x, y, color.RGBA{
				uint8((r + uint32(bg.R)*257*inv/0xffff) >> 8),
				uint8((g + uint32(bg.G)*257*inv/0xffff) >> 8),
				uint8((bl + uint32(bg.B)*257*inv/0xffff) >> 8), 0xff})
		}
	}
	var out bytes.Buffer
	if err := jpeg.Encode(&out, dst, &jpeg.Options{Quality: 82}); err != nil {
		return nil, err
	}
	return out.Bytes(), nil
}
