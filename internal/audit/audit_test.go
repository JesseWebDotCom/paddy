package audit

import "testing"

func TestNewestFirstAndPersists(t *testing.T) {
	dir := t.TempDir()
	l, _ := Open(dir)
	l.Add("Mac", "paused the print")
	l.Add("", "stopped the print")
	r := l.Recent(10)
	if len(r) != 2 || r[0].What != "stopped the print" || r[0].Who != "Someone" || r[1].Who != "Mac" {
		t.Fatalf("%+v", r)
	}
	l2, _ := Open(dir)
	if len(l2.Recent(10)) != 2 {
		t.Fatal("log lost after restart")
	}
	if len(l2.Recent(1)) != 1 {
		t.Fatal("limit ignored")
	}
}

func TestKeepsOnlyTheLastEntries(t *testing.T) {
	l, _ := Open(t.TempDir())
	for i := 0; i < keep+30; i++ {
		l.Add("x", "y")
	}
	if len(l.Recent(1000)) != keep {
		t.Fatalf("kept %d", len(l.Recent(1000)))
	}
}
