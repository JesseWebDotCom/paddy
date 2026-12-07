package server

import (
	"bytes"
	"context"
	"fmt"
	"image"
	"io"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/mwcover"
	"github.com/JesseWebDotCom/paddy/internal/printjob"
	"github.com/JesseWebDotCom/paddy/internal/render"
	"github.com/JesseWebDotCom/paddy/internal/threemf"
)

// The picture of a print comes from the first of these that has one:
//
//  1. the slicer's own plate picture inside the file (unless it is blank);
//  2. the model's cover on MakerWorld, when the file came from there, the owner has not turned the lookup off, and the cover was found
//     (asked once, kept on disk);
//  3. a picture Paddy draws from the file: its mesh, or for a sliced file the printer's toolpath.
//
// Every screen asks the one thumb endpoint, so the web app and the Tab5 get the same picture. The header X-Paddy-Picture says which.
const (
	picFile   = "file"
	picMW     = "makerworld"
	picRender = "render"
)

// SetPictureCache says where MakerWorld covers are kept. Without it the lookup never happens.
func (s *Server) SetPictureCache(dir string) { s.picDir = dir }

var designIDRe = regexp.MustCompile(`/models/(\d+)`)

// blankPicture is true when a plate picture shows nothing: fully see-through, or one flat color. A sliced file of a tiny or black model
// can have such a picture.
func blankPicture(b []byte) bool {
	im, _, err := image.Decode(bytes.NewReader(b))
	if err != nil {
		return true
	}
	bd := im.Bounds()
	var ink, total int
	var fr, fg, fb uint32
	first := true
	for y := bd.Min.Y; y < bd.Max.Y; y += 2 {
		for x := bd.Min.X; x < bd.Max.X; x += 2 {
			total++
			r, g, bl, a := im.At(x, y).RGBA()
			if a>>8 < 16 {
				continue
			}
			if first {
				fr, fg, fb, first = r, g, bl, false
			}
			if abs32(r, fr)+abs32(g, fg)+abs32(bl, fb) > 0x3000 {
				ink++
			}
		}
	}
	return total == 0 || ink*200 < total // fewer than half a percent of the pixels differ
}

func abs32(a, b uint32) uint32 {
	if a > b {
		return a - b
	}
	return b - a
}

// pictureFile is a print file opened for reading in place.
type pictureFile struct {
	ra    io.ReaderAt
	size  int64
	stamp string // changes when the file does
	info  *threemf.Info
	close func()
}

// openPictureFile finds the 3MF for a name: the library first, then the printer's own storage when the name is the running print.
func (s *Server) openPictureFile(name string) *pictureFile {
	if s.jobs.Library != nil {
		for _, cand := range []string{name, name + ".gcode.3mf", name + ".3mf"} {
			p, ok := s.jobs.Library.File(cand)
			if !ok {
				continue
			}
			f, err := os.Open(p)
			if err != nil {
				continue
			}
			st, _ := f.Stat()
			info, _ := s.jobs.Library.Info(cand)
			return &pictureFile{ra: f, size: st.Size(), stamp: fmt.Sprintf("lib|%s|%d|%d", cand, st.Size(), st.ModTime().UnixNano()), info: info, close: func() { f.Close() }}
		}
	}
	sn := s.Store.Snapshot()
	if name == "" || !strings.EqualFold(printjob.SubtaskName(name), printjob.SubtaskName(sn.Job)) {
		return nil
	}
	data, ok := s.printerData(sn.Job)
	if !ok {
		return nil
	}
	info, _ := threemf.Read(data)
	return &pictureFile{ra: bytes.NewReader(data), size: int64(len(data)), stamp: fmt.Sprintf("printer|%s|%d", printjob.SubtaskName(sn.Job), len(data)), info: info, close: func() {}}
}

// activePlate: when the picture asked for is the print that is running (or being prepared or paused), it is the picture of the plate the printer
// reports (gcode_file Metadata/plate_N.gcode), whatever plate the screen asked for, and the MakerWorld cover is never used for it: that cover
// is the model's marketing picture, not the plate on the bed. Everything else (library and Find tiles) is unchanged.
func (s *Server) activePlate(name string, asked int) (plate int, active bool) {
	sn := s.Store.Snapshot()
	if name == "" || sn.Job == "" || (sn.Phase != "printing" && sn.Phase != "prepare" && sn.Phase != "paused") {
		return asked, false
	}
	if !strings.EqualFold(printjob.SubtaskName(name), printjob.SubtaskName(sn.Job)) {
		return asked, false
	}
	if sn.Plate > 0 {
		return sn.Plate, true
	}
	return asked, true
}

// ladder returns the picture for a file name and plate: the bytes (PNG or JPEG) and which rung gave it.
func (s *Server) ladder(ctx context.Context, name string, plate int, embedded []byte, active bool) ([]byte, string) {
	if len(embedded) > 0 && !blankPicture(embedded) {
		return embedded, picFile
	}
	pf := s.openPictureFile(name)
	if pf == nil {
		if len(embedded) > 0 {
			return embedded, picFile // nothing better can be made without the file
		}
		return nil, ""
	}
	defer pf.close()
	if !active && s.jobs.Settings != nil && s.jobs.Settings.Get().MWPics && s.picDir != "" && pf.info != nil && pf.info.Model.MakerWorld != "" {
		if m := designIDRe.FindStringSubmatch(pf.info.Model.MakerWorld); m != nil {
			cctx, cancel := context.WithTimeout(ctx, 25*time.Second)
			f := &mwcover.Fetcher{Dir: filepath.Join(s.picDir, "mwcover")}
			b, err := f.Get(cctx, m[1])
			cancel()
			if err == nil && len(b) > 0 {
				return b, picMW
			}
		}
	}
	color := ""
	if pf.info != nil {
		if p, ok := pf.info.Plate(plate); ok && len(p.Filaments) > 0 {
			color = p.Filaments[0].Color
		}
	}
	key := fmt.Sprintf("%s|%d|%s", pf.stamp, plate, color)
	s.renderMu.Lock()
	defer s.renderMu.Unlock()
	if b, ok := s.renders[key]; ok {
		return b, picRender
	}
	b, _, err := render.Picture(pf.ra, pf.size, plate, color)
	if err != nil {
		if len(embedded) > 0 {
			return embedded, picFile
		}
		return nil, ""
	}
	if s.renders == nil || len(s.renders) >= 32 {
		s.renders = map[string][]byte{}
	}
	s.renders[key] = b
	return b, picRender
}
