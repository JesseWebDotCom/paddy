// Package render draws a picture of a print when the file has none: a shaded isometric view of the model's mesh, or, for a sliced file
// that holds no mesh, of the printer's toolpath. Pure Go, standard library only, one light, a z-buffer. The picture has a transparent
// background so the caller can lay it on the plate color; the model uses the filament's color.
package render

import (
	"bytes"
	"image"
	"image/color"
	"image/png"
	"math"
)

const (
	side  = 512 // the finished picture is side x side
	super = 2   // drawn at twice the size, then averaged down
)

// camera: the model turned 35 degrees about the vertical, seen from the front and above. z is up.
var (
	yaw    = 35 * math.Pi / 180
	elev   = 32 * math.Pi / 180
	cy, sy = math.Cos(yaw), math.Sin(yaw)
	ce, se = math.Cos(elev), math.Sin(elev)
)

// project turns a world point into screen x, screen y (up is larger) and depth (smaller is nearer).
func project(x, y, z float64) (u, v, w float64) {
	rx := x*cy - y*sy
	ry := x*sy + y*cy
	return rx, z*ce + ry*se, ry*ce - z*se
}

type canvas struct {
	n     int
	pix   []color.RGBA // premultiplied by nothing: a is 0 or 255 until the downscale
	depth []float32
	// fit
	ox, oy, scale float64
}

func newCanvas(minU, maxU, minV, maxV float64) *canvas {
	n := side * super
	c := &canvas{n: n, pix: make([]color.RGBA, n*n), depth: make([]float32, n*n)}
	for i := range c.depth {
		c.depth[i] = float32(math.Inf(1))
	}
	w, h := maxU-minU, maxV-minV
	if w <= 0 {
		w = 1
	}
	if h <= 0 {
		h = 1
	}
	margin := 0.9
	c.scale = math.Min(float64(n)*margin/w, float64(n)*margin/h)
	c.ox = float64(n)/2 - (minU+maxU)/2*c.scale
	c.oy = float64(n)/2 + (minV+maxV)/2*c.scale // screen y grows downward
	return c
}

func (c *canvas) toScreen(u, v float64) (float64, float64) { return u*c.scale + c.ox, c.oy - v*c.scale }

func (c *canvas) set(x, y int, d float32, col color.RGBA) {
	if x < 0 || y < 0 || x >= c.n || y >= c.n {
		return
	}
	i := y*c.n + x
	if d < c.depth[i] {
		c.depth[i] = d
		c.pix[i] = col
	}
}

// triangle fills one triangle given in screen space with depth at each corner.
func (c *canvas) triangle(x0, y0, d0, x1, y1, d1, x2, y2, d2 float64, col color.RGBA) {
	minX := int(math.Floor(math.Min(x0, math.Min(x1, x2))))
	maxX := int(math.Ceil(math.Max(x0, math.Max(x1, x2))))
	minY := int(math.Floor(math.Min(y0, math.Min(y1, y2))))
	maxY := int(math.Ceil(math.Max(y0, math.Max(y1, y2))))
	if minX < 0 {
		minX = 0
	}
	if minY < 0 {
		minY = 0
	}
	if maxX >= c.n {
		maxX = c.n - 1
	}
	if maxY >= c.n {
		maxY = c.n - 1
	}
	den := (y1-y2)*(x0-x2) + (x2-x1)*(y0-y2)
	if math.Abs(den) < 1e-9 {
		return
	}
	for y := minY; y <= maxY; y++ {
		py := float64(y) + 0.5
		for x := minX; x <= maxX; x++ {
			px := float64(x) + 0.5
			a := ((y1-y2)*(px-x2) + (x2-x1)*(py-y2)) / den
			b := ((y2-y0)*(px-x2) + (x0-x2)*(py-y2)) / den
			g := 1 - a - b
			if a < -1e-6 || b < -1e-6 || g < -1e-6 {
				continue
			}
			c.set(x, y, float32(a*d0+b*d1+g*d2), col)
		}
	}
}

// finish averages the big canvas down to side x side. A pixel's alpha is the share of its samples that were drawn.
func (c *canvas) finish() *image.NRGBA {
	out := image.NewNRGBA(image.Rect(0, 0, side, side))
	for y := 0; y < side; y++ {
		for x := 0; x < side; x++ {
			var r, g, b, a int
			for dy := 0; dy < super; dy++ {
				for dx := 0; dx < super; dx++ {
					p := c.pix[(y*super+dy)*c.n+x*super+dx]
					if p.A != 0 {
						r, g, b, a = r+int(p.R), g+int(p.G), b+int(p.B), a+1
					}
				}
			}
			if a == 0 {
				continue
			}
			out.SetNRGBA(x, y, color.NRGBA{uint8(r / a), uint8(g / a), uint8(b * 1 / a), uint8(a * 255 / (super * super))})
		}
	}
	return out
}

func encode(im image.Image) ([]byte, error) {
	var b bytes.Buffer
	if err := png.Encode(&b, im); err != nil {
		return nil, err
	}
	return b.Bytes(), nil
}

// Color reads "#rrggbb" or "#rrggbbaa" (or without the hash). Anything else gives a neutral grey.
func Color(hex string) color.RGBA {
	h := hex
	if len(h) > 0 && h[0] == '#' {
		h = h[1:]
	}
	if len(h) >= 6 {
		var v [3]int
		ok := true
		for i := 0; i < 3; i++ {
			n := 0
			for _, ch := range h[i*2 : i*2+2] {
				d := hexVal(byte(ch))
				if d < 0 {
					ok = false
				}
				n = n*16 + d
			}
			v[i] = n
		}
		if ok {
			return color.RGBA{uint8(v[0]), uint8(v[1]), uint8(v[2]), 255}
		}
	}
	return color.RGBA{0xb8, 0xbc, 0xc4, 255}
}

func hexVal(c byte) int {
	switch {
	case c >= '0' && c <= '9':
		return int(c - '0')
	case c >= 'a' && c <= 'f':
		return int(c-'a') + 10
	case c >= 'A' && c <= 'F':
		return int(c-'A') + 10
	}
	return -1
}

func shade(base color.RGBA, k float64) color.RGBA {
	if k < 0 {
		k = 0
	}
	if k > 1.15 {
		k = 1.15
	}
	f := func(v uint8) uint8 {
		x := float64(v) * k
		if x > 255 {
			x = 255
		}
		return uint8(x)
	}
	return color.RGBA{f(base.R), f(base.G), f(base.B), 255}
}

// Tri is one triangle: three corners of x, y, z.
type Tri [9]float32

// light comes from above, in front and to the left of the model.
var light = norm3(-0.45, -0.55, 0.75)

func norm3(x, y, z float64) [3]float64 {
	l := math.Sqrt(x*x + y*y + z*z)
	if l == 0 {
		return [3]float64{0, 0, 1}
	}
	return [3]float64{x / l, y / l, z / l}
}

// Mesh draws the triangles, shaded flat from one light, in the filament color.
func Mesh(tris []Tri, filament string) ([]byte, error) {
	if len(tris) == 0 {
		return nil, ErrNothingToDraw
	}
	minU, maxU, minV, maxV := math.Inf(1), math.Inf(-1), math.Inf(1), math.Inf(-1)
	for _, t := range tris {
		for i := 0; i < 3; i++ {
			u, v, _ := project(float64(t[i*3]), float64(t[i*3+1]), float64(t[i*3+2]))
			minU, maxU = math.Min(minU, u), math.Max(maxU, u)
			minV, maxV = math.Min(minV, v), math.Max(maxV, v)
		}
	}
	c := newCanvas(minU, maxU, minV, maxV)
	base := Color(filament)
	for _, t := range tris {
		var sx, sy, sd [3]float64
		for i := 0; i < 3; i++ {
			u, v, w := project(float64(t[i*3]), float64(t[i*3+1]), float64(t[i*3+2]))
			sx[i], sy[i] = c.toScreen(u, v)
			sd[i] = w
		}
		// the face normal in the world, from the original corners
		ax, ay, az := float64(t[3]-t[0]), float64(t[4]-t[1]), float64(t[5]-t[2])
		bx, by, bz := float64(t[6]-t[0]), float64(t[7]-t[1]), float64(t[8]-t[2])
		n := norm3(ay*bz-az*by, az*bx-ax*bz, ax*by-ay*bx)
		d := math.Abs(n[0]*light[0] + n[1]*light[1] + n[2]*light[2]) // two sided: a mesh with flipped faces still reads
		c.triangle(sx[0], sy[0], sd[0], sx[1], sy[1], sd[1], sx[2], sy[2], sd[2], shade(base, 0.40+0.75*d))
	}
	return encode(c.finish())
}

// Seg is one stretch of extruded plastic: from (x0,y0) to (x1,y1) at height z.
type Seg struct{ X0, Y0, X1, Y1, Z float32 }

// Toolpath draws the printer's extrusion lines, each layer a little lighter than the one below, in the filament color. Lines are drawn
// as thin flat strips so a solid top reads as a surface.
func Toolpath(segs []Seg, filament string) ([]byte, error) {
	if len(segs) == 0 {
		return nil, ErrNothingToDraw
	}
	minU, maxU, minV, maxV := math.Inf(1), math.Inf(-1), math.Inf(1), math.Inf(-1)
	minZ, maxZ := math.Inf(1), math.Inf(-1)
	for _, s := range segs {
		minZ, maxZ = math.Min(minZ, float64(s.Z)), math.Max(maxZ, float64(s.Z))
		for _, p := range [2][2]float32{{s.X0, s.Y0}, {s.X1, s.Y1}} {
			u, v, _ := project(float64(p[0]), float64(p[1]), float64(s.Z))
			minU, maxU = math.Min(minU, u), math.Max(maxU, u)
			minV, maxV = math.Min(minV, v), math.Max(maxV, v)
		}
	}
	c := newCanvas(minU, maxU, minV, maxV)
	base := Color(filament)
	span := maxZ - minZ
	if span <= 0 {
		span = 1
	}
	half := 0.22 * c.scale // half the width of an extrusion line on screen, 0.44 mm
	if half < 0.8 {
		half = 0.8
	}
	for _, s := range segs {
		u0, v0, w0 := project(float64(s.X0), float64(s.Y0), float64(s.Z))
		u1, v1, w1 := project(float64(s.X1), float64(s.Y1), float64(s.Z))
		x0, y0 := c.toScreen(u0, v0)
		x1, y1 := c.toScreen(u1, v1)
		dx, dy := x1-x0, y1-y0
		l := math.Hypot(dx, dy)
		var nx, ny float64
		if l < 1e-6 {
			nx, ny = 0, half
		} else {
			nx, ny = -dy/l*half, dx/l*half
		}
		col := shade(base, 0.55+0.5*(float64(s.Z)-minZ)/span)
		c.triangle(x0+nx, y0+ny, w0, x0-nx, y0-ny, w0, x1+nx, y1+ny, w1, col)
		c.triangle(x0-nx, y0-ny, w0, x1-nx, y1-ny, w1, x1+nx, y1+ny, w1, col)
	}
	return encode(c.finish())
}
