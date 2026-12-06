package threemf

import "testing"

func TestCleanText(t *testing.T) {
	for in, want := range map[string]string{
		"&lt;p&gt;The Tab5 from M5Stack &amp;amp; more&lt;/p&gt;": "The Tab5 from M5Stack & more",
		"Wall Mount":        "Wall Mount",
		"Tom &amp; Jerry":   "Tom & Jerry",
		"<b>Bold</b>  name": "Bold name",
		"  spaced \n out  ": "spaced out",
	} {
		if got := CleanText(in); got != want {
			t.Errorf("CleanText(%q) = %q, want %q", in, got, want)
		}
	}
}
