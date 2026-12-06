package timelapse

import (
	"errors"
	"io"
	"os"
	"strings"
	"testing"
	"time"
)

func put(t *testing.T, s *Store, name string, n int, age time.Duration) {
	t.Helper()
	if err := s.SaveVideo(name, func(w io.Writer) error { _, e := w.Write([]byte(strings.Repeat("x", n))); return e }); err != nil {
		t.Fatal(err)
	}
	p, _ := s.VideoPath(name)
	os.Chtimes(p, time.Now().Add(-age), time.Now().Add(-age))
}

func TestVideosSaveSkipAndRefuseBadNames(t *testing.T) {
	s, _ := Open(t.TempDir())
	put(t, s, "a.mp4", 10, 0)
	if !s.HasVideo("a.mp4") || len(s.Videos()) != 1 {
		t.Fatal("saved video missing")
	}
	for _, bad := range []string{"../a.mp4", "a/b.mp4", ".hidden.mp4", "a.txt", ""} {
		if SafeVideoName(bad) {
			t.Errorf("%q should be refused", bad)
		}
	}
	err := s.SaveVideo("b.mp4", func(w io.Writer) error { w.Write([]byte("half")); return errors.New("cut off") })
	if err == nil || s.HasVideo("b.mp4") || len(s.Videos()) != 1 {
		t.Fatal("a failed download must leave nothing behind")
	}
}

func TestPurgeByAgeThenBySize(t *testing.T) {
	s, _ := Open(t.TempDir())
	put(t, s, "old.mp4", 100, 40*24*time.Hour)
	put(t, s, "mid.mp4", 100, 5*24*time.Hour)
	put(t, s, "new.mp4", 100, time.Hour)
	gone := s.PurgeVideos(30*24*time.Hour, 0)
	if len(gone) != 1 || gone[0] != "old.mp4" || len(s.Videos()) != 2 {
		t.Fatalf("age purge: %v", gone)
	}
	gone = s.PurgeVideos(0, 150) // cap: drop the oldest until it fits
	if len(gone) != 1 || gone[0] != "mid.mp4" || !s.HasVideo("new.mp4") {
		t.Fatalf("size purge: %v", gone)
	}
	if g := s.PurgeVideos(0, 0); len(g) != 0 {
		t.Fatal("keep forever with no cap removes nothing")
	}
}
