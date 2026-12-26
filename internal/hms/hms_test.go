package hms

import (
	"strings"
	"testing"
)

func TestKnownAndUnknownCodes(t *testing.T) {
	if got, ok := Lookup("0300400c"); !ok || got != "The task was canceled." {
		t.Fatalf("0300400C: %q %v", got, ok)
	}
	if n := len(tables[""]); n < 2000 {
		t.Fatalf("table too small: %d", n)
	}
	if _, ok := Lookup("DEADBEEF"); ok {
		t.Fatal("found a made-up code")
	}
	if got := Text("DEADBEEF"); !strings.Contains(got, "DEAD BEEF") || !strings.Contains(got, "printer's screen") {
		t.Fatalf("fallback: %q", got)
	}
}

func TestCodeFormats(t *testing.T) {
	if ErrorCode(50348044) != "0300400C" {
		t.Fatal(ErrorCode(50348044))
	}
	if HMSCode(0x07029600, 0x00020002) != "0702960000020002" {
		t.Fatal(HMSCode(0x07029600, 0x00020002))
	}
	if Spaced("0300400C") != "0300 400C" {
		t.Fatal(Spaced("0300400C"))
	}
	if got, ok := Lookup("0702960000020002"); !ok || !strings.Contains(got, "AMS C") {
		t.Fatalf("hms lookup: %q %v", got, ok)
	}
}

func TestCommandRefused(t *testing.T) {
	if !CommandRefused("0500050000010007") || CommandRefused("0300940000030001") {
		t.Fatal("wrong match")
	}
}

// Bambu words some messages per printer model; the connected printer's own wording wins.
func TestModelWordingWins(t *testing.T) {
	general, _ := Lookup("03008013")
	for p, diff := range tables {
		for code, text := range diff {
			if p == "" {
				continue
			}
			before, _ := Lookup(code)
			SetSerial(p + "00000000000")
			got, ok := Lookup(code)
			SetSerial("")
			if !ok || got != text || got == before {
				t.Fatalf("%s %s: %q, general %q", p, code, got, before)
			}
			if after, _ := Lookup("03008013"); after != general {
				t.Fatalf("SetSerial did not reset")
			}
			return
		}
	}
	t.Fatal("no model has its own wording")
}
