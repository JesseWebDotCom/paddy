package spools

import "testing"

func TestIDAndBook(t *testing.T) {
	if ID("00000000000000000000000000000000", "0000000000000000") != "" || ID("", "") != "" {
		t.Fatal("all zeros or empty is unknown")
	}
	a := ID("ABC123", "")
	if len(a) != 8 || a == "ABC123" || ID("", "ABC123") != a {
		t.Fatalf("a short private id: %q", a)
	}
	dir := t.TempDir()
	b := Open(dir)
	if !b.Seen(a, 1, 100) || !b.Seen(a, 1, 200) || b.Seen(a, 1, 100+8*86400) {
		t.Fatal("new until a print finishes on it or a week passes")
	}
	b.Used(a, 12.5)
	b.Used(a, 7.5)
	if b.Seen(a, 1, 300) {
		t.Fatal("a spool that has printed is not new")
	}
	b2 := Open(dir) // saved to disk
	r, ok := b2.Get(a)
	if !ok || r.Prints != 2 || r.Grams != 20 || r.First != 100 || r.Slot != 1 {
		t.Fatalf("%+v", r)
	}
	if b.Seen("", 0, 1) {
		t.Fatal("no id, never new")
	}
}
