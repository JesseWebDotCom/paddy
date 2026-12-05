package library

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Damaged files in the library folder show up as "not sliced" and never stop the list from loading.
func TestDamagedFilesInTheLibrary(t *testing.T) {
	dir := t.TempDir()
	s, err := Open(dir)
	if err != nil {
		t.Fatal(err)
	}
	lib := filepath.Join(dir, "library")
	for name, body := range map[string]string{"empty.3mf": "", "text.3mf": "hello", "zip.3mf": "PK\x03\x04", ".hidden.3mf": "x", "ok name.txt": "x"} {
		os.WriteFile(filepath.Join(lib, name), []byte(body), 0o600)
	}
	l := s.List()
	if len(l) != 3 {
		t.Fatalf("expected the three .3mf files, got %d", len(l))
	}
	for _, it := range l {
		if it.Error == "" || len(it.Plates) != 0 {
			t.Errorf("%s should be marked not sliced: %+v", it.Name, it)
		}
		s.Thumb(it.Name, 1)
		s.Info(it.Name)
	}
	for _, bad := range []string{"", "../x.3mf", "a/b.3mf", "..", "x", "x.3mf\x00", "\x00"} {
		if n, err := Clean(bad); err == nil && (strings.ContainsAny(n, "/\\\x00") || strings.HasPrefix(n, ".")) {
			t.Errorf("Clean(%q) = %q: not a plain file name", bad, n)
		}
		s.Open(bad)
		s.Delete(bad)
	}
}
