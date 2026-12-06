package render

import (
	"archive/zip"
	"bufio"
	"encoding/xml"
	"fmt"
	"io"
	"math"
	"strconv"
	"strings"
	"time"
)

// Limits, so a hostile or huge file cannot tie the server up.
const (
	maxTris       = 800_000
	maxSegs       = 1_500_000
	maxGcodeBytes = 600 << 20
	maxModelBytes = 200 << 20
	maxTime       = 45 * time.Second
)

// Kind says what was drawn.
const (
	KindMesh     = "mesh"
	KindToolpath = "toolpath"
)

// Picture draws a 3MF: its mesh when it holds one (a project or an unsliced file), else the toolpath of the plate's gcode. It returns
// a PNG with a transparent background and what was drawn.
func Picture(ra io.ReaderAt, size int64, plate int, filament string) ([]byte, string, error) {
	zr, err := zip.NewReader(ra, size)
	if err != nil {
		return nil, "", fmt.Errorf("render: not a 3MF: %v", err)
	}
	deadline := time.Now().Add(maxTime)
	if tris := meshOf(zr); len(tris) > 0 {
		b, err := Mesh(tris, filament)
		return b, KindMesh, err
	}
	if plate < 1 {
		plate = 1
	}
	segs, err := toolpathOf(zr, plate, deadline)
	if err != nil {
		return nil, "", err
	}
	b, err := Toolpath(segs, filament)
	return b, KindToolpath, err
}

func find(zr *zip.Reader, name string) *zip.File {
	name = strings.TrimPrefix(name, "/")
	for _, f := range zr.File {
		if strings.EqualFold(f.Name, name) {
			return f
		}
	}
	return nil
}

// ---- mesh ----

type matrix [12]float64 // 3MF row-vector convention: x' = x*m0 + y*m3 + z*m6 + m9, and so on

var identity = matrix{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}

func parseMatrix(s string) matrix {
	f := strings.Fields(s)
	if len(f) != 12 {
		return identity
	}
	var m matrix
	for i := range m {
		v, err := strconv.ParseFloat(f[i], 64)
		if err != nil {
			return identity
		}
		m[i] = v
	}
	return m
}

// mul gives the transform that applies a first, then b.
func mul(a, b matrix) matrix {
	var r matrix
	for row := 0; row < 3; row++ {
		for col := 0; col < 3; col++ {
			r[row*3+col] = a[row*3]*b[col] + a[row*3+1]*b[3+col] + a[row*3+2]*b[6+col]
		}
	}
	for col := 0; col < 3; col++ {
		r[9+col] = a[9]*b[col] + a[10]*b[3+col] + a[11]*b[6+col] + b[9+col]
	}
	return r
}

func (m matrix) apply(x, y, z float64) (float64, float64, float64) {
	return x*m[0] + y*m[3] + z*m[6] + m[9], x*m[1] + y*m[4] + z*m[7] + m[10], x*m[2] + y*m[5] + z*m[8] + m[11]
}

type component struct {
	path string
	id   string
	m    matrix
}

type object struct {
	tris  []Tri // in the object's own space
	comps []component
}

type item struct {
	id string
	m  matrix
}

// readModelFile reads the objects and build items of one 3D model file. The key of an object is its file path plus its id.
func readModelFile(f *zip.File, objs map[string]*object) ([]item, error) {
	rc, err := f.Open()
	if err != nil {
		return nil, err
	}
	defer rc.Close()
	dec := xml.NewDecoder(bufio.NewReaderSize(io.LimitReader(rc, maxModelBytes), 1<<20))
	var items []item
	var cur *object
	var verts [][3]float32
	var curKey string
	inBuild := false
	path := "/" + strings.TrimPrefix(f.Name, "/")
	for {
		tok, err := dec.Token()
		if err != nil {
			break
		}
		switch t := tok.(type) {
		case xml.StartElement:
			switch t.Name.Local {
			case "object":
				id := attr(t, "id")
				cur = &object{}
				curKey = path + "#" + id
				objs[curKey] = cur
				verts = verts[:0]
			case "vertex":
				if cur != nil {
					x, _ := strconv.ParseFloat(attr(t, "x"), 32)
					y, _ := strconv.ParseFloat(attr(t, "y"), 32)
					z, _ := strconv.ParseFloat(attr(t, "z"), 32)
					verts = append(verts, [3]float32{float32(x), float32(y), float32(z)})
				}
			case "triangle":
				if cur != nil && len(cur.tris) < maxTris {
					a, _ := strconv.Atoi(attr(t, "v1"))
					b, _ := strconv.Atoi(attr(t, "v2"))
					c, _ := strconv.Atoi(attr(t, "v3"))
					if a >= 0 && b >= 0 && c >= 0 && a < len(verts) && b < len(verts) && c < len(verts) {
						va, vb, vc := verts[a], verts[b], verts[c]
						cur.tris = append(cur.tris, Tri{va[0], va[1], va[2], vb[0], vb[1], vb[2], vc[0], vc[1], vc[2]})
					}
				}
			case "component":
				if cur != nil {
					p := attr(t, "path")
					if p == "" {
						p = path
					}
					cur.comps = append(cur.comps, component{path: "/" + strings.TrimPrefix(p, "/"), id: attr(t, "objectid"), m: parseMatrix(attr(t, "transform"))})
				}
			case "build":
				inBuild = true
			case "item":
				if inBuild && attr(t, "printable") != "0" {
					items = append(items, item{id: attr(t, "objectid"), m: parseMatrix(attr(t, "transform"))})
				}
			}
		case xml.EndElement:
			if t.Name.Local == "object" {
				cur = nil
			}
		}
	}
	return items, nil
}

func attr(t xml.StartElement, name string) string {
	for _, a := range t.Attr {
		if a.Name.Local == name {
			return a.Value
		}
	}
	return ""
}

// meshOf collects every build item's triangles, placed where the build says. Empty when the file holds no mesh (a sliced file).
func meshOf(zr *zip.Reader) []Tri {
	main := find(zr, "3D/3dmodel.model")
	if main == nil {
		return nil
	}
	objs := map[string]*object{}
	items, err := readModelFile(main, objs)
	if err != nil || len(items) == 0 {
		return nil
	}
	loaded := map[string]bool{"/3D/3dmodel.model": true}
	var out []Tri
	var walk func(key string, m matrix, depth int)
	walk = func(key string, m matrix, depth int) {
		o := objs[key]
		if o == nil || depth > 6 || len(out) >= maxTris {
			return
		}
		for _, t := range o.tris {
			if len(out) >= maxTris {
				return
			}
			var r Tri
			for i := 0; i < 3; i++ {
				x, y, z := m.apply(float64(t[i*3]), float64(t[i*3+1]), float64(t[i*3+2]))
				r[i*3], r[i*3+1], r[i*3+2] = float32(x), float32(y), float32(z)
			}
			out = append(out, r)
		}
		for _, c := range o.comps {
			ckey := c.path + "#" + c.id
			if objs[ckey] == nil && !loaded[c.path] {
				loaded[c.path] = true
				if f := find(zr, c.path); f != nil {
					readModelFile(f, objs)
				}
			}
			walk(ckey, mul(c.m, m), depth+1)
		}
	}
	for _, it := range items {
		walk("/3D/3dmodel.model#"+it.id, it.m, 0)
	}
	return out
}

// ---- toolpath ----

// leftOut are the slicer's feature names that are not the model: the purge and wipe moves and the supports.
var leftOut = map[string]bool{"Custom": true, "Wipe": true, "Support": true, "Support interface": true, "Support transition": true}

// toolpathOf reads Metadata/plate_N.gcode and keeps the extrusion moves. Moves that are not part of the model (the purge line, wipes
// and supports) are left out where the slicer marks them with a ;TYPE: or ; FEATURE: line.
func toolpathOf(zr *zip.Reader, plate int, deadline time.Time) ([]Seg, error) {
	f := find(zr, fmt.Sprintf("Metadata/plate_%d.gcode", plate))
	if f == nil {
		return nil, ErrNothingToDraw
	}
	rc, err := f.Open()
	if err != nil {
		return nil, err
	}
	defer rc.Close()
	sc := bufio.NewScanner(io.LimitReader(rc, maxGcodeBytes))
	sc.Buffer(make([]byte, 1<<20), 1<<20)
	var segs []Seg
	var x, y, z, e float64
	absE, skipType := false, false
	n := 0
	stride := 1
	line := 0
	for sc.Scan() {
		line++
		if line&0xffff == 0 && time.Now().After(deadline) {
			return nil, fmt.Errorf("render: the toolpath took too long to read")
		}
		l := sc.Bytes()
		if len(l) == 0 {
			continue
		}
		if l[0] == ';' {
			if ls := string(l); strings.HasPrefix(ls, ";TYPE:") || strings.HasPrefix(ls, "; FEATURE:") {
				t := strings.TrimSpace(ls[strings.Index(ls, ":")+1:])
				skipType = leftOut[t]
			}
			continue
		}
		if l[0] != 'G' && l[0] != 'M' {
			continue
		}
		if i := indexByte(l, ';'); i >= 0 {
			l = l[:i]
		}
		fs := strings.Fields(string(l))
		if len(fs) == 0 {
			continue
		}
		switch fs[0] {
		case "M82":
			absE = true
			continue
		case "M83":
			absE = false
			continue
		case "G92":
			for _, w := range fs[1:] {
				if w[0] == 'E' {
					e, _ = strconv.ParseFloat(w[1:], 64)
				}
			}
			continue
		case "G0", "G1", "G2", "G3":
		default:
			continue
		}
		nx, ny, nz, ne := x, y, z, 0.0
		hasE := false
		for _, w := range fs[1:] {
			if len(w) < 2 {
				continue
			}
			v, err := strconv.ParseFloat(w[1:], 64)
			if err != nil {
				continue
			}
			switch w[0] {
			case 'X':
				nx = v
			case 'Y':
				ny = v
			case 'Z':
				nz = v
			case 'E':
				hasE = true
				if absE {
					ne = v - e
					e = v
				} else {
					ne = v
				}
			}
		}
		if hasE && ne > 0 && !skipType && (nx != x || ny != y) && !math.IsNaN(nx+ny+nz) {
			n++
			if n%stride == 0 {
				segs = append(segs, Seg{float32(x), float32(y), float32(nx), float32(ny), float32(nz)})
			}
			if len(segs) >= maxSegs { // too many: keep every second one from here on, and halve what we have
				half := segs[:0]
				for i := 0; i < len(segs); i += 2 {
					half = append(half, segs[i])
				}
				segs = half
				stride *= 2
			}
		}
		x, y, z = nx, ny, nz
	}
	if len(segs) == 0 {
		return nil, ErrNothingToDraw
	}
	return segs, nil
}

func indexByte(b []byte, c byte) int {
	for i, v := range b {
		if v == c {
			return i
		}
	}
	return -1
}
