package demo

import (
	"bytes"
	"testing"
)

func TestDemoTimelapseFolder(t *testing.T) {
	f := NewFiles()
	es, err := f.List("timelapse")
	if err != nil || len(es) != 2 {
		t.Fatalf("%v %v", es, err)
	}
	var b bytes.Buffer
	if err := f.Retrieve("timelapse/"+es[0].Name, &b, 0); err != nil || b.Len() == 0 {
		t.Fatalf("retrieve: %v", err)
	}
	if err := f.Delete("timelapse/" + es[0].Name); err != nil || f.Timelapses() != 1 {
		t.Fatal("delete")
	}
	f.NoSD = true
	if _, err := f.List("timelapse"); err == nil {
		t.Fatal("no SD card should fail the listing")
	}
}
