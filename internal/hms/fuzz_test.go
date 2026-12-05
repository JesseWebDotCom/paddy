package hms

import "testing"

func TestOddCodesNeverPanic(t *testing.T) {
	for _, n := range []int{0, -1, 1 << 30, -1 << 31, 0x7fffffff} {
		if Text(ErrorCode(n)) == "" {
			t.Errorf("no text for %d", n)
		}
	}
	for _, c := range []string{"", " ", "zz", "0300400C0", "0300 400c", "\x00", "日本語", "0500040000030008"} {
		if Text(c) == "" || Spaced(c) != Spaced(c) {
			t.Errorf("code %q", c)
		}
		Lookup(c)
	}
	if got := Spaced(""); got != "" {
		t.Errorf("Spaced empty: %q", got)
	}
	if HMSCode(0xffffffff, 0xffffffff) != "FFFFFFFFFFFFFFFF" {
		t.Error("HMSCode")
	}
}

func FuzzText(f *testing.F) {
	f.Add("0300400C")
	f.Add("")
	f.Add("0500040000030008")
	f.Fuzz(func(t *testing.T, s string) {
		if Text(s) == "" {
			t.Fatal("empty text")
		}
		Spaced(s)
		Lookup(s)
	})
}
