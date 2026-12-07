package help

import (
	"encoding/json"
	"os"
	"strings"
	"testing"
)

// The sponsor line is one sentence everywhere, in one place in the app (Menu, About) and nowhere on a status screen, an alert or AI Watch. This pins the
// words, the address and every file that carries them, so a copy edit in one place cannot drift from the others.
const sponsorLine = "Paddy is free and open source. If you find it useful, you can sponsor its development on GitHub."
const sponsorURL = "https://github.com/sponsors/JesseWebDotCom"

func readRepo(t *testing.T, p string) string {
	b, err := os.ReadFile("../" + p)
	if err != nil {
		t.Fatal(err)
	}
	return string(b)
}

func TestSponsorLineAndLinkAreTheSameEverywhere(t *testing.T) {
	var d struct {
		About struct{ Line, URL, Close, Scan, Title string } `json:"aboutPage"`
	}
	if err := json.Unmarshal([]byte(readRepo(t, "help/printscreen.json")), &d); err != nil {
		t.Fatal(err)
	}
	if d.About.Line != sponsorLine || d.About.URL != sponsorURL {
		t.Fatalf("the shared About text changed: %+v", d.About)
	}
	if !strings.Contains(readRepo(t, ".github/FUNDING.yml"), "github: JesseWebDotCom") {
		t.Fatal("FUNDING.yml must name the sponsored account")
	}
	for _, f := range []string{"docs/user/support.md", "docs/user/about.md", "docs/user/release-notes.md", ".github/release-footer.md", "README.md"} {
		b := readRepo(t, f)
		if !strings.Contains(b, "sponsor") || (!strings.Contains(b, "JesseWebDotCom") && !strings.Contains(b, "support.md")) {
			t.Errorf("%s does not carry the sponsor line or its link", f)
		}
	}
	if !strings.Contains(readRepo(t, "README.md"), "If you find it useful, you can [sponsor its development on GitHub]("+sponsorURL+")") {
		t.Error("the README line must be the plain sponsor line with the Sponsors link")
	}
	if !strings.Contains(readRepo(t, ".github/release-footer.md"), sponsorLine) {
		t.Error("the release body's closing line must be the sponsor line")
	}
	if !strings.Contains(readRepo(t, "scripts/docs-site/build.py"), "docs/support.html") {
		t.Error("the docs footer must link the Support Paddy page")
	}
	// never on a status screen: the line belongs to About only
	for _, f := range []string{"web/home.js", "web/printscreen.js", "web/watch.js", "tab5/components/paddy_ui/paddy_v26.inc"} {
		if strings.Contains(readRepo(t, f), "sponsor") {
			t.Errorf("%s mentions sponsoring: it belongs in About only", f)
		}
	}
}
