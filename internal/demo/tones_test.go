package demo

import (
	"encoding/json"
	"os"
	"os/exec"
	"regexp"
	"strings"
	"testing"
)

// The web app picks a sound from each change in the printer's state (web/tones.js). This test walks the
// fake printer through its scenarios, hands every state the real parser made to that same JavaScript, and
// checks the sound for each step. It needs Node; without it the test is skipped (the Tab5 has the same
// table checked in tab5/tests).
func TestEveryPrinterChangeHasItsOwnTone(t *testing.T) {
	node, err := exec.LookPath("node")
	if err != nil {
		t.Skip("node is not installed")
	}
	steps := []struct{ scenario, tone string }{
		{"idle", ""},
		{"printing", "started"},
		{"printing", "firstlayer"},
		{"printing", ""},
		{"paused", "paused"},
		{"runout", "runout"},
		{"door-open", "door"},
		{"printing", ""},
		{"lowfilament", "warn"},
		{"plate-clear", "nearly"},
		{"finished", "success"},
		{"finished", ""},
		{"idle", "cooled"},
		{"failed", "failed"},
		{"idle", "cooled"},
		{"offline", "offline"},
		{"printing", "online"},
		{"firmware-update", "update"},
	}
	s, st := rig()
	var states []any
	for _, x := range steps {
		if err := s.Set(x.scenario); err != nil {
			t.Fatal(err)
		}
		states = append(states, st.Snapshot())
	}
	in, _ := json.Marshal(states)
	script := `const T=require('./web/tones.js');const n=T.makeToner();const s=JSON.parse(require('fs').readFileSync(0,'utf8'));console.log(JSON.stringify(s.map(d=>n(d)||'')))`
	cmd := exec.Command(node, "-e", script)
	cmd.Dir = "../.."
	cmd.Stdin = strings.NewReader(string(in))
	out, err := cmd.Output()
	if err != nil {
		t.Fatalf("node: %v", err)
	}
	var got []string
	if err := json.Unmarshal(out, &got); err != nil {
		t.Fatalf("%s: %v", out, err)
	}
	for i, x := range steps {
		if got[i] != x.tone {
			t.Errorf("step %d (%s): tone %q, want %q", i, x.scenario, got[i], x.tone)
		}
	}
}

// Every tone name used above exists in the table, and no two tones sound alike.
func TestToneTableHasNoTwins(t *testing.T) {
	b, err := os.ReadFile("../../web/tones.js")
	if err != nil {
		t.Fatal(err)
	}
	re := regexp.MustCompile(`(?m)^ ([a-z]+):(\[\[[^\n]*?\]\]),?`)
	seen := map[string]string{}
	rows := re.FindAllStringSubmatch(string(b), -1)
	if len(rows) != 19 {
		t.Fatalf("found %d tones", len(rows))
	}
	for _, r := range rows {
		notes := regexp.MustCompile(`\s`).ReplaceAllString(r[2], "")
		if other, dup := seen[notes]; dup {
			t.Errorf("%s and %s sound the same", r[1], other)
		}
		seen[notes] = r[1]
	}
	for _, name := range []string{"started", "paused", "failed", "runout", "firstlayer", "nearly", "cooled", "offline", "online", "door", "ask", "pairok", "pairno", "signin", "update", "success", "warn", "error", "tap"} {
		found := false
		for _, r := range rows {
			if r[1] == name {
				found = true
			}
		}
		if !found {
			t.Errorf("no tone named %s", name)
		}
	}
}
