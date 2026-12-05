package timelapse

import (
	"io"
	"mime"
	"mime/multipart"
	"net/http/httptest"
	"testing"
	"time"
)

var jpg = []byte{0xff, 0xd8, 0xff, 1, 2, 3}

func TestRecordListPlayAndPrune(t *testing.T) {
	s, _ := Open(t.TempDir())
	s.Keep = 2
	base := time.Date(2026, 12, 5, 5, 0, 0, 0, time.UTC)
	var id string
	for i := 0; i < 3; i++ {
		s.Now = func() time.Time { return base.Add(time.Duration(i) * time.Hour) }
		id = s.Start("Benchy v2!")
		for f := 0; f < 4; f++ {
			if !s.Frame(jpg) {
				t.Fatal("frame refused")
			}
		}
		s.Finish()
	}
	l := s.List()
	if len(l) != 2 || l[0].Name != "Benchy-v2" || l[0].Frames != 4 || l[0].ID != id {
		t.Fatalf("list (keep 2): %+v", l)
	}
	rec := httptest.NewRecorder()
	s.Play(rec, httptest.NewRequest("GET", "/x", nil), id, 30)
	mt, params, err := mime.ParseMediaType(rec.Header().Get("Content-Type"))
	if err != nil || mt != "multipart/x-mixed-replace" {
		t.Fatalf("content type: %q %v", rec.Header().Get("Content-Type"), err)
	}
	mr := multipart.NewReader(rec.Body, params["boundary"])
	n := 0
	for {
		p, err := mr.NextPart()
		if err != nil {
			break
		}
		b, _ := io.ReadAll(p)
		if len(b) != len(jpg) {
			t.Fatalf("frame %d is %d bytes", n, len(b))
		}
		n++
	}
	if n != 4 {
		t.Fatalf("played %d frames, want 4", n)
	}
}

func TestLimitsAndSafety(t *testing.T) {
	s, _ := Open(t.TempDir())
	s.MaxFrames = 3
	if s.Frame(jpg) {
		t.Fatal("frame kept with no recording")
	}
	id := s.Start("x")
	for i := 0; i < 5; i++ {
		s.Frame(jpg)
	}
	if got := s.List()[0].Frames; got != 3 {
		t.Fatalf("kept %d frames, limit 3", got)
	}
	if s.Frame([]byte("nope")) {
		t.Fatal("kept something that is not a picture")
	}
	if s.Delete(id) {
		t.Fatal("deleted a recording that is still being made")
	}
	s.Finish()
	if !s.Delete(id) {
		t.Fatal("could not delete a finished recording")
	}
	for _, bad := range []string{"../x", "", ".hidden", "a/b"} {
		if s.Delete(bad) {
			t.Fatalf("accepted %q", bad)
		}
		if _, ok := s.FramePath(bad, 0); ok {
			t.Fatalf("served %q", bad)
		}
	}
	id2 := s.Start("one frame only")
	s.Frame(jpg)
	s.Finish()
	for _, it := range s.List() {
		if it.ID == id2 {
			t.Fatal("kept a recording with a single picture")
		}
	}
}
