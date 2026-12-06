package settings

import (
	"os"
	"path/filepath"
	"testing"
)

// The MakerWorld picture lookup is on by default, also for a settings file written before the switch existed, and the owner's off sticks.
func TestMWPicsDefaultsOnAndOffSticks(t *testing.T) {
	dir := t.TempDir()
	os.WriteFile(filepath.Join(dir, "settings.json"), []byte(`{"watts":120}`), 0o600)
	s, err := Open(dir)
	if err != nil {
		t.Fatal(err)
	}
	if !s.Get().MWPics {
		t.Fatal("an older settings file must leave the lookup on")
	}
	v := s.Get()
	v.MWPics = false
	if err := s.Set(v); err != nil {
		t.Fatal(err)
	}
	s2, _ := Open(dir)
	if s2.Get().MWPics {
		t.Fatal("off must survive a restart")
	}
}
