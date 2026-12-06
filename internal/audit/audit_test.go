package audit

import (
	"os"
	"path/filepath"
	"strconv"
	"testing"
)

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

// audit.jsonl used to grow for ever although only the last 200 lines are ever read.
func TestFileIsTrimmedWhenItGrows(t *testing.T) {
	dir := t.TempDir()
	l, _ := Open(dir)
	for i := 0; i < 3000; i++ {
		l.Add("Kitchen tablet", "paused the print and wrote a reasonably long sentence about it "+strconv.Itoa(i))
	}
	fi, err := os.Stat(filepath.Join(dir, "audit.jsonl"))
	if err != nil || fi.Size() > 3*maxFile {
		t.Fatalf("the file is %d bytes, limit about %d (%v)", fi.Size(), maxFile, err)
	}
	r, _ := Open(dir) // after a restart the newest entries are still there, in order
	got := r.Recent(3)
	if len(got) != 3 || got[0].What[len(got[0].What)-4:] != "2999" || got[1].What[len(got[1].What)-4:] != "2998" {
		t.Fatalf("recent after trimming: %+v", got)
	}
	if len(r.Recent(1000)) != keep {
		t.Fatalf("kept %d entries, want %d", len(r.Recent(1000)), keep)
	}
}
