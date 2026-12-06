package server

import (
	"bytes"
	"errors"
	"image"
	"image/color"
	"image/draw"
	"image/jpeg"
	"image/png"
)

const maxPlateSide = 4096 // plate pictures are about 512 pixels; nothing real is larger than this

// plateBG is what a plate picture's see-through pixels are drawn over. The slicer saves its picture with a transparent background, so a
// model in black filament is black on nothing: on the screens' near-black card it vanished. A mid grey keeps black and white models both visible.
var plateBG = color.RGBA{0x4a, 0x4e, 0x55, 0xff}

// pngToJPEG flattens a plate picture onto the plate color and shrinks it to fit max pixels (0 keeps the size),
// as a JPEG the Tab5's hardware decoder reads.
func pngToJPEG(b []byte, max int) ([]byte, error) {
	// A small file can claim a huge picture (a decompression bomb). Read the size first and refuse before decoding any pixel.
	cfg, _, err := image.DecodeConfig(bytes.NewReader(b))
	if err != nil {
		return nil, err
	}
	if cfg.Width < 1 || cfg.Height < 1 || cfg.Width > maxPlateSide || cfg.Height > maxPlateSide {
		return nil, errors.New("the plate picture is too large")
	}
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
	draw.Draw(dst, dst.Bounds(), image.NewUniform(plateBG), image.Point{}, draw.Src)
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
			var r, g, bl, a, n uint64 // 64 bit: a large picture shrunk to a few pixels adds up millions of values
			for yy := y0; yy < y1; yy++ {
				for xx := x0; xx < x1; xx++ {
					cr, cg, cb, ca := src.At(xx, yy).RGBA() // premultiplied
					r, g, bl, a, n = r+uint64(cr), g+uint64(cg), bl+uint64(cb), a+uint64(ca), n+1
				}
			}
			r, g, bl, a = r/n, g/n, bl/n, a/n
			bg := dst.RGBAAt(x, y)
			inv := 0xffff - a
			dst.SetRGBA(x, y, color.RGBA{
				uint8((r + uint64(bg.R)*257*inv/0xffff) >> 8),
				uint8((g + uint64(bg.G)*257*inv/0xffff) >> 8),
				uint8((bl + uint64(bg.B)*257*inv/0xffff) >> 8), 0xff})
		}
	}
	var out bytes.Buffer
	if err := jpeg.Encode(&out, dst, &jpeg.Options{Quality: 82}); err != nil {
		return nil, err
	}
	return out.Bytes(), nil
}

// flattenIfSeeThrough lays a picture with a transparent background on the plate color and answers a PNG. A picture with no transparency
// is returned as it came. The web app's library tiles show the picture on a dark card, where a black model on nothing would vanish.
func flattenIfSeeThrough(b []byte) []byte {
	src, _, err := image.Decode(bytes.NewReader(b))
	if err != nil {
		return b
	}
	if o, ok := src.(interface{ Opaque() bool }); ok && o.Opaque() {
		return b
	}
	bd := src.Bounds()
	dst := image.NewRGBA(image.Rect(0, 0, bd.Dx(), bd.Dy()))
	draw.Draw(dst, dst.Bounds(), image.NewUniform(plateBG), image.Point{}, draw.Src)
	draw.Draw(dst, dst.Bounds(), src, bd.Min, draw.Over)
	var out bytes.Buffer
	if err := png.Encode(&out, dst); err != nil {
		return b
	}
	return out.Bytes()
}
