package queue

import (
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/printjob"
)

func TestQueueScheduleAndExpiry(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	now := time.Unix(1_000_000, 0)
	a := s.Add(printjob.Request{Name: "a.3mf"}, "Kitchen")
	b := s.Add(printjob.Request{Name: "b.3mf"}, "Kitchen")
	if len(s.List()) != 2 {
		t.Fatal("add")
	}
	if err := s.Schedule(a.ID, now.Unix()+3600, false, now); err == nil {
		t.Fatal("scheduled without saying the plate is clear")
	}
	if err := s.Schedule(a.ID, now.Unix()-3600, true, now); err == nil {
		t.Fatal("scheduled in the past")
	}
	if err := s.Schedule("nope", now.Unix()+60, true, now); err == nil {
		t.Fatal("scheduled something that is not queued")
	}
	if err := s.Schedule(a.ID, now.Unix()+3600, true, now); err != nil {
		t.Fatal(err)
	}
	if _, due := s.Due(now); due {
		t.Fatal("due too early")
	}
	if it, due := s.Due(now.Add(2 * time.Hour)); !due || it.ID != a.ID {
		t.Fatal("not due when it should be")
	}
	s2, _ := Open(dir)
	if len(s2.List()) != 2 {
		t.Fatal("queue lost after restart")
	}
	if gone := s.Expire(now.Add(5*time.Hour), time.Hour); len(gone) != 1 || gone[0].ID != a.ID {
		t.Fatalf("expire: %+v", gone)
	}
	if !s.Remove(b.ID) || s.Remove(b.ID) || len(s.List()) != 0 {
		t.Fatal("remove")
	}
}

func TestClearingASchedule(t *testing.T) {
	s, _ := Open(t.TempDir())
	now := time.Unix(1_000_000, 0)
	a := s.Add(printjob.Request{Name: "a.3mf"}, "x")
	s.Schedule(a.ID, now.Unix()+60, true, now)
	if err := s.Schedule(a.ID, 0, false, now); err != nil {
		t.Fatal(err)
	}
	if it, _ := s.Get(a.ID); it.StartAt != 0 || it.PlateClear {
		t.Fatalf("%+v", it)
	}
}
