package library

import (
	"archive/zip"
	"bytes"
	"strings"
	"testing"
)

func sliced(t *testing.T) []byte {
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	w, _ := zw.Create("Metadata/slice_info.config")
	w.Write([]byte(`<config><plate><metadata key="index" value="1"/><metadata key="prediction" value="600"/><filament id="1" type="PLA" color="#ffffff" used_g="5" used_m="1"/></plate></config>`))
	w, _ = zw.Create("Metadata/plate_1.gcode")
	w.Write([]byte("G1"))
	zw.Close()
	return b.Bytes()
}

func TestSaveListFindAndDelete(t *testing.T) {
	s, _ := Open(t.TempDir())
	it, err := s.Save("Benchy.gcode.3mf", bytes.NewReader(sliced(t)))
	if err != nil || it.Name != "Benchy.gcode.3mf" || len(it.Plates) != 1 || it.Plates[0].Seconds != 600 {
		t.Fatalf("save: %+v %v", it, err)
	}
	if l := s.List(); len(l) != 1 || l[0].Name != "Benchy.gcode.3mf" {
		t.Fatalf("list: %+v", l)
	}
	if n, ok := s.Find("benchy"); !ok || n != "Benchy.gcode.3mf" {
		t.Fatalf("find: %q %v", n, ok)
	}
	if _, ok := s.Find("nothing"); ok {
		t.Fatal("found a file that is not there")
	}
	f, size, sum, err := s.Open("Benchy.gcode.3mf")
	if err != nil || size == 0 || len(sum) != 32 {
		t.Fatalf("open: %d %q %v", size, sum, err)
	}
	f.Close()
	if err := s.Delete("Benchy.gcode.3mf"); err != nil || len(s.List()) != 0 {
		t.Fatalf("delete: %v", err)
	}
}

func TestRefusesBadUploadsAndNames(t *testing.T) {
	s, _ := Open(t.TempDir())
	if _, err := s.Save("notes.txt", strings.NewReader("hi")); err == nil {
		t.Fatal("accepted a text file")
	}
	if _, err := s.Save("fake.3mf", strings.NewReader("not a zip")); err == nil {
		t.Fatal("accepted a file that is not a 3mf")
	}
	if len(s.List()) != 0 {
		t.Fatal("a rejected upload stayed behind")
	}
	if n, err := Clean("../../etc/pass wd?.gcode.3mf"); err != nil || strings.Contains(n, "/") || strings.Contains(n, "..") {
		t.Fatalf("clean: %q %v", n, err)
	}
	for _, bad := range []string{"../x.3mf", "/etc/passwd", ".hidden.3mf", "a/b.3mf"} {
		if _, ok := s.path(bad); ok {
			t.Fatalf("served %q", bad)
		}
	}
}

func TestParsedInfoIsCachedUntilTheFileChanges(t *testing.T) {
	s, _ := Open(t.TempDir())
	s.Save("a.3mf", bytes.NewReader(sliced(t)))
	i1, _ := s.Info("a.3mf")
	i2, _ := s.Info("a.3mf")
	if i1 != i2 {
		t.Fatal("parsed twice")
	}
	s.Save("a.3mf", bytes.NewReader(sliced(t)))
	i3, _ := s.Info("a.3mf")
	if i3 == i1 {
		t.Fatal("cache survived a new upload")
	}
}

// A file deleted while a screen is reading the list must give an error, not crash the server.
func TestFileDeletedWhileBeingReadDoesNotPanic(t *testing.T) {
	s, _ := Open(t.TempDir())
	data := sliced(t)
	done := make(chan struct{})
	go func() {
		defer close(done)
		for i := 0; i < 400; i++ {
			s.Save("A.gcode.3mf", bytes.NewReader(data))
			s.Delete("A.gcode.3mf")
		}
	}()
	for {
		select {
		case <-done:
			return
		default:
			s.Info("A.gcode.3mf")
			s.List()
		}
	}
}
