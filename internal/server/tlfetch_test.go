package server

import (
	"io"
	"net/http/httptest"
	"os"
	"strings"
	"testing"
	"time"
)

func put(t *testing.T, s interface {
	SaveVideo(string, func(io.Writer) error) error
	VideoPath(string) (string, bool)
}, name string, n int, age time.Duration) {
	t.Helper()
	if err := s.SaveVideo(name, func(w io.Writer) error { _, e := w.Write([]byte(strings.Repeat("x", n))); return e }); err != nil {
		t.Fatal(err)
	}
	p, _ := s.VideoPath(name)
	os.Chtimes(p, time.Now().Add(-age), time.Now().Add(-age))
}

func tlGet(e *env, path string) (int, string) {
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", path, nil))
	return w.Code, w.Body.String()
}

func TestSyncFetchesNewVideosOnceAndOnlyWhenOn(t *testing.T) {
	e := newEnv(t)
	e.ff.tl = map[string][]byte{"a.mp4": []byte("AAAA"), "b.mp4": []byte("BB"), "note.txt": []byte("x")}
	if n := e.s.SyncTimelapse(false); n != 0 {
		t.Fatalf("with the setting off nothing is fetched, got %d", n)
	}
	v := e.s.jobs.Settings.Get()
	v.TLFetch = true
	e.s.jobs.Settings.Set(v)
	if n := e.s.SyncTimelapse(false); n != 2 {
		t.Fatalf("fetched %d, want 2 (the .txt is not a video)", n)
	}
	if n := e.s.SyncTimelapse(false); n != 0 {
		t.Fatalf("second run fetched %d, want 0 (already stored)", n)
	}
	if len(e.ff.gone) != 0 {
		t.Fatal("the printer's copy must stay unless the owner turned deletion on")
	}
	code, b := tlGet(e, "/api/timelapse/video?name=a.mp4")
	if code != 200 || b != "AAAA" {
		t.Fatalf("play: %d %q", code, b)
	}
	if code, _ := tlGet(e, "/api/timelapse/video?name=../x.mp4"); code != 404 {
		t.Fatalf("a path in the name should 404, got %d", code)
	}
	if _, js := tlGet(e, "/api/timelapse/videos"); !strings.Contains(js, `"a.mp4"`) || !strings.Contains(js, `"state":"ok"`) {
		t.Fatalf("list: %s", js)
	}
}

func TestSyncDeletesThePrintersCopyOnlyWhenAsked(t *testing.T) {
	e := newEnv(t)
	e.ff.tl = map[string][]byte{"a.mp4": []byte("AAAA")}
	v := e.s.jobs.Settings.Get()
	v.TLFetch, v.TLDeleteOnPrn = true, true
	e.s.jobs.Settings.Set(v)
	e.s.SyncTimelapse(false)
	if len(e.ff.gone) != 1 || e.ff.gone[0] != "timelapse/a.mp4" || !e.s.jobs.Timelapse.HasVideo("a.mp4") {
		t.Fatalf("gone %v", e.ff.gone)
	}
}

func TestSyncSaysWhenThereIsNoCardOrNoVideos(t *testing.T) {
	e := newEnv(t) // tl is nil: the folder does not answer
	e.s.SyncTimelapse(true)
	if st := e.s.getTLStatus(); st.State != "nosd" || !strings.Contains(st.Message, "SD card") {
		t.Fatalf("no card: %+v", st)
	}
	e.ff.tl = map[string][]byte{}
	e.s.SyncTimelapse(true)
	if st := e.s.getTLStatus(); st.State != "none" || !strings.Contains(st.Message, "Timelapse") {
		t.Fatalf("no videos: %+v", st)
	}
}

func TestSyncPurgesByAgeAfterFetching(t *testing.T) {
	e := newEnv(t)
	e.ff.tl = map[string][]byte{"new.mp4": []byte("N")}
	e.s.jobs.Timelapse.Now = func() time.Time { return time.Now() }
	v := e.s.jobs.Settings.Get()
	v.TLFetch, v.TLKeepDays = true, 7
	e.s.jobs.Settings.Set(v)
	put(t, e.s.jobs.Timelapse, "ancient.mp4", 5, 60*24*time.Hour)
	e.s.SyncTimelapse(false)
	if e.s.jobs.Timelapse.HasVideo("ancient.mp4") || !e.s.jobs.Timelapse.HasVideo("new.mp4") {
		t.Fatal("the 60 day old copy should be purged, the new one kept")
	}
}

func TestSettingsPostKeepsFieldsItDoesNotSend(t *testing.T) {
	e := newEnv(t)
	v := e.s.jobs.Settings.Get()
	v.TLFetch, v.TLKeepDays = true, 90
	e.s.jobs.Settings.Set(v)
	if code, _ := e.post("/api/settings", `{"pricePerKg":23}`); code != 204 {
		t.Fatalf("post: %d", code)
	}
	if g := e.s.jobs.Settings.Get(); !g.TLFetch || g.TLKeepDays != 90 || g.PricePerKg != 23 {
		t.Fatalf("%+v", g)
	}
}
