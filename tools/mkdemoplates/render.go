package main

import (
	"image"
	"image/color"
	"math"
)

const ss = 4 // supersampling, each way

// The picture size: 512 x 384 for a plate picture; the camera frames set 640 x 360 while they are drawn.
var imgW, imgH = 512, 384

// darkBack shades the inside of a model that was cut open (a print in progress) darker, like unfilled layers.
var darkBack = false

// Camera is an orthographic camera looking at the plate from the front-left and above.
type Camera struct {
	r, u, c       V3 // screen right, screen up, toward the camera
	scale, cx, cy float64
}

func newCamera(az, el float64) Camera {
	a, e := az*math.Pi/180, el*math.Pi/180
	c := V3{math.Sin(a) * math.Cos(e), -math.Cos(a) * math.Cos(e), math.Sin(e)}
	r := V3{0, 0, 1}.Cross(c).Norm()
	u := c.Cross(r)
	return Camera{r: r, u: u, c: c}
}

// project gives screen x, y (y down) and depth for a point, at the camera's scale in output pixels.
func (k Camera) project(p V3) (x, y, d float64) {
	return p.Dot(k.r)*k.scale + k.cx, -p.Dot(k.u)*k.scale + k.cy, p.Dot(k.c)
}

// fit sets the scale and center so that every point lands inside the picture with a margin.
func (k *Camera) fit(pts []V3, fillW, fillH float64) {
	k.scale, k.cx, k.cy = 1, 0, 0
	x0, y0, x1, y1 := math.Inf(1), math.Inf(1), math.Inf(-1), math.Inf(-1)
	for _, p := range pts {
		x, y, _ := k.project(p)
		x0, x1, y0, y1 = math.Min(x0, x), math.Max(x1, x), math.Min(y0, y), math.Max(y1, y)
	}
	k.scale = math.Min(fillW*float64(imgW)/(x1-x0), fillH*float64(imgH)/(y1-y0))
	mx, my := (x0+x1)/2*k.scale, (y0+y1)/2*k.scale
	k.cx, k.cy = float64(imgW)/2-mx, float64(imgH)/2-my
}

type rgb [3]float64

func hex(s string) rgb {
	var v [3]int
	for i := 0; i < 3; i++ {
		for _, ch := range s[i*2 : i*2+2] {
			d := 0
			switch {
			case ch >= '0' && ch <= '9':
				d = int(ch - '0')
			case ch >= 'a' && ch <= 'f':
				d = int(ch-'a') + 10
			case ch >= 'A' && ch <= 'F':
				d = int(ch-'A') + 10
			}
			v[i] = v[i]*16 + d
		}
	}
	return rgb{float64(v[0]) / 255, float64(v[1]) / 255, float64(v[2]) / 255}
}

var (
	keyL  = V3{-0.55, -0.55, 0.85}.Norm()
	fillL = V3{0.8, -0.35, 0.35}.Norm()
)

// shade is the color of a surface with normal n and base color b: a key light, a fill, a sky term and a soft highlight.
func shade(n V3, b rgb, cam Camera) rgb {
	if n.Dot(cam.c) < 0 { // two-sided
		n = n.Mul(-1)
		if darkBack {
			b = rgb{b[0] * 0.42, b[1] * 0.42, b[2] * 0.42}
		}
	}
	d := 0.20 + 0.60*math.Max(0, n.Dot(keyL)) + 0.20*math.Max(0, n.Dot(fillL)) + 0.12*(n.Z*0.5+0.5)
	h := keyL.Add(cam.c).Norm()
	sp := 0.22 * math.Pow(math.Max(0, n.Dot(h)), 36)
	var o rgb
	for i := range o {
		o[i] = math.Min(1, b[i]*1.04*d+sp)
	}
	return o
}

// shadowMask is where the models shade the plate, drawn from above along the key light, then softened.
type shadowMask struct {
	x0, y0, ppm float64
	w, h        int
	a, b        []float64 // wide soft shadow and a tight contact shadow
}

func newShadow(m *Mesh) *shadowMask {
	l := keyL
	pr := func(p V3) (float64, float64) { return p.X - l.X/l.Z*p.Z, p.Y - l.Y/l.Z*p.Z }
	x0, y0, x1, y1 := math.Inf(1), math.Inf(1), math.Inf(-1), math.Inf(-1)
	for _, t := range m.T {
		for _, p := range t.P {
			x, y := pr(p)
			x0, x1, y0, y1 = math.Min(x0, x), math.Max(x1, x), math.Min(y0, y), math.Max(y1, y)
		}
	}
	s := &shadowMask{ppm: 3}
	s.x0, s.y0 = x0-12, y0-12
	s.w, s.h = int((x1-x0+24)*s.ppm)+1, int((y1-y0+24)*s.ppm)+1
	raw := make([]float64, s.w*s.h)
	for _, t := range m.T {
		var q [3][2]float64
		for i, p := range t.P {
			x, y := pr(p)
			q[i] = [2]float64{(x - s.x0) * s.ppm, (y - s.y0) * s.ppm}
		}
		fillTri(q, s.w, s.h, func(x, y int, w0, w1, w2 float64) { raw[y*s.w+x] = 1 })
	}
	// the contact shadow is only the part near the plate: the lowest 3 mm of every model
	low := make([]float64, s.w*s.h)
	for _, t := range m.T {
		var q [3][2]float64
		ok := false
		for i, p := range t.P {
			x, y := pr(p)
			q[i] = [2]float64{(x - s.x0) * s.ppm, (y - s.y0) * s.ppm}
			if p.Z < 3 {
				ok = true
			}
		}
		if ok {
			fillTri(q, s.w, s.h, func(x, y int, w0, w1, w2 float64) { low[y*s.w+x] = 1 })
		}
	}
	s.a = blur(blur(raw, s.w, s.h, int(2.2*s.ppm)), s.w, s.h, int(2.2*s.ppm))
	s.b = blur(low, s.w, s.h, int(1.2*s.ppm))
	return s
}

func blur(in []float64, w, h, r int) []float64 {
	if r < 1 {
		return in
	}
	tmp := make([]float64, len(in))
	out := make([]float64, len(in))
	for y := 0; y < h; y++ {
		sum := 0.0
		for x := -r; x <= r; x++ {
			if x >= 0 && x < w {
				sum += in[y*w+x]
			}
		}
		for x := 0; x < w; x++ {
			tmp[y*w+x] = sum / float64(2*r+1)
			if x+r+1 < w {
				sum += in[y*w+x+r+1]
			}
			if x-r >= 0 {
				sum -= in[y*w+x-r]
			}
		}
	}
	for x := 0; x < w; x++ {
		sum := 0.0
		for y := -r; y <= r; y++ {
			if y >= 0 && y < h {
				sum += tmp[y*w+x]
			}
		}
		for y := 0; y < h; y++ {
			out[y*w+x] = sum / float64(2*r+1)
			if y+r+1 < h {
				sum += tmp[(y+r+1)*w+x]
			}
			if y-r >= 0 {
				sum -= tmp[(y-r)*w+x]
			}
		}
	}
	return out
}

func (s *shadowMask) at(x, y float64) (soft, contact float64) {
	ix, iy := int((x-s.x0)*s.ppm), int((y-s.y0)*s.ppm)
	if ix < 0 || iy < 0 || ix >= s.w || iy >= s.h {
		return 0, 0
	}
	return s.a[iy*s.w+ix], s.b[iy*s.w+ix]
}

// fillTri calls fn for every pixel center inside the triangle with its barycentric weights.
func fillTri(q [3][2]float64, w, h int, fn func(x, y int, w0, w1, w2 float64)) {
	x0 := int(math.Floor(math.Min(q[0][0], math.Min(q[1][0], q[2][0]))))
	x1 := int(math.Ceil(math.Max(q[0][0], math.Max(q[1][0], q[2][0]))))
	y0 := int(math.Floor(math.Min(q[0][1], math.Min(q[1][1], q[2][1]))))
	y1 := int(math.Ceil(math.Max(q[0][1], math.Max(q[1][1], q[2][1]))))
	if x0 < 0 {
		x0 = 0
	}
	if y0 < 0 {
		y0 = 0
	}
	if x1 >= w {
		x1 = w - 1
	}
	if y1 >= h {
		y1 = h - 1
	}
	den := (q[1][1]-q[2][1])*(q[0][0]-q[2][0]) + (q[2][0]-q[1][0])*(q[0][1]-q[2][1])
	if math.Abs(den) < 1e-12 {
		return
	}
	for y := y0; y <= y1; y++ {
		for x := x0; x <= x1; x++ {
			px, py := float64(x)+0.5, float64(y)+0.5
			w0 := ((q[1][1]-q[2][1])*(px-q[2][0]) + (q[2][0]-q[1][0])*(py-q[2][1])) / den
			w1 := ((q[2][1]-q[0][1])*(px-q[2][0]) + (q[0][0]-q[2][0])*(py-q[2][1])) / den
			w2 := 1 - w0 - w1
			const e = -1e-9
			if w0 >= e && w1 >= e && w2 >= e {
				fn(x, y, w0, w1, w2)
			}
		}
	}
}

// render draws the meshes (all in plate millimetres) on the plate and returns the picture at imgW x imgH.
func render(m *Mesh, cols []rgb, cam Camera) *image.RGBA {
	W, H := imgW*ss, imgH*ss
	zb := make([]float64, W*H)
	for i := range zb {
		zb[i] = math.Inf(-1)
	}
	px := make([]rgb, W*H)
	big := cam
	big.scale, big.cx, big.cy = cam.scale*ss, cam.cx*ss, cam.cy*ss
	for _, t := range m.T {
		var q [3][2]float64
		var d [3]float64
		for i, p := range t.P {
			q[i][0], q[i][1], d[i] = big.project(p)
		}
		base := cols[t.Col]
		fillTri(q, W, H, func(x, y int, w0, w1, w2 float64) {
			z := w0*d[0] + w1*d[1] + w2*d[2]
			if z <= zb[y*W+x] {
				return
			}
			zb[y*W+x] = z
			n := t.N[0].Mul(w0).Add(t.N[1].Mul(w1)).Add(t.N[2].Mul(w2)).Norm()
			px[y*W+x] = shade(n, base, cam)
		})
	}
	sh := newShadow(m)
	plate := rgb{0.17, 0.185, 0.21}
	for y := 0; y < H; y++ {
		for x := 0; x < W; x++ {
			if !math.IsInf(zb[y*W+x], -1) {
				continue
			}
			a, b := (float64(x)+0.5-big.cx)/big.scale, -(float64(y)+0.5-big.cy)/big.scale
			t := -(a*cam.r.Z + b*cam.u.Z) / cam.c.Z
			p := cam.r.Mul(a).Add(cam.u.Mul(b)).Add(cam.c.Mul(t))
			g := 1.0
			fx, fy := math.Mod(math.Abs(p.X), 10), math.Mod(math.Abs(p.Y), 10)
			if fx < 0.22 || fx > 9.78 || fy < 0.22 || fy > 9.78 { // a faint 10 mm grid
				g += 0.16
			}
			vx, vy := float64(x)/float64(W)-0.5, float64(y)/float64(H)-0.5
			g *= 1.12 - 0.55*(vx*vx+vy*vy) // light in the middle, darker at the corners
			soft, contact := sh.at(p.X, p.Y)
			g *= 1 - 0.50*soft - 0.30*contact
			px[y*W+x] = rgb{math.Min(1, plate[0]*g), math.Min(1, plate[1]*g), math.Min(1, plate[2]*g)}
		}
	}
	out := image.NewRGBA(image.Rect(0, 0, imgW, imgH))
	for y := 0; y < imgH; y++ {
		for x := 0; x < imgW; x++ {
			var s rgb
			for j := 0; j < ss; j++ {
				for i := 0; i < ss; i++ {
					c := px[(y*ss+j)*W+x*ss+i]
					s[0], s[1], s[2] = s[0]+c[0], s[1]+c[1], s[2]+c[2]
				}
			}
			k := 1.0 / float64(ss*ss)
			out.SetRGBA(x, y, color.RGBA{uint8(s[0]*k*255 + 0.5), uint8(s[1]*k*255 + 0.5), uint8(s[2]*k*255 + 0.5), 255})
		}
	}
	return out
}

// quantize reduces a picture to a palette of n colors (median cut), so the PNG is small.
func quantize(src *image.RGBA, n int) *image.Paletted {
	type px [3]uint8
	all := make([]px, 0, imgW*imgH)
	for y := 0; y < imgH; y++ {
		for x := 0; x < imgW; x++ {
			c := src.RGBAAt(x, y)
			all = append(all, px{c.R, c.G, c.B})
		}
	}
	boxes := [][]px{all}
	for len(boxes) < n {
		bi, bw, bc := -1, 0, 0
		for i, b := range boxes {
			if len(b) < 2 {
				continue
			}
			for c := 0; c < 3; c++ {
				lo, hi := uint8(255), uint8(0)
				for _, p := range b {
					if p[c] < lo {
						lo = p[c]
					}
					if p[c] > hi {
						hi = p[c]
					}
				}
				if w := (int(hi) - int(lo)) * int(math.Sqrt(float64(len(b)))); w > bw { // weigh the range by how many pixels it holds
					bi, bw, bc = i, w, c
				}
			}
		}
		if bi < 0 {
			break
		}
		b := boxes[bi]
		var hist [256]int
		for _, p := range b {
			hist[p[bc]]++
		}
		top := 0 // the largest value in the box: the cut must stay below it so both halves hold something
		for v := 0; v < 256; v++ {
			if hist[v] > 0 {
				top = v
			}
		}
		cut, run := 0, 0
		for v := 0; v < 256; v++ {
			run += hist[v]
			if run*2 >= len(b) || v == top-1 {
				cut = v
				break
			}
		}
		var lo, hi []px
		for _, p := range b {
			if int(p[bc]) <= cut {
				lo = append(lo, p)
			} else {
				hi = append(hi, p)
			}
		}
		if len(lo) == 0 || len(hi) == 0 {
			break
		}
		boxes[bi] = lo
		boxes = append(boxes, hi)
	}
	pal := make(color.Palette, 0, len(boxes))
	for _, b := range boxes {
		var s [3]int
		for _, p := range b {
			s[0], s[1], s[2] = s[0]+int(p[0]), s[1]+int(p[1]), s[2]+int(p[2])
		}
		k := len(b)
		pal = append(pal, color.RGBA{uint8(s[0] / k), uint8(s[1] / k), uint8(s[2] / k), 255})
	}
	out := image.NewPaletted(src.Rect, pal)
	// Floyd-Steinberg: smooth shading stays smooth with only a few hundred colors
	errs := make([][3]float64, imgW*imgH)
	for y := 0; y < imgH; y++ {
		for x := 0; x < imgW; x++ {
			c := src.RGBAAt(x, y)
			e := errs[y*imgW+x]
			r, g, b := float64(c.R)+e[0], float64(c.G)+e[1], float64(c.B)+e[2]
			want := color.RGBA{clamp8(r), clamp8(g), clamp8(b), 255}
			i := pal.Index(want)
			out.SetColorIndex(x, y, uint8(i))
			got := pal[i].(color.RGBA)
			k0 := ditherK
			d := [3]float64{lim(r-float64(got.R)) * k0, lim(g-float64(got.G)) * k0, lim(b-float64(got.B)) * k0}
			spread := func(dx, dy int, k float64) {
				xx, yy := x+dx, y+dy
				if xx < 0 || xx >= imgW || yy >= imgH {
					return
				}
				for ch := 0; ch < 3; ch++ {
					errs[yy*imgW+xx][ch] += d[ch] * k
				}
			}
			spread(1, 0, 7.0/16)
			spread(-1, 1, 3.0/16)
			spread(0, 1, 5.0/16)
			spread(1, 1, 1.0/16)
		}
	}
	return out
}

func clamp8(v float64) uint8 {
	if v < 0 {
		return 0
	}
	if v > 255 {
		return 255
	}
	return uint8(v + 0.5)
}

// lim keeps one pixel's rounding error small so it cannot smear across a whole region.
func lim(v float64) float64 { return math.Max(-12, math.Min(12, v)) }

// ditherK is how much of each pixel's rounding error is passed on to its neighbours (0 is none, 1 is full Floyd-Steinberg).
const ditherK = 0.0
