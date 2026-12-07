// Package threemf reads what Paddy needs from a sliced Bambu Lab ".gcode.3mf"
// file: the plates, how long each takes, the filament it uses, the objects on
// it (so they can be skipped), and the preview picture.
//
// A .3mf is a zip file. Bambu Studio writes Metadata/slice_info.config (XML),
// Metadata/plate_N.png (the preview) and Metadata/plate_N.json (object
// positions). The layout comes from files Bambu Studio writes; a file from
// another slicer will simply have less in it.
package threemf

import (
	"archive/zip"
	"bytes"
	"encoding/json"
	"encoding/xml"
	"errors"
	"fmt"
	"html"
	"image"
	_ "image/png"
	"io"
	"regexp"
	"sort"
	"strconv"
	"strings"
)

type Filament struct {
	ID    int     `json:"id"` // 1-based slot in the slicer
	Type  string  `json:"type"`
	Color string  `json:"color"`
	UsedM float64 `json:"usedM"`
	UsedG float64 `json:"usedG"`
}

type Object struct {
	ID      int       `json:"id"`
	Name    string    `json:"name"`
	Skipped bool      `json:"skipped"`
	BBox    []float64 `json:"bbox,omitempty"` // x1,y1,x2,y2 in preview picture pixels
}

type Plate struct {
	Index     int        `json:"index"`
	Seconds   int        `json:"seconds"`
	Grams     float64    `json:"grams"`
	Filaments []Filament `json:"filaments"`
	Objects   []Object   `json:"objects"`
	HasThumb  bool       `json:"hasThumb"`
	HasGcode  bool       `json:"hasGcode"`
	ImageW    int        `json:"imageW,omitempty"`
	ImageH    int        `json:"imageH,omitempty"`
}

// Project is what the file says about the printer it was sliced for and how. Every field may be
// empty or zero: a file from another slicer, or an older Studio, says less.
type Project struct {
	PrinterModel string  `json:"printerModel,omitempty"` // as written: "C12" or "Bambu Lab P1S"
	NozzleMM     float64 `json:"nozzleMM,omitempty"`
	NozzleC      int     `json:"nozzleC,omitempty"` // the nozzle temperature the first filament asks for
	BedC         int     `json:"bedC,omitempty"`    // the bed temperature for the plate type the file was sliced for
	LayerMM      float64 `json:"layerMM,omitempty"` // the layer height, 0.2 for example
	BedMM        float64 `json:"bedMM,omitempty"`   // the plate it was sliced for, the long side
	BedType      string  `json:"bedType,omitempty"`
	Support      bool    `json:"support,omitempty"`
	Brim         bool    `json:"brim,omitempty"`
}

// Model is what the model's author wrote in 3D/3dmodel.model. Any of it may be empty.
type Model struct {
	Title       string `json:"title,omitempty"`
	Description string `json:"description,omitempty"`
	Designer    string `json:"designer,omitempty"`
	License     string `json:"license,omitempty"`
	// MakerWorld is the model's page, when the file came from MakerWorld (it has a DesignModelId) and the author's description links to
	// it. The file carries no plain model number, so this is the author's own link, taken as written.
	MakerWorld string `json:"makerworld,omitempty"`
}

var makerworldLink = regexp.MustCompile(`makerworld\.com/(?:[a-z]{2}(?:-[A-Za-z]+)?/)?models/\d+[A-Za-z0-9-]*(?:#profileId-\d+)?`)

type Info struct {
	Plates  []Plate `json:"plates"`
	Project Project `json:"project"`
	Model   Model   `json:"model"`
}

const maxPart = 8 << 20 // no single part we read may exceed 8 MB
const maxPlates = 64    // a real project has a handful; each plate reads its picture and boxes

var ErrNotSliced = errors.New("This file has no print information. Slice it in Bambu Studio and export the .gcode.3mf file.")

type xmlMeta struct {
	Key   string `xml:"key,attr"`
	Value string `xml:"value,attr"`
}
type xmlObj struct {
	ID      int    `xml:"identify_id,attr"`
	Name    string `xml:"name,attr"`
	Skipped string `xml:"skipped,attr"`
}
type xmlFil struct {
	ID    int     `xml:"id,attr"`
	Type  string  `xml:"type,attr"`
	Color string  `xml:"color,attr"`
	UsedM float64 `xml:"used_m,attr"`
	UsedG float64 `xml:"used_g,attr"`
}
type xmlPlate struct {
	Meta      []xmlMeta `xml:"metadata"`
	Objects   []xmlObj  `xml:"object"`
	Filaments []xmlFil  `xml:"filament"`
}
type xmlConfig struct {
	Plates []xmlPlate `xml:"plate"`
}

func readPart(f *zip.File) ([]byte, error) {
	if f.UncompressedSize64 > maxPart {
		return nil, fmt.Errorf("%s is too large", f.Name)
	}
	rc, err := f.Open()
	if err != nil {
		return nil, err
	}
	defer rc.Close()
	return io.ReadAll(io.LimitReader(rc, maxPart+1))
}

func index(zr *zip.Reader) map[string]*zip.File {
	m := map[string]*zip.File{}
	for _, f := range zr.File {
		m[f.Name] = f
	}
	return m
}

// Read parses a .3mf held in memory.
func Read(data []byte) (*Info, error) { return ReadFrom(bytes.NewReader(data), int64(len(data))) }

// ReadFrom parses a .3mf from a file or buffer without loading all of it.
func ReadFrom(r io.ReaderAt, size int64) (*Info, error) {
	zr, err := zip.NewReader(r, size)
	if err != nil {
		return nil, errors.New("This is not a .3mf file.")
	}
	if len(zr.File) > 5000 {
		return nil, errors.New("This .3mf has too many parts.")
	}
	parts := index(zr)
	sf := parts["Metadata/slice_info.config"]
	if sf == nil {
		return nil, ErrNotSliced
	}
	raw, err := readPart(sf)
	if err != nil {
		return nil, err
	}
	var cfg xmlConfig
	if err := xml.Unmarshal(raw, &cfg); err != nil || len(cfg.Plates) == 0 {
		return nil, ErrNotSliced
	}
	if len(cfg.Plates) > maxPlates {
		return nil, errors.New("This .3mf has too many plates.")
	}
	info := &Info{}
	for i, xp := range cfg.Plates {
		p := Plate{Index: i + 1}
		for _, m := range xp.Meta {
			switch m.Key {
			case "printer_model_id":
				if info.Project.PrinterModel == "" {
					info.Project.PrinterModel = strings.TrimSpace(m.Value)
				}
			case "nozzle_diameters":
				if n, err := strconv.ParseFloat(strings.TrimSpace(m.Value), 64); err == nil && info.Project.NozzleMM == 0 {
					info.Project.NozzleMM = n
				}
			case "support_used":
				if m.Value == "true" {
					info.Project.Support = true
				}
			case "index":
				if n, err := strconv.Atoi(m.Value); err == nil && n > 0 {
					p.Index = n
				}
			case "prediction":
				if n, err := strconv.ParseFloat(m.Value, 64); err == nil {
					p.Seconds = int(n)
				}
			case "weight":
				p.Grams, _ = strconv.ParseFloat(m.Value, 64)
			}
		}
		for _, f := range xp.Filaments {
			p.Filaments = append(p.Filaments, Filament{f.ID, f.Type, strings.ToLower(f.Color), f.UsedM, f.UsedG})
		}
		if p.Grams == 0 {
			for _, f := range p.Filaments {
				p.Grams += f.UsedG
			}
		}
		for _, o := range xp.Objects {
			p.Objects = append(p.Objects, Object{ID: o.ID, Name: o.Name, Skipped: o.Skipped == "true"})
		}
		name := fmt.Sprintf("Metadata/plate_%d", p.Index)
		if tf := parts[name+".png"]; tf != nil {
			p.HasThumb = true
			if b, err := readPart(tf); err == nil {
				if c, _, err := image.DecodeConfig(bytes.NewReader(b)); err == nil {
					p.ImageW, p.ImageH = c.Width, c.Height
				}
			}
		}
		p.HasGcode = parts[name+".gcode"] != nil
		if jf := parts[name+".json"]; jf != nil {
			if b, err := readPart(jf); err == nil {
				attachBoxes(&p, b)
			}
		}
		info.Plates = append(info.Plates, p)
	}
	sort.Slice(info.Plates, func(i, j int) bool { return info.Plates[i].Index < info.Plates[j].Index })
	if mf := parts["3D/3dmodel.model"]; mf != nil {
		if b, err := readPart(mf); err == nil {
			info.Model = readModel(b)
		}
	}
	if pf := parts["Metadata/project_settings.config"]; pf != nil {
		if b, err := readPart(pf); err == nil {
			readProject(&info.Project, b)
		}
	}
	return info, nil
}

// readProject takes what it can from Metadata/project_settings.config, a JSON file Bambu Studio writes.
func readProject(p *Project, raw []byte) {
	var j map[string]json.RawMessage
	if json.Unmarshal(raw, &j) != nil {
		return
	}
	str := func(k string) string {
		var s string
		if json.Unmarshal(j[k], &s) == nil {
			return s
		}
		var l []string
		if json.Unmarshal(j[k], &l) == nil && len(l) > 0 {
			return l[0]
		}
		return ""
	}
	if p.PrinterModel == "" || strings.HasPrefix(strings.ToLower(p.PrinterModel), "bambu") == false {
		if m := str("printer_model"); m != "" {
			p.PrinterModel = m
		}
	}
	if p.NozzleMM == 0 {
		if n, err := strconv.ParseFloat(strings.TrimSpace(str("nozzle_diameter")), 64); err == nil {
			p.NozzleMM = n
		}
	}
	if n, err := strconv.ParseFloat(strings.TrimSpace(str("layer_height")), 64); err == nil && n > 0 {
		p.LayerMM = n
	}
	p.BedType = str("curr_bed_type")
	if n, err := strconv.Atoi(strings.TrimSpace(str("nozzle_temperature"))); err == nil && n > 0 {
		p.NozzleC = n
	}
	bt := strings.ToLower(p.BedType)
	key := "hot_plate_temp"
	switch {
	case strings.Contains(bt, "cool"):
		key = "cool_plate_temp"
	case strings.Contains(bt, "engineering"):
		key = "eng_plate_temp"
	case strings.Contains(bt, "textured"):
		key = "textured_plate_temp"
	}
	if n, err := strconv.Atoi(strings.TrimSpace(str(key))); err == nil && n > 0 {
		p.BedC = n
	}
	if v := str("enable_support"); v == "1" || v == "true" {
		p.Support = true
	}
	if bt := str("brim_type"); bt != "" && bt != "no_brim" {
		p.Brim = true
	}
	var area []string
	if json.Unmarshal(j["printable_area"], &area) == nil {
		var maxX, maxY float64
		for _, pt := range area { // "256x0"
			xy := strings.SplitN(pt, "x", 2)
			if len(xy) != 2 {
				continue
			}
			x, _ := strconv.ParseFloat(xy[0], 64)
			y, _ := strconv.ParseFloat(xy[1], 64)
			maxX, maxY = max(maxX, x), max(maxY, y)
		}
		p.BedMM = max(maxX, maxY)
	}
}

func attachBoxes(p *Plate, raw []byte) {
	var j struct {
		Boxes []struct {
			ID   int       `json:"id"`
			Name string    `json:"name"`
			BBox []float64 `json:"bbox"`
		} `json:"bbox_objects"`
	}
	if json.Unmarshal(raw, &j) != nil {
		return
	}
	for _, b := range j.Boxes {
		if len(b.BBox) != 4 {
			continue
		}
		for i := range p.Objects {
			if p.Objects[i].ID == b.ID {
				p.Objects[i].BBox = b.BBox
			}
		}
	}
}

// Thumbnail returns the preview picture of a plate (PNG).
func Thumbnail(data []byte, plate int) ([]byte, error) {
	return ThumbnailFrom(bytes.NewReader(data), int64(len(data)), plate)
}

// ThumbnailFrom is Thumbnail for a file.
func ThumbnailFrom(r io.ReaderAt, size int64, plate int) ([]byte, error) {
	zr, err := zip.NewReader(r, size)
	if err != nil {
		return nil, errors.New("This is not a .3mf file.")
	}
	f := index(zr)[fmt.Sprintf("Metadata/plate_%d.png", plate)]
	if f == nil {
		return nil, errors.New("This plate has no preview picture.")
	}
	return readPart(f)
}

// Plate finds one plate by its number.
func (i *Info) Plate(n int) (*Plate, bool) {
	for k := range i.Plates {
		if i.Plates[k].Index == n {
			return &i.Plates[k], true
		}
	}
	return nil, false
}

// readModel takes the Title, Description, Designer and License metadata from 3D/3dmodel.model. It stops at the first mesh, so a big model costs nothing.
func readModel(raw []byte) (m Model) {
	link, fromMW := "", false
	defer func() {
		if fromMW && link != "" {
			m.MakerWorld = "https://" + link
		}
	}()
	dec := xml.NewDecoder(bytes.NewReader(raw))
	for {
		tok, err := dec.Token()
		if err != nil {
			return m
		}
		se, ok := tok.(xml.StartElement)
		if !ok {
			continue
		}
		if se.Name.Local == "resources" {
			return m
		}
		if se.Name.Local != "metadata" {
			continue
		}
		name := ""
		for _, a := range se.Attr {
			if a.Name.Local == "name" {
				name = a.Value
			}
		}
		var val string
		if dec.DecodeElement(&val, &se) != nil {
			return m
		}
		if strings.EqualFold(name, "description") && link == "" {
			t := val
			for i := 0; i < 4; i++ { // the author's HTML is often escaped more than once
				u := html.UnescapeString(t)
				if u == t {
					break
				}
				t = u
			}
			link = makerworldLink.FindString(t)
		}
		if strings.EqualFold(name, "DesignModelId") && strings.TrimSpace(val) != "" {
			fromMW = true
		}
		val = CleanText(val)
		if len(val) > 600 {
			val = val[:600]
		}
		switch strings.ToLower(name) {
		case "title":
			m.Title = val
		case "description":
			m.Description = val
		case "designer":
			m.Designer = val
		case "license":
			m.License = val
		}
	}
}

var htmlTag = regexp.MustCompile(`<[^>]*>`)

// CleanText makes text from a model's metadata fit to show: HTML entities are decoded (even when they were escaped twice),
// tags are dropped and white space is collapsed. A name, an author or a summary never shows "&lt;p&gt;".
func CleanText(s string) string {
	for i := 0; i < 4; i++ {
		u := html.UnescapeString(s)
		if u == s {
			break
		}
		s = u
	}
	s = htmlTag.ReplaceAllString(s, " ")
	return strings.Join(strings.Fields(s), " ")
}
