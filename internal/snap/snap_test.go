package snap

import (
	"strings"
	"testing"
	"time"
)

var jpg = []byte{0xff, 0xd8, 0xff, 0xe0, 1, 2, 3}

func TestSaveListNewestFirstAndPrune(t *testing.T) {
	s, _ := Open(t.TempDir())
	s.Max = 3
	base := time.Date(2026, 12, 5, 5, 0, 0, 0, time.UTC)
	for i := 0; i < 5; i++ {
		s.Now = func() time.Time { return base.Add(time.Duration(i) * time.Minute) }
		if _, err := s.Save("done", "Benchy v2!", jpg); err != nil {
			t.Fatal(err)
		}
	}
	l := s.List()
	if len(l) != 3 || l[0].When != "20261205-050400" || l[0].Label != "done" || l[0].Job != "Benchy-v2" {
		t.Fatalf("%+v", l)
	}
}

func TestRefusesNonJPEGAndPathTricks(t *testing.T) {
	s, _ := Open(t.TempDir())
	if _, err := s.Save("done", "x", []byte("hello")); err == nil {
		t.Fatal("saved something that is not a picture")
	}
	name, _ := s.Save("done", "x", jpg)
	if _, ok := s.Path(name); !ok {
		t.Fatal("saved file not found")
	}
	for _, bad := range []string{"../history.jsonl", "/etc/passwd", "a/b.jpg", "x.png", ""} {
		if _, ok := s.Path(bad); ok {
			t.Fatalf("served %q", bad)
		}
	}
	if strings.Contains(name, "/") {
		t.Fatal(name)
	}
}
