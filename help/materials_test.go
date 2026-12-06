package help

import (
	"bufio"
	"encoding/json"
	"os"
	"strconv"
	"strings"
	"testing"
)

func fixtureRows(t *testing.T, name string) [][]string {
	t.Helper()
	f, err := os.Open("../tab5/tests/" + name)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	var rows [][]string
	sc := bufio.NewScanner(f)
	sc.Buffer(make([]byte, 1<<20), 1<<20)
	for sc.Scan() {
		ln := sc.Text()
		if ln == "" || ln[0] == '#' {
			continue
		}
		rows = append(rows, strings.Split(ln, "|"))
	}
	return rows
}

func TestTipFixtures(t *testing.T) {
	rows := fixtureRows(t, "materials.txt")
	if len(rows) < 40 {
		t.Fatalf("only %d examples", len(rows))
	}
	for _, c := range rows {
		for len(c) < 7 {
			c = append(c, "")
		}
		tip, ok := PickTip(strings.Split(c[0], ";"), c[1])
		key, head := "", ""
		if ok {
			key, head = tip.Key, tip.Headline
		}
		if key != c[2] || head != c[3] {
			t.Errorf("%q on %q: got %q %q, want %q %q", c[0], c[1], key, head, c[2], c[3])
			continue
		}
		if ok && c[4] != "" {
			bed, _ := strconv.ParseFloat(c[4], 64)
			if c[5] != "" && tip.DoorAt(bed) != c[5] {
				t.Errorf("%q on %q at %s C: door %q, want %q", c[0], c[1], c[4], tip.DoorAt(bed), c[5])
			}
			if c[6] != "" && tip.Chip(bed) != c[6] {
				t.Errorf("%q on %q at %s C: chip %q, want %q", c[0], c[1], c[4], tip.Chip(bed), c[6])
			}
		}
	}
}

// materials_all.txt is every material, variant and model worked out by tools/genmaterials.py: this resolver must agree on all of it.
func TestTipEveryMaterialAndModel(t *testing.T) {
	rows := fixtureRows(t, "materials_all.txt")
	if len(rows) < 100 {
		t.Fatalf("only %d rows", len(rows))
	}
	for _, c := range rows {
		if len(c) != 13 {
			t.Fatalf("bad row %q", c)
		}
		tip, ok := ResolveTip(c[0], c[1])
		if !ok {
			t.Errorf("%q on %q: no material", c[0], c[1])
			continue
		}
		vent := "0"
		if tip.Vent {
			vent = "1"
		}
		got := []string{tip.Key, tip.Headline, "0", tip.DoorAt(0), tip.Chip(0), strings.Join(tip.Details, "~"), tip.Plate, tip.Nozzle, tip.Dry, tip.AMS, vent}
		for i, g := range got {
			if g != c[i+2] {
				t.Errorf("%q on %q: column %d is %q, want %q", c[0], c[1], i+3, g, c[i+2])
			}
		}
	}
}

func TestTipFacts(t *testing.T) {
	for _, ft := range []string{"", "Generic", "PEEK", "x"} {
		if _, ok := ResolveTip(ft, "P1S"); ok {
			t.Errorf("%q should match nothing", ft)
		}
	}
	if tip, _ := ResolveTip("PLA", "P1S"); tip.Door != "crack" || tip.BedOverC != 45 || len(tip.Details) < 2 {
		t.Errorf("PLA on a P1S: %+v", tip)
	}
}

// What the researcher could not verify (the unverified lists) must never come out of the resolver.
func TestTipsHideUnverified(t *testing.T) {
	var raw struct {
		Materials map[string]struct {
			Unverified []struct {
				Claim string `json:"claim"`
			} `json:"unverified"`
		} `json:"materials"`
	}
	if err := json.Unmarshal(materialsRaw, &raw); err != nil {
		t.Fatal(err)
	}
	n := 0
	for key, m := range raw.Materials {
		for _, u := range m.Unverified {
			n++
			for _, model := range []string{"", "P1S", "P1P", "A1", "A1M", "X1C", "X1E", "H2D"} {
				for _, ft := range tipData.Materials[key].Match {
					tip, ok := ResolveTip(ft, model)
					if !ok {
						continue
					}
					all := strings.Join(append([]string{tip.Headline, tip.Plate, tip.Nozzle, tip.Dry, tip.AMS}, tip.Details...), "\n")
					if strings.Contains(all, u.Claim) {
						t.Errorf("%s: unverified claim %q is shown", key, u.Claim)
					}
				}
			}
		}
	}
	if n == 0 {
		t.Error("no unverified claims found: the test reads the wrong file")
	}
}
