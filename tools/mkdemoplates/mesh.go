package main

import "math"

// Small 3D helpers and the demo models. Every model is drawn here from simple shapes (boxes, a lathe, extruded
// profiles); nothing is copied from anyone's file. Units are millimetres, z is up.

type V3 struct{ X, Y, Z float64 }

func (a V3) Add(b V3) V3      { return V3{a.X + b.X, a.Y + b.Y, a.Z + b.Z} }
func (a V3) Sub(b V3) V3      { return V3{a.X - b.X, a.Y - b.Y, a.Z - b.Z} }
func (a V3) Mul(k float64) V3 { return V3{a.X * k, a.Y * k, a.Z * k} }
func (a V3) Dot(b V3) float64 { return a.X*b.X + a.Y*b.Y + a.Z*b.Z }
func (a V3) Cross(b V3) V3 {
	return V3{a.Y*b.Z - a.Z*b.Y, a.Z*b.X - a.X*b.Z, a.X*b.Y - a.Y*b.X}
}
func (a V3) Norm() V3 {
	l := math.Sqrt(a.Dot(a))
	if l == 0 {
		return a
	}
	return a.Mul(1 / l)
}

// Tri is one triangle with a normal at each corner (all the same for a flat face) and a color index.
type Tri struct {
	P   [3]V3
	N   [3]V3
	Col int
}

// Mesh is a list of triangles.
type Mesh struct{ T []Tri }

func (m *Mesh) add(o *Mesh) { m.T = append(m.T, o.T...) }

// flat adds a triangle with its own face normal.
func (m *Mesh) flat(a, b, c V3, col int) {
	n := b.Sub(a).Cross(c.Sub(a)).Norm()
	m.T = append(m.T, Tri{[3]V3{a, b, c}, [3]V3{n, n, n}, col})
}

// quad adds a flat four-corner face (corners counter-clockwise seen from outside).
func (m *Mesh) quad(a, b, c, d V3, col int) { m.flat(a, b, c, col); m.flat(a, c, d, col) }

// transform moves every point (rotate about z by rot degrees, then move by off) and turns the normals with it.
func (m *Mesh) transform(rot float64, off V3) *Mesh {
	s, c := math.Sincos(rot * math.Pi / 180)
	rv := func(v V3) V3 { return V3{v.X*c - v.Y*s, v.X*s + v.Y*c, v.Z} }
	out := &Mesh{}
	for _, t := range m.T {
		var n Tri
		n.Col = t.Col
		for i := 0; i < 3; i++ {
			n.P[i] = rv(t.P[i]).Add(off)
			n.N[i] = rv(t.N[i])
		}
		out.T = append(out.T, n)
	}
	return out
}

// box is an axis-aligned block from (x0,y0,z0) to (x1,y1,z1).
func box(x0, y0, z0, x1, y1, z1 float64, col int) *Mesh {
	m := &Mesh{}
	p := func(x, y, z float64) V3 { return V3{x, y, z} }
	m.quad(p(x0, y0, z1), p(x1, y0, z1), p(x1, y1, z1), p(x0, y1, z1), col) // top
	m.quad(p(x0, y1, z0), p(x1, y1, z0), p(x1, y0, z0), p(x0, y0, z0), col) // bottom
	m.quad(p(x0, y0, z0), p(x1, y0, z0), p(x1, y0, z1), p(x0, y0, z1), col) // front (-y)
	m.quad(p(x1, y1, z0), p(x0, y1, z0), p(x0, y1, z1), p(x1, y1, z1), col) // back
	m.quad(p(x0, y1, z0), p(x0, y0, z0), p(x0, y0, z1), p(x0, y1, z1), col) // left
	m.quad(p(x1, y0, z0), p(x1, y1, z0), p(x1, y1, z1), p(x1, y0, z1), col) // right
	return m
}

// frustum is a four-sided slab from a w0 x d0 rectangle at z0 to a w1 x d1 one at z1, both centered on (cx, cy): a chamfer.
func frustum(cx, cy, w0, d0, w1, d1, z0, z1 float64, col int) *Mesh {
	m := &Mesh{}
	b := [4]V3{{cx - w0/2, cy - d0/2, z0}, {cx + w0/2, cy - d0/2, z0}, {cx + w0/2, cy + d0/2, z0}, {cx - w0/2, cy + d0/2, z0}}
	t := [4]V3{{cx - w1/2, cy - d1/2, z1}, {cx + w1/2, cy - d1/2, z1}, {cx + w1/2, cy + d1/2, z1}, {cx - w1/2, cy + d1/2, z1}}
	for i := 0; i < 4; i++ {
		j := (i + 1) % 4
		m.quad(b[i], b[j], t[j], t[i], col)
	}
	m.quad(t[0], t[1], t[2], t[3], col)
	return m
}

// grid turns rows x cols points into smooth triangles (normals averaged over the neighbours). wrap joins the last column to the first.
// Rows run bottom to top and columns run counter-clockwise seen from above, so the surface faces outward.
func grid(pts [][]V3, wrap bool, col int) *Mesh {
	rows, cols := len(pts), len(pts[0])
	nc := cols - 1
	if wrap {
		nc = cols
	}
	nor := make([][]V3, rows)
	for i := range nor {
		nor[i] = make([]V3, cols)
	}
	type tr struct{ a, b, c [2]int }
	var trs []tr
	for i := 0; i+1 < rows; i++ {
		for j := 0; j < nc; j++ {
			j2 := (j + 1) % cols
			trs = append(trs, tr{[2]int{i, j}, [2]int{i, j2}, [2]int{i + 1, j2}}, tr{[2]int{i, j}, [2]int{i + 1, j2}, [2]int{i + 1, j}})
		}
	}
	for _, t := range trs {
		a, b, c := pts[t.a[0]][t.a[1]], pts[t.b[0]][t.b[1]], pts[t.c[0]][t.c[1]]
		n := b.Sub(a).Cross(c.Sub(a)) // area weighted
		for _, k := range [][2]int{t.a, t.b, t.c} {
			nor[k[0]][k[1]] = nor[k[0]][k[1]].Add(n)
		}
	}
	m := &Mesh{}
	for _, t := range trs {
		var tri Tri
		tri.Col = col
		for k, ix := range [][2]int{t.a, t.b, t.c} {
			tri.P[k] = pts[ix[0]][ix[1]]
			tri.N[k] = nor[ix[0]][ix[1]].Norm()
		}
		m.T = append(m.T, tri)
	}
	return m
}

// lathe spins a profile (radius, height) pairs, bottom to top, around z. Caps close the ends when the radius there is not zero.
func lathe(prof [][2]float64, seg int, col int) *Mesh {
	pts := make([][]V3, len(prof))
	for i, p := range prof {
		pts[i] = make([]V3, seg)
		for j := 0; j < seg; j++ {
			a := 2 * math.Pi * float64(j) / float64(seg)
			pts[i][j] = V3{p[0] * math.Cos(a), p[0] * math.Sin(a), p[1]}
		}
	}
	m := grid(pts, true, col)
	cap := func(i int, up bool) {
		if prof[i][0] == 0 {
			return
		}
		c := V3{0, 0, prof[i][1]}
		for j := 0; j < seg; j++ {
			a, b := pts[i][j], pts[i][(j+1)%seg]
			if up {
				m.flat(c, a, b, col)
			} else {
				m.flat(c, b, a, col)
			}
		}
	}
	cap(0, false)
	cap(len(prof)-1, true)
	return m
}

// prism extrudes a convex polygon (counter-clockwise in x,y) from z0 to z1.
func prism(poly [][2]float64, z0, z1 float64, col int) *Mesh {
	m := &Mesh{}
	n := len(poly)
	p := func(i int, z float64) V3 { return V3{poly[i][0], poly[i][1], z} }
	for i := 1; i+1 < n; i++ {
		m.flat(p(0, z1), p(i, z1), p(i+1, z1), col)
		m.flat(p(0, z0), p(i+1, z0), p(i, z0), col)
	}
	for i := 0; i < n; i++ {
		j := (i + 1) % n
		m.quad(p(i, z0), p(j, z0), p(j, z1), p(i, z1), col)
	}
	return m
}

// sideProfile extrudes a convex polygon given in (y, z) along x from x0 to x1: a wedge, a ramp.
func sideProfile(poly [][2]float64, x0, x1 float64, col int) *Mesh {
	m := &Mesh{}
	n := len(poly)
	p := func(i int, x float64) V3 { return V3{x, poly[i][0], poly[i][1]} }
	for i := 1; i+1 < n; i++ {
		m.flat(p(0, x1), p(i, x1), p(i+1, x1), col)
		m.flat(p(0, x0), p(i+1, x0), p(i, x0), col)
	}
	for i := 0; i < n; i++ {
		j := (i + 1) % n
		m.quad(p(i, x0), p(j, x0), p(j, x1), p(i, x1), col)
	}
	return m
}

// ring is a section of a tube: radius r0 to r1, angle a0 to a1 (degrees), height z0 to z1.
func ring(r0, r1, a0, a1, z0, z1 float64, seg int, col int) *Mesh {
	pt := func(r, a, z float64) V3 {
		s, c := math.Sincos(a * math.Pi / 180)
		return V3{r * c, r * s, z}
	}
	surf := func(r float64, in bool) *Mesh {
		pts := [][]V3{make([]V3, seg+1), make([]V3, seg+1)}
		for j := 0; j <= seg; j++ {
			a := a0 + (a1-a0)*float64(j)/float64(seg)
			pts[0][j], pts[1][j] = pt(r, a, z0), pt(r, a, z1)
		}
		if in { // face the axis: walk the other way
			for j := 0; j < (seg+1)/2; j++ {
				for i := 0; i < 2; i++ {
					pts[i][j], pts[i][seg-j] = pts[i][seg-j], pts[i][j]
				}
			}
		}
		return grid(pts, false, col)
	}
	m := &Mesh{}
	m.add(surf(r1, false))
	m.add(surf(r0, true))
	for j := 0; j < seg; j++ {
		a, b := a0+(a1-a0)*float64(j)/float64(seg), a0+(a1-a0)*float64(j+1)/float64(seg)
		m.quad(pt(r0, a, z1), pt(r0, b, z1), pt(r1, b, z1), pt(r1, a, z1), col) // top
		m.quad(pt(r1, a, z0), pt(r1, b, z0), pt(r0, b, z0), pt(r0, a, z0), col) // bottom
	}
	m.quad(pt(r0, a0, z0), pt(r1, a0, z0), pt(r1, a0, z1), pt(r0, a0, z1), col) // end caps
	m.quad(pt(r1, a1, z0), pt(r0, a1, z0), pt(r0, a1, z1), pt(r1, a1, z1), col)
	return m
}

// ---- the models ----

// Color indexes: 0 is the main filament, 1 the second one.

// harborBoat is a small boat: a lofted hull with a pointed bow and a raised rail, a sunk deck, a cabin with a roof and a short
// funnel. About 62 x 26 x 30 mm.
func harborBoat() *Mesh {
	m := &Mesh{}
	const L, st, sec = 60.0, 32, 20
	width := func(t float64) float64 { // half width along the length: full amidships, narrowing to the bow
		if t < 0.5 {
			return 12 * (0.84 + 0.16*math.Sin(t/0.5*math.Pi/2))
		}
		u := (t - 0.5) / 0.5
		return 12 * math.Pow(1-u*u, 0.75)
	}
	rise := func(t float64) float64 { return 11 + 7*math.Pow(t, 2.5) } // the rail climbs toward the bow
	keel := func(t float64) float64 { return 1.5 + 3.5*math.Pow(1-t, 2)*0 + 2*math.Abs(t-0.45) }
	const sunk = 2.2
	pts := make([][]V3, st+1)
	for i := 0; i <= st; i++ {
		t := float64(i) / st
		x := -L/2 + L*t
		w := width(t)
		pts[i] = make([]V3, sec+1)
		for j := 0; j <= sec; j++ {
			a := math.Pi * float64(j) / sec // 0 at one rail, around the bottom, to the other
			pts[i][j] = V3{x, -w * math.Cos(a), rise(t) - (rise(t)-keel(t))*math.Pow(math.Sin(a), 0.8)}
		}
	}
	m.add(grid(pts, false, 0))
	// the rail's top edge, a thin strip, and the sunk deck inside it
	for i := 0; i < st; i++ {
		t0, t1 := float64(i)/st, float64(i+1)/st
		x0, x1 := -L/2+L*t0, -L/2+L*t1
		w0, w1 := width(t0), width(t1)
		in0, in1 := math.Max(0, w0-1.6), math.Max(0, w1-1.6)
		for _, sg := range []float64{1, -1} {
			if sg > 0 {
				m.quad(V3{x0, w0, rise(t0)}, V3{x1, w1, rise(t1)}, V3{x1, in1, rise(t1)}, V3{x0, in0, rise(t0)}, 0)
				m.quad(V3{x0, in0, rise(t0) - sunk}, V3{x1, in1, rise(t1) - sunk}, V3{x1, in1, rise(t1)}, V3{x0, in0, rise(t0)}, 0)
			} else {
				m.quad(V3{x0, -in0, rise(t0)}, V3{x1, -in1, rise(t1)}, V3{x1, -w1, rise(t1)}, V3{x0, -w0, rise(t0)}, 0)
				m.quad(V3{x1, -in1, rise(t1) - sunk}, V3{x0, -in0, rise(t0) - sunk}, V3{x0, -in0, rise(t0)}, V3{x1, -in1, rise(t1)}, 0)
			}
		}
		m.quad(V3{x0, in0, rise(t0) - sunk}, V3{x1, in1, rise(t1) - sunk}, V3{x1, -in1, rise(t1) - sunk}, V3{x0, -in0, rise(t0) - sunk}, 0)
	}
	// the flat stern
	for j := 0; j < sec; j++ {
		m.flat(V3{-L / 2, 0, rise(0)}, pts[0][j+1], pts[0][j], 0)
	}
	d := rise(0.25) - sunk
	m.add(box(-19, -7.5, d, 1, 7.5, d+12, 0))       // cabin
	m.add(box(-21, -9, d+12, 3, 9, d+14, 0))        // roof
	m.add(box(-12.5, -7.9, d+5, -8, -7.5, d+10, 0)) // two window frames
	m.add(box(-6, -7.9, d+5, -1.5, -7.5, d+10, 0))
	m.add(lathe([][2]float64{{3.8, 0}, {3.8, 9}, {3.2, 9}, {3.2, 0.2}}, 24, 0).transform(0, V3{-8, 0, d + 14}))
	m.add(box(15, -1, rise(0.75)-sunk, 19, 1, rise(0.75)-sunk+5, 0)) // a small cleat
	return m
}

// calCube is a 20 mm cube with a chamfered top edge and a small step on one face.
func calCube() *Mesh {
	m := &Mesh{}
	m.add(box(-10, -10, 0, 10, 10, 18, 0))
	m.add(frustum(0, 0, 20, 20, 17, 17, 18, 20, 0))
	m.add(box(-4, -10.6, 5, 4, -10, 13, 0)) // a raised mark on the front
	return m
}

// cableClip is a round clip: a C-shaped ring on a flat foot.
func cableClip() *Mesh {
	m := &Mesh{}
	m.add(ring(7, 10.5, 40, 320, 0, 12, 36, 0).transform(0, V3{0, 4, 0}))
	m.add(box(-13, -9, 0, 13, -1, 3, 0).transform(0, V3{0, -2, 0}))
	return m
}

// phoneStand is a base with a front lip and a leaning back plate. The lip uses the second color.
func phoneStand() *Mesh {
	m := &Mesh{}
	m.add(box(-34, 0, 0, 34, 52, 5, 0))
	m.add(box(-34, 0, 5, 34, 6, 17, 1))
	m.add(sideProfile([][2]float64{{34, 5}, {52, 5}, {32, 62}, {14, 62}}, -34, 34, 0))
	for _, x := range []float64{-34, 30} {
		m.add(sideProfile([][2]float64{{20, 5}, {52, 5}, {34, 36}}, x, x+4, 0))
	}
	return m
}

// lBracket is an L-shaped bracket with two screw bosses and a gusset.
func lBracket() *Mesh {
	m := &Mesh{}
	m.add(box(-30, -15, 0, 30, 15, 5, 0))
	m.add(box(-30, 10, 0, 30, 15, 38, 0))
	m.add(sideProfile([][2]float64{{-8, 5}, {10, 5}, {10, 26}}, -2, 2, 0))
	for _, x := range []float64{-18, 18} {
		m.add(lathe([][2]float64{{5.5, 5}, {5.5, 8}, {3, 8}}, 20, 0).transform(0, V3{x, -3, 0}))
	}
	return m
}

// vase is a lathe turned bulge with a flared lip.
func vase() *Mesh {
	var prof [][2]float64
	prof = append(prof, [2]float64{0, 0})
	for i := 0; i <= 40; i++ {
		t := float64(i) / 40
		r := 15 + 13*math.Sin(t*math.Pi*0.9+0.25) - 6*t
		if t > 0.88 {
			r += (t - 0.88) * 40
		}
		prof = append(prof, [2]float64{r, 1 + t*85})
	}
	return lathe(prof, 56, 0)
}

// spurGear is a flat gear with a hub hole: teeth of a smooth trapezoid shape.
func spurGear() *Mesh {
	const teeth, perTooth, rIn, rOut, rHole, h = 18, 8, 24.0, 28.5, 7.0, 9.0
	n := teeth * perTooth
	outline := func(i int) float64 {
		u := float64(i%perTooth) / perTooth
		var k float64
		switch {
		case u < 0.2:
			k = u / 0.2
		case u < 0.5:
			k = 1
		case u < 0.7:
			k = 1 - (u-0.5)/0.2
		default:
			k = 0
		}
		return rIn + (rOut-rIn)*k
	}
	at := func(r float64, i int, z float64) V3 {
		a := 2 * math.Pi * float64(i) / float64(n)
		return V3{r * math.Cos(a), r * math.Sin(a), z}
	}
	m := &Mesh{}
	for i := 0; i < n; i++ {
		j := (i + 1) % n
		ro0, ro1 := outline(i), outline(j)
		m.quad(at(rHole, i, h), at(ro0, i, h), at(ro1, j, h), at(rHole, j, h), 0)     // top ring (a quad is two triangles)
		m.quad(at(rHole, j, 0), at(ro1, j, 0), at(ro0, i, 0), at(rHole, i, 0), 0)     // bottom
		m.quad(at(ro0, i, 0), at(ro1, j, 0), at(ro1, j, h), at(ro0, i, h), 0)         // outer wall
		m.quad(at(rHole, j, 0), at(rHole, i, 0), at(rHole, i, h), at(rHole, j, h), 0) // the hole's wall
	}
	// a small boss round the hole
	m.add(lathe([][2]float64{{rHole + 4, h}, {rHole + 4, h + 3}, {rHole, h + 3}}, 32, 0))
	return m
}

// tree is a small stack of cones on a trunk, with a base disc.
func tree() *Mesh {
	m := &Mesh{}
	m.add(lathe([][2]float64{{0, 0}, {16, 0}, {16, 2}, {3.5, 2}, {3.5, 16}, {0, 16}}, 36, 0))
	for _, s := range []struct{ r, z0, z1 float64 }{{17, 12, 34}, {13, 28, 50}, {9, 44, 64}} {
		m.add(lathe([][2]float64{{0, s.z0}, {s.r, s.z0}, {s.r * 0.9, s.z0 + 1.5}, {0, s.z1}}, 40, 0))
	}
	return m
}
