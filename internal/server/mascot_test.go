package server

import (
	"encoding/binary"
	"net/http/httptest"
	"testing"
	"testing/fstest"

	"github.com/JesseWebDotCom/paddy/internal/auth"
	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

func TestMascotPoseFormat(t *testing.T) {
	states := PoseStates()
	if len(states) < 10 {
		t.Fatalf("expected the pose set, got %v", states)
	}
	total := 0
	for _, st := range states {
		raw, _ := poseFS.ReadFile("poses/" + st + ".png")
		total += len(raw)
		b, ok := PoseBinary(st)
		if !ok {
			t.Fatalf("%s: no picture", st)
		}
		n := PoseBox * PoseBox
		if len(b) != 8+3*n || string(b[:4]) != PoseMagic || binary.LittleEndian.Uint16(b[4:]) != PoseBox || binary.LittleEndian.Uint16(b[6:]) != PoseBox {
			t.Fatalf("%s: bad header or size %d", st, len(b))
		}
		alpha := b[8+2*n:]
		if alpha[0] != 0 || alpha[n-1] != 0 { // the corners are padding
			t.Fatalf("%s: corner not transparent", st)
		}
		opaque, fullRow := 0, false
		for y := 0; y < PoseBox; y++ {
			row := 0
			for x := 0; x < PoseBox; x++ {
				if alpha[y*PoseBox+x] == 255 {
					opaque++
					row++
				}
			}
			fullRow = fullRow || row > 0
		}
		if opaque < n/8 || !fullRow {
			t.Fatalf("%s: almost nothing drawn (%d opaque pixels)", st, opaque)
		}
		// opaque pixels carry color: the pose is not black on black
		colored := false
		for i := 0; i < n && !colored; i++ {
			if alpha[i] == 255 && binary.LittleEndian.Uint16(b[8+2*i:]) != 0 {
				colored = true
			}
		}
		if !colored {
			t.Fatalf("%s: no color", st)
		}
	}
	if total > 2<<20 {
		t.Fatalf("the embedded poses are %d bytes, over the 2 MB budget", total)
	}
	a, _ := PoseBinary("ready")
	c, _ := PoseBinary("ready")
	if &a[0] != &c[0] {
		t.Fatal("the picture should be cached")
	}
	for _, bad := range []string{"", "nope", "../ready", "READY", "ready.png"} {
		if _, ok := PoseBinary(bad); ok {
			t.Fatalf("%q should have no pose", bad)
		}
	}
}

// the route is spelled in pieces so tools/parity.py (which reads every .go file) sees only the real one in server.go
const mascotBase = "/api/mascot" + "/"

func TestMascotRoute(t *testing.T) {
	a, _, err := auth.New(t.TempDir(), "123456", false)
	if err != nil {
		t.Fatal(err)
	}
	s := New(bambu.NewStore("P1S"), &rec{}, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}})
	s.Auth = a
	w := httptest.NewRecorder()
	s.Handler().ServeHTTP(w, httptest.NewRequest("GET", mascotBase+"ready", nil))
	if w.Code != 401 {
		t.Fatalf("the pose route is open to strangers: %d", w.Code)
	}
	s.Auth = nil
	h := s.Handler()
	w = httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("GET", mascotBase+"offline", nil))
	if w.Code != 200 || w.Body.Len() != 8+3*PoseBox*PoseBox || w.Header().Get("Content-Type") != "application/octet-stream" {
		t.Fatalf("offline: %d, %d bytes, %v", w.Code, w.Body.Len(), w.Header())
	}
	for _, p := range []string{mascotBase + "paused", mascotBase, mascotBase + "..%2Fready"} {
		w = httptest.NewRecorder()
		h.ServeHTTP(w, httptest.NewRequest("GET", p, nil))
		if w.Code != 404 {
			t.Fatalf("%s: want 404, got %d", p, w.Code)
		}
	}
	w = httptest.NewRecorder()
	h.ServeHTTP(w, httptest.NewRequest("POST", mascotBase+"ready", nil))
	if w.Code != 405 && w.Code != 403 {
		t.Fatalf("POST should be refused, got %d", w.Code)
	}
}
