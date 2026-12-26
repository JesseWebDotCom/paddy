package settings

import "testing"

func TestViewOnly(t *testing.T) {
	for _, c := range []struct {
		control string
		signed  bool
		want    bool
	}{{"", true, true}, {"", false, false}, {"full", true, false}, {"view", false, true}} {
		if got := ViewOnly(c.control, c.signed); got != c.want {
			t.Errorf("ViewOnly(%q, %v) = %v", c.control, c.signed, got)
		}
	}
}

func TestControlSetting(t *testing.T) {
	s, err := Open(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	v := s.Get()
	v.Control = "view"
	if err := s.Set(v); err != nil || s.Get().Control != "view" {
		t.Fatal("view is saved", err)
	}
	v.Control = "bogus"
	if s.Set(v) == nil {
		t.Fatal("an unknown control value is refused")
	}
}
