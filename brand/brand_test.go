package brand

import (
	"crypto/sha256"
	"encoding/hex"
	"image/png"
	"os"
	"strings"
	"testing"
)

const src = "Paddy-Touchscreen-Mascot-1024.png"

// The generated mascot files must exist and, for the Tab5 picture arrays, name the hash of the source PNG they were
// made from. If this fails, run tools/mkmascot.py and tools/mkicons (see brand/README.md).
func TestGeneratedAssetsMatchSource(t *testing.T) {
	raw, err := os.ReadFile(src)
	if err != nil {
		t.Fatal(err)
	}
	sum := sha256.Sum256(raw)
	want := hex.EncodeToString(sum[:])
	c, err := os.ReadFile("../tab5/components/paddy_ui/paddy_mascot.c")
	if err != nil {
		t.Fatal(err)
	}
	if !strings.Contains(string(c), "source-sha256: "+want) {
		t.Errorf("paddy_mascot.c was not made from %s (hash %s): run python3 tools/mkmascot.py", src, want[:12])
	}
	sizes := map[string][2]int{
		"../web/icons/icon-192.png":         {192, 192},
		"../web/icons/icon-512.png":         {512, 512},
		"../web/icons/maskable-512.png":     {512, 512},
		"../web/icons/apple-touch-icon.png": {180, 180},
		"../web/icons/favicon-32.png":       {32, 32},
		"../web/icons/favicon-16.png":       {16, 16},
		"paddy-og-1280x640.png":             {1280, 640},
		"Paddy-Touchscreen-Mascot-16.png":   {16, 16},
		"Paddy-Touchscreen-Mascot-32.png":   {32, 32},
		src:                                 {1024, 1024},
	}
	for f, wh := range sizes {
		fh, err := os.Open(f)
		if err != nil {
			t.Errorf("missing %s: %v", f, err)
			continue
		}
		cfg, err := png.DecodeConfig(fh)
		fh.Close()
		if err != nil || cfg.Width != wh[0] || cfg.Height != wh[1] {
			t.Errorf("%s is not a %dx%d PNG (%v)", f, wh[0], wh[1], err)
		}
	}
	for _, f := range []string{"../web/icons/mascot.png", "../docs/img/mascot.png", "../brand/README.md"} {
		if _, err := os.Stat(f); err != nil {
			t.Errorf("missing %s", f)
		}
	}
	// the web page links to the mascot and the icons it needs
	idx, _ := os.ReadFile("../web/index.html")
	for _, l := range []string{"icons/favicon-32.png", "icons/apple-touch-icon.png", "manifest.webmanifest"} {
		if !strings.Contains(string(idx), l) {
			t.Errorf("web/index.html does not link %s", l)
		}
	}
}
