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
	"image"
	_ "image/png"
	"io"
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

type Info struct {
	Plates []Plate `json:"plates"`
}

const maxPart = 8 << 20 // no single part we read may exceed 8 MB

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
	info := &Info{}
	for i, xp := range cfg.Plates {
		p := Plate{Index: i + 1}
		for _, m := range xp.Meta {
			switch m.Key {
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
	return info, nil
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
