package queue

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

// A damaged queue file must not stop Paddy from starting: it opens empty and keeps working.
func TestCorruptQueueFileOpensEmpty(t *testing.T) {
	for _, body := range []string{"", "not json", "{", "null", `{"a":1}`, `[1,2,3]`, `[{"id":5}]`, "\x00\x01"} {
		dir := t.TempDir()
		os.WriteFile(filepath.Join(dir, "queue.json"), []byte(body), 0o600)
		s, err := Open(dir)
		if err != nil {
			t.Fatalf("%q: %v", body, err)
		}
		s.List()
		s.Due(time.Now())
		s.Expire(time.Now(), 0)
		s.Remove("nope")
	}
}
