package demo

import (
	"io"
	"sync"

	"github.com/JesseWebDotCom/paddy/internal/ftps"
)

// Files is a pretend printer storage for the demo.
type Files struct {
	mu    sync.Mutex
	files map[string]int64
}

func NewFiles() *Files { return &Files{files: map[string]int64{}} }

func (f *Files) Close() {}

func (f *Files) List(dir string) ([]ftps.Entry, error) {
	f.mu.Lock()
	defer f.mu.Unlock()
	var out []ftps.Entry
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
