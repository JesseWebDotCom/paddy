package server

import (
	"bytes"
	"errors"
	"image/jpeg"
	"io"
	"net/http/httptest"
	"strings"
	"sync"
	"sync/atomic"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/ftps"
)

// strictPrinter is a printer's storage that, like the real one, refuses a second session while one is open, and is slow.
type strictPrinter struct {
	files  map[string][]byte
	open   *int32
	opened *int32
}

func (p *strictPrinter) List(string) ([]ftps.Entry, error) { return nil, nil }
func (p *strictPrinter) Store(string, io.Reader) error     { return nil }
func (p *strictPrinter) Delete(string) error               { return nil }
func (p *strictPrinter) Close()                            { atomic.AddInt32(p.open, -1) }
func (p *strictPrinter) Retrieve(name string, w io.Writer, max int64) error {
	b, ok := p.files[name]
	if !ok {
		return errors.New("550 no such file")
	}
	time.Sleep(50 * time.Millisecond)
	_, err := w.Write(b)
	return err
}

// The running print is "AMS 2 Pro Lattice Dry Pods", a name with spaces whose file is only in the printer's cache folder, not in the
// library. The details page, the home card and the Tab5 all ask for its picture at once. They must all get the picture of the file,
// and the printer must see one download, not one per screen (a refused second session left the picture missing).
func TestThePictureOfAPrinterOnlyFileReachesEveryScreen(t *testing.T) {
	e := newEnv(t)
	job := "AMS 2 Pro Lattice Dry Pods"
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","subtask_name":"` + job + `","gcode_file":"` + job + `.gcode.3mf"}}`))
	var open, opened int32
	e.s.jobs.OpenFiles = func() (PrinterFiles, error) {
		if atomic.AddInt32(&open, 1) > 1 {
			atomic.AddInt32(&open, -1)
			return nil, errors.New("421 too many sessions")
		}
		atomic.AddInt32(&opened, 1)
		return &strictPrinter{files: map[string][]byte{"cache/" + job + ".3mf": threeMFWith(benchyLikePicture())}, open: &open, opened: &opened}, nil
	}

	var wg sync.WaitGroup
	codes := make([]int, 4)
	bodies := make([][]byte, 4)
	for i := range codes {
		wg.Add(1)
		go func(i int) {
			defer wg.Done()
			w := httptest.NewRecorder()
			e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/library/thumb?name="+strings.ReplaceAll(job, " ", "%20")+"&plate=1&fmt=jpg&w=256", nil))
			codes[i], bodies[i] = w.Code, w.Body.Bytes()
		}(i)
	}
	wg.Wait()
	for i, c := range codes {
		if c != 200 {
			t.Fatalf("screen %d got %d instead of the picture", i, c)
		}
		if _, err := jpeg.Decode(bytes.NewReader(bodies[i])); err != nil {
			t.Fatalf("screen %d: not a JPEG: %v", i, err)
		}
	}
	if n := atomic.LoadInt32(&opened); n != 1 {
		t.Fatalf("the printer was opened %d times, want 1", n)
	}

	// the printer's plate number can be off from the file's: still the picture, not the cube
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/library/thumb?name="+strings.ReplaceAll(job, " ", "%20")+"&plate=2&fmt=jpg&w=256", nil))
	if w.Code != 200 {
		t.Fatalf("plate 2 of a one-plate file: %d", w.Code)
	}
}
