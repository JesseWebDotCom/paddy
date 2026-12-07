package help

import (
	"os"
	"regexp"
	"strings"
	"testing"
)

// The copy rule (owner, 2026-12-07): a tip, instruction or alert line may say what is needed ("Keep door closed"), a general fact about the
// material or the job ("PLA likes cool air", "ABS gives off fumes"), or a live value the printer reports. It never claims something the printer
// cannot observe: smell, fumes present, the room's air, a door open or closed on a printer with no door sensor, "looks fine" about what Paddy cannot see.
// This scans the shared strings (help/printscreen.json, the source of the Tab5 and web copy) and fails the build on a banned claim.
var bannedClaims = []string{"smell", "stink", "odor", "odour", "fumes are", "fumes smell", "air is", "room is", "no fume", "looks fine", "all clear"}

func TestSharedCopyMakesNoClaimsThePrinterCannotObserve(t *testing.T) {
	b, err := os.ReadFile("printscreen.json")
	if err != nil {
		t.Fatal(err)
	}
	// only the quoted values: the keys are names, not copy
	for _, m := range regexp.MustCompile(`"(?:t|s|text|sub|[a-zA-Z]+)":\s*"([^"]*)"`).FindAllStringSubmatch(string(b), -1) {
		low := strings.ToLower(m[1])
		for _, bad := range bannedClaims {
			if strings.Contains(low, bad) {
				t.Errorf("banned claim %q in the shared copy: %q (say what is needed, a general fact, or a live printer value)", bad, m[1])
			}
		}
	}
}
