package demo

import (
	"bytes"
	"io"
	"net/textproto"
	"strings"
	"sync"

	"github.com/JesseWebDotCom/paddy/internal/ftps"
)

// Files is a pretend printer storage for the demo.
type Files struct {
	mu    sync.Mutex
	files map[string]int64
	// tl is the pretend SD card's timelapse folder: name to bytes. NoSD pretends there is no card (the folder does not answer).
	tl   map[string][]byte
	NoSD bool
}

// fakeMP4 is a few bytes that look like the start of an MP4; the demo cannot make a real video.
func fakeMP4(n int) []byte {
	return append([]byte("\x00\x00\x00\x18ftypisom\x00\x00\x02\x00isomiso2"), bytes.Repeat([]byte{0}, n)...)
}

func NewFiles() *Files {
	return &Files{files: map[string]int64{}, tl: map[string][]byte{
		"video_2026-12-03_18-02-11.mp4": fakeMP4(1 << 20),
		"video_2026-12-04_21-10-03.mp4": fakeMP4(3 << 19),
	}}
}

// AddTimelapse puts a video on the pretend SD card (a finished print).
func (f *Files) AddTimelapse(name string, b []byte) {
	f.mu.Lock()
	f.tl[name] = b
	f.mu.Unlock()
}

// Timelapses is how many videos are on the pretend card.
func (f *Files) Timelapses() int { f.mu.Lock(); defer f.mu.Unlock(); return len(f.tl) }

func (f *Files) Retrieve(name string, w io.Writer, max int64) error {
	name = strings.TrimPrefix(name, "timelapse/")
	f.mu.Lock()
	b, ok := f.tl[name]
	f.mu.Unlock()
	if !ok {
		return &textproto.Error{Code: 550, Msg: "no such file"}
	}
	if max > 0 && int64(len(b)) > max {
		return io.ErrShortBuffer
	}
	_, err := w.Write(b)
	return err
}

func (f *Files) Delete(name string) error {
	name = strings.TrimPrefix(name, "timelapse/")
	f.mu.Lock()
	defer f.mu.Unlock()
	if _, ok := f.tl[name]; !ok {
		return &textproto.Error{Code: 550, Msg: "no such file"}
	}
	delete(f.tl, name)
	return nil
}

func (f *Files) Close() {}

func (f *Files) List(dir string) ([]ftps.Entry, error) {
	f.mu.Lock()
	defer f.mu.Unlock()
	var out []ftps.Entry
	if dir == "timelapse" {
		if f.NoSD {
			return nil, &textproto.Error{Code: 550, Msg: "no such directory"}
		}
		for n, b := range f.tl {
			out = append(out, ftps.Entry{Name: n, Size: int64(len(b))})
		}
		return out, nil
	}
	if dir == "" {
		for n, sz := range f.files {
			out = append(out, ftps.Entry{Name: n, Size: sz})
		}
	}
	return out, nil
}

func (f *Files) Store(name string, r io.Reader) error {
	n, err := io.Copy(io.Discard, r)
	f.mu.Lock()
	f.files[name] = n
	f.mu.Unlock()
	return err
}
