package server

import (
	"bytes"
	"fmt"
	"log"
	"math"
	"net/http"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/printjob"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

// What the Tab5 and the web page say about the print that is running: who made the model, what it is, the filaments and the weight.
// The source is the print's 3MF: the Paddy library when the file came from there, otherwise the printer's own storage over FTPS,
// read once per print and kept in memory. With no file, only the name and the loaded spools are told: never made-up text.
type printFil struct {
	Type  string `json:"type"`
	Color string `json:"color"`
	Name  string `json:"name"` // "Red"
}

type printInfoOut struct {
	Job        string     `json:"job"`
	Title      string     `json:"title,omitempty"`
	Designer   string     `json:"designer,omitempty"`
	MakerWorld string     `json:"makerworld,omitempty"` // the model's MakerWorld page, only when the file says it came from there
	License    string     `json:"license,omitempty"`
	Filaments  []printFil `json:"filaments"`
	Grams      float64    `json:"grams,omitempty"`
	Plate      int        `json:"plate,omitempty"`
	Layers     int        `json:"layers,omitempty"`
	Plates     int        `json:"plates,omitempty"`    // how many plates the file has
	PartCount  int        `json:"partCount,omitempty"` // the parts on the printing plate
	Parts      []string   `json:"parts,omitempty"`     // the names of up to three of them
	LayerMM    float64    `json:"layerMM,omitempty"`
	NozzleMM   float64    `json:"nozzleMM,omitempty"`
	Source     string     `json:"source"` // library, printer or none
}

type piEntry struct {
	out printInfoOut
	at  time.Time
}

var (
	piMu     sync.Mutex
	piCache  = map[string]piEntry{}
	piFlight sync.Mutex // one lookup at a time: screens that ask together share the answer
)

const (
	piMax     = 64            // entries kept
	piHitTTL  = 6 * time.Hour // a file that was found
	piMissTTL = time.Minute   // a file that was not found: the printer may only have been offline
)

func (e piEntry) fresh() bool {
	ttl := piHitTTL
	if e.out.Source == "none" {
		ttl = piMissTTL
	}
	return time.Since(e.at) < ttl
}

func piGet(key string) (printInfoOut, bool) {
	piMu.Lock()
	defer piMu.Unlock()
	e, ok := piCache[key]
	return e.out, ok && e.fresh()
}

// piPut keeps an answer and drops old ones so the cache cannot grow without end.
func piPut(key string, out printInfoOut) {
	piMu.Lock()
	defer piMu.Unlock()
	piCache[key] = piEntry{out, time.Now()}
	for k, e := range piCache {
		if !e.fresh() {
			delete(piCache, k)
		}
	}
	for len(piCache) > piMax {
		oldest, at := "", time.Now()
		for k, e := range piCache {
			if e.at.Before(at) {
				oldest, at = k, e.at
			}
		}
		if oldest == "" {
			break
		}
		delete(piCache, oldest)
	}
}

const maxPrinterFile = 150 << 20

// The last 3MF read from the printer, kept so the picture of a print that did not start from the library can be served too.
var (
	piLoad     sync.Mutex // one read of the printer's file at a time
	piFileMu   sync.Mutex
	piFileBase string
	piFileData []byte
)

// printerData is the 3MF of the running print when it is only on the printer: the copy kept in memory, read once if needed.
func (s *Server) printerData(job string) ([]byte, bool) {
	piFileMu.Lock()
	have := strings.EqualFold(piFileBase, printjob.SubtaskName(job))
	data := piFileData
	piFileMu.Unlock()
	if !have {
		if s.printFile(job) == nil {
			return nil, false
		}
		piFileMu.Lock()
		data = piFileData
		piFileMu.Unlock()
	}
	return data, len(data) > 0
}

// printerThumb is the preview picture of the running print when its file is only on the printer.
func (s *Server) printerThumb(job string, plate int) ([]byte, bool) {
	sn := s.Store.Snapshot()
	if job == "" || !strings.EqualFold(printjob.SubtaskName(job), printjob.SubtaskName(sn.Job)) {
		return nil, false
	}
	data, ok := s.printerData(sn.Job)
	if !ok {
		return nil, false
	}
	b, err := threemf.Thumbnail(data, plate)
	if err != nil && plate != 1 { // the printer's plate number can be off by one from the file's: the first plate's picture beats none
		b, err = threemf.Thumbnail(data, 1)
	}
	return b, err == nil
}

// colorName names a color by its hue and lightness: enough to say Red PLA.
func colorName(hex string) string {
	hex = strings.TrimPrefix(strings.ToLower(hex), "#")
	if len(hex) < 6 {
		return ""
	}
	var r, g, b int
	if _, err := fmt.Sscanf(hex[:6], "%02x%02x%02x", &r, &g, &b); err != nil {
		return ""
	}
	rf, gf, bf := float64(r)/255, float64(g)/255, float64(b)/255
	mx, mn := math.Max(rf, math.Max(gf, bf)), math.Min(rf, math.Min(gf, bf))
	l, d := (mx+mn)/2, mx-mn
	switch {
	case l < 0.14:
		return "Black"
	case d < 0.10 && l > 0.86:
		return "White"
	case d < 0.12:
		if l > 0.6 {
			return "Light gray"
		}
		return "Gray"
	}
	var h float64
	switch mx {
	case rf:
		h = math.Mod((gf-bf)/d, 6)
	case gf:
		h = (bf-rf)/d + 2
	default:
		h = (rf-gf)/d + 4
	}
	h *= 60
	if h < 0 {
		h += 360
	}
	name := "Red"
	switch {
	case h < 15 || h >= 345:
		name = "Red"
	case h < 40:
		name = "Orange"
	case h < 70:
		name = "Yellow"
	case h < 165:
		name = "Green"
	case h < 200:
		name = "Teal"
	case h < 255:
		name = "Blue"
	case h < 290:
		name = "Purple"
	default:
		name = "Pink"
	}
	if name == "Orange" && l < 0.3 {
		name = "Brown"
	}
	return name
}

func (s *Server) printInfo(w http.ResponseWriter, r *http.Request) {
	sn := s.Store.Snapshot()
	out := printInfoOut{Job: sn.Job, Plate: sn.Plate, Layers: sn.Layers, Source: "none", Filaments: []printFil{}}
	if sn.Job == "" {
		writeJSON(w, out)
		return
	}
	key := sn.Job + "|" + sn.PrintID
	if o, ok := piGet(key); ok {
		writeJSON(w, o)
		return
	}
	piFlight.Lock()
	defer piFlight.Unlock()
	if o, ok := piGet(key); ok { // another screen asked first and has just filled it
		writeJSON(w, o)
		return
	}
	info := s.printFile(sn.Job)
	if info != nil {
		out.Source = "library"
		out.Title, out.Designer, out.License, out.MakerWorld = info.Model.Title, info.Model.Designer, info.Model.License, info.Model.MakerWorld
		out.Plates = len(info.Plates)
		out.LayerMM, out.NozzleMM = info.Project.LayerMM, info.Project.NozzleMM
		pl := sn.Plate
		if pl < 1 {
			pl = 1
		}
		if p, ok := info.Plate(pl); ok {
			out.Grams = math.Round(p.Grams*10) / 10
			out.Plate = p.Index
			out.PartCount = len(p.Objects)
			for _, o := range p.Objects {
				if len(out.Parts) < 3 && strings.TrimSpace(o.Name) != "" {
					out.Parts = append(out.Parts, strings.TrimSpace(o.Name))
				}
			}
			for _, f := range p.Filaments {
				out.Filaments = append(out.Filaments, printFil{Type: f.Type, Color: f.Color, Name: colorName(f.Color)})
			}
		}
	}
	if len(out.Filaments) == 0 { // no file: the spools the printer is using say it
		for _, t := range sn.Trays {
			if t.Active {
				out.Filaments = append(out.Filaments, printFil{Type: t.Type, Color: t.Color, Name: colorName(t.Color)})
			}
		}
	}
	piPut(key, out)
	writeJSON(w, out)
}

// printFile finds the 3MF of the running print: in the library, then in the printer's storage (cache and the top folder).
func (s *Server) printFile(job string) *threemf.Info {
	if s.jobs.Library != nil {
		if name, ok := s.jobs.Library.Find(job); ok {
			if inf, err := s.jobs.Library.Info(name); err == nil {
				return inf
			}
		}
	}
	if s.jobs.OpenFiles == nil {
		return nil
	}
	base := printjob.SubtaskName(job)
	// One download at a time. The details page, the home card and the Tab5 ask together; the printer takes one FTPS session well and a
	// second one at the same moment can be refused, which left the picture missing. The later callers wait and use what the first read.
	piLoad.Lock()
	defer piLoad.Unlock()
	piFileMu.Lock()
	cached := strings.EqualFold(piFileBase, base) && len(piFileData) > 0
	cdata := piFileData
	piFileMu.Unlock()
	if cached {
		if inf, err := threemf.Read(cdata); err == nil {
			return inf
		}
	}
	pf, err := s.jobs.OpenFiles()
	if err != nil {
		log.Printf("print info: could not open the printer's storage: %v", err)
		return nil
	}
	defer pf.Close()
	for _, dir := range []string{"cache", ""} {
		for _, ext := range []string{".gcode.3mf", ".3mf"} {
			name := base + ext
			if dir != "" {
				name = dir + "/" + name
			}
			var buf bytes.Buffer
			if err := pf.Retrieve(name, &buf, maxPrinterFile); err != nil {
				log.Printf("print info: %s is not on the printer or could not be read: %v", name, err)
				continue
			}
			inf, err := threemf.Read(buf.Bytes())
			if err != nil {
				log.Printf("print info: %s is not readable: %v", name, err)
				continue
			}
			log.Printf("print info: read %s from the printer (%d bytes)", name, buf.Len())
			piFileMu.Lock()
			piFileBase, piFileData = base, append([]byte(nil), buf.Bytes()...)
			piFileMu.Unlock()
			return inf
		}
	}
	return nil
}
