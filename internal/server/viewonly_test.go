package server

import (
	"errors"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
)

type sent struct{ n int }

func (s *sent) Send([]byte) error { s.n++; return nil }

// In cloud mode the light and report requests reach the printer; nothing else does.
func TestGateInCloudMode(t *testing.T) {
	st := bambu.NewStore("P1S")
	st.Apply([]byte(`{"print":{"fun":"20000000"}}`))
	next := &sent{}
	g := Gate{Next: next, Store: st}
	for _, b := range [][]byte{bambu.Light(true), bambu.Light(false), bambu.PushAll()} {
		if err := g.Send(b); err != nil {
			t.Fatalf("%s: %v", b, err)
		}
	}
	for _, b := range [][]byte{bambu.Pause(), bambu.Stop(), bambu.Speed(2), bambu.GCode("M104 S200")} {
		if err := g.Send(b); !errors.Is(err, errViewOnly) {
			t.Fatalf("%s must be refused, got %v", b, err)
		}
	}
	if next.n != 3 {
		t.Fatalf("sent %d, want 3", next.n)
	}
}
