package server

import (
	"bytes"
	"log"
	"math"
	"net/http"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/health"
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
	JobNozzleC int        `json:"jobNozzleC,omitempty"` // the temperatures the print's own settings ask for (the temperature sheet's Job chip)
	JobBedC    int        `json:"jobBedC,omitempty"`
	Source     string     `json:"source"` // library, printer or none
	// TipType is the material the door and air tips go by, and TipFrom says where it came from (the job's filaments, the spool in use, the job's
	// temperatures, or the nozzle's live target), so every screen shows the same tip and Details can say why. Empty when nothing is known.
	TipType string `json:"tipType,omitempty"`
	TipFrom string `json:"tipFrom,omitempty"`
	TipConf string `json:"tipConf,omitempty"` // high, medium or low: how sure the source is
}

// pickPlate finds the plate of the running print in a file. The printer's plate number can be missing (0) or name a plate the file does not
// have (a file with only plate 3 in it), so: the named plate, else the only plate, else the first.
func pickPlate(info *threemf.Info, want int) (*threemf.Plate, bool) {
	if info == nil || len(info.Plates) == 0 {
		return nil, false
	}
	if want >= 1 {
		if p, ok := info.Plate(want); ok {
			return p, true
		}
	}
	return &info.Plates[0], true
}

// Enclosure-class filaments (ABS, ASA, PC and the like) are printed with the door closed; the job's own temperatures give them away when no list says so.
const (
	enclosureNozzleC = 245
	enclosureBedC    = 85
)

// trayMaterial names the material of a spool: its type when that says something, else the maker's profile id (GFA is Bambu PLA, GFB ABS and ASA,
// GFG PETG, GFC PC, GFU TPU, GFN nylon), else the product line's words, else the nozzle temperature its tag asks for. "" when none of them can.
func trayMaterial(t bambu.Tray) (string, string) {
	if ty := strings.TrimSpace(t.Type); ty != "" && !strings.EqualFold(ty, "unknown") {
		return ty, "high"
	}
	prof := strings.ToUpper(t.Profile)
	if strings.HasPrefix(prof, "GF") && len(prof) >= 3 {
		switch prof[2] {
		case 'A':
			return "PLA", "medium"
		case 'B':
			if prof == "GFB01" || strings.Contains(strings.ToUpper(t.Sub), "ASA") {
				return "ASA", "medium"
			}
			return "ABS", "medium"
		case 'G':
			return "PETG", "medium"
		case 'C':
			return "PC", "medium"
		case 'U':
			return "TPU", "medium"
		case 'N':
			return "PA", "medium"
		}
	}
	sub := strings.ToUpper(t.Sub)
	for _, m := range []string{"ABS", "ASA", "PETG", "PLA", "PC", "TPU"} {
		if strings.Contains(sub, m) {
			return m, "medium"
		}
	}
	if t.TempMax >= enclosureNozzleC {
		return "ABS", "low"
	}
	return "", ""
}

// enclosed says whether a material is printed with the door closed (ABS, ASA, PC, nylon and their blends).
func enclosed(m string) bool {
	m = strings.ToUpper(m)
	for _, e := range []string{"ABS", "ASA", "PC", "PA"} {
		if m == e || strings.HasPrefix(m, e+"-") {
			return true
		}
	}
	return false
}

// tipSource decides the material the tips go by, in this order: the spool the printer says is feeding (tray_now, or the external spool when it
// says 254), the job's filament list, the temperatures the job asks for, the nozzle's live target while printing. When the first two disagree
// the stricter one (the enclosed material) wins, so a wrong tip never tells someone to open the door on ABS. conf is high (the spool's own type),
// medium (a profile id, the job's list) or low (temperatures). It returns "" when nothing says.
func tipSource(out printInfoOut, sn bambu.State) (typ, from, conf string) {
	spool, sconf, sfrom := "", "", ""
	for _, t := range sn.Trays {
		if t.Active {
			if m, c := trayMaterial(t); m != "" {
				spool, sconf, sfrom = m, c, "the spool in use"
			}
		}
	}
	if spool == "" && sn.Ext != nil && sn.Ext.Active {
		if m, c := trayMaterial(*sn.Ext); m != "" {
			spool, sconf, sfrom = m, c, "the external spool"
		}
	}
	job := ""
	for _, f := range out.Filaments {
		if f.Type != "" {
			job = f.Type
			break
		}
	}
	switch {
	case spool != "" && job != "" && enclosed(job) && !enclosed(spool):
		return job, "the job's filaments", "medium"
	case spool != "":
		return spool, sfrom, sconf
	case job != "":
		return job, "the job's filaments", "medium"
	}
	if out.JobNozzleC >= enclosureNozzleC || out.JobBedC >= enclosureBedC {
		return "ABS", "the job's temperatures", "low"
	}
	if sn.Phase == "printing" && sn.Nozzle.Target >= enclosureNozzleC {
		return "ABS", "the nozzle's temperature", "low"
	}
	return "", "", ""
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

// colorName names a color by its hue and lightness: enough to say Red PLA. The one definition is health.ColorName.
func colorName(hex string) string { return health.ColorName(hex) }

func (s *Server) printInfo(w http.ResponseWriter, r *http.Request) {
	sn := s.Store.Snapshot()
	reply := func(o printInfoOut) { // the tip's material is decided at answer time: the live nozzle target can arrive after the file was read
		o.TipType, o.TipFrom, o.TipConf = tipSource(o, sn)
		if o.TipType != "" {
			logTipSource(sn.Job+"|"+sn.PrintID, o.TipType, o.TipFrom)
		}
		writeJSON(w, o)
	}
	out := printInfoOut{Job: sn.Job, Plate: sn.Plate, Layers: sn.Layers, Source: "none", Filaments: []printFil{}}
	if sn.Job == "" {
		reply(out)
		return
	}
	key := sn.Job + "|" + sn.PrintID
	if o, ok := piGet(key); ok {
		reply(o)
		return
	}
	piFlight.Lock()
	defer piFlight.Unlock()
	if o, ok := piGet(key); ok { // another screen asked first and has just filled it
		reply(o)
		return
	}
	info := s.printFile(sn.Job)
	if info != nil {
		out.Source = "library"
		out.Title, out.Designer, out.License, out.MakerWorld = info.Model.Title, info.Model.Designer, info.Model.License, info.Model.MakerWorld
		out.Plates = len(info.Plates)
		out.LayerMM, out.NozzleMM = info.Project.LayerMM, info.Project.NozzleMM
		out.JobNozzleC, out.JobBedC = info.Project.NozzleC, info.Project.BedC
		if p, ok := pickPlate(info, sn.Plate); ok {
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
	reply(out)
}

var tipLogged sync.Map

// logTipSource writes down which source the tips used for a print, once per print and source.
func logTipSource(key, typ, from string) {
	if v, ok := tipLogged.Load(key); ok && v == typ+"|"+from {
		return
	}
	tipLogged.Store(key, typ+"|"+from)
	log.Printf("print tips: %s from %s", typ, from)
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

// JobGrams is the filament weight the running or just-finished job asks for, from the cached file info; 0 when it was never read.
func (s *Server) JobGrams(sn bambu.State) float64 {
	if o, ok := piGet(sn.Job + "|" + sn.PrintID); ok {
		return o.Grams
	}
	return 0
}
