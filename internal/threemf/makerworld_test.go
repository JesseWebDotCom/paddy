package threemf

import "testing"

func modelXML(designID, desc string) []byte {
	return []byte(`<?xml version="1.0"?><model><metadata name="Title">Pods</metadata>` +
		`<metadata name="Description">` + desc + `</metadata>` +
		`<metadata name="DesignModelId">` + designID + `</metadata><resources></resources></model>`)
}

// A model from MakerWorld names its page in the author's description, escaped twice. The page comes out as written, with https.
func TestMakerWorldLinkFromTheAuthorsDescription(t *testing.T) {
	desc := `&amp;lt;p&amp;gt;See &amp;lt;a href=&amp;quot;https://makerworld.com/en/models/2364609-ams-lattice#profileId-2587454&amp;quot;&amp;gt;the page&amp;lt;/a&amp;gt;&amp;lt;/p&amp;gt;`
	m := readModel(modelXML("US53bc1941fa8cca", desc))
	if want := "https://makerworld.com/en/models/2364609-ams-lattice#profileId-2587454"; m.MakerWorld != want {
		t.Fatalf("got %q, want %q", m.MakerWorld, want)
	}
	if m.Description == "" || m.Title != "Pods" {
		t.Fatalf("the text still comes through: %+v", m)
	}
}

// No DesignModelId means the file did not come from MakerWorld: a link in its text is not shown as the model's page. A description
// without a models link gives none either.
func TestNoMakerWorldLinkWithoutProof(t *testing.T) {
	link := `https://makerworld.com/en/models/2364609-x`
	if m := readModel(modelXML("", link)); m.MakerWorld != "" {
		t.Fatalf("a file with no DesignModelId got %q", m.MakerWorld)
	}
	if m := readModel(modelXML("US1", "Printed on my P1S, see https://makerworld.com/en/@someone for more")); m.MakerWorld != "" {
		t.Fatalf("a profile page is not a model page: %q", m.MakerWorld)
	}
}
