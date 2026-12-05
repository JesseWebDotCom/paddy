package help

import (
	"encoding/json"
	"os"
	"os/exec"
	"path/filepath"
	"testing"
)

type expect struct {
	Ready struct {
		Button string `json:"button"`
		Go     string `json:"go"`
		Fix    string `json:"fix"`
	} `json:"ready"`
	Checks map[string]string `json:"checks"`
	Step   *string           `json:"step"`
	Tip    *string           `json:"tip"`
	Stuck  *string           `json:"stuck"`
}

type state struct {
	Name    string         `json:"name"`
	Facts   map[string]any `json:"facts"`
	Retired []string       `json:"retired"`
	Expect  expect         `json:"expect"`
}

// Every mocked printer state must give the guidance the fixtures say, when the real web code
// (web/guide.js, with the real web/lessons.js) runs it under node. The Tab5 runs the same states
// against paddy_guide.c in tab5/tests.
func TestWebGuidanceForEveryMockedState(t *testing.T) {
	node, err := exec.LookPath("node")
	if err != nil {
		t.Skip("node is not installed")
	}
	b, err := os.ReadFile("states.json")
	if err != nil {
		t.Fatal(err)
	}
	var doc struct {
		States []state `json:"states"`
	}
	if err := json.Unmarshal(b, &doc); err != nil {
		t.Fatal(err)
	}
	if len(doc.States) < 15 {
		t.Fatalf("only %d mocked states", len(doc.States))
	}
	have := map[string]bool{}
	for _, s := range doc.States {
		have[s.Name] = true
	}
	for _, n := range []string{"idle-no-files", "idle-with-files", "not-connected", "no-filament", "first-layer", "done-hot", "failed", "runout"} {
		if !have[n] {
			t.Errorf("the mocked state %q is missing", n)
		}
	}
	script := `
const fs=require('fs'),vm=require('vm');
const src=fs.readFileSync('../web/lessons.js','utf8')+'\n'+fs.readFileSync('../web/guide.js','utf8')+
 '\nthis.out=(f,ret)=>{const r=gReady(f),t=gTipFor(f,ret),s=gStep(f),k=gStuck(f);const c={};GD.checks.forEach(k=>c[k.id]=gCheck(k,f));return {ready:{button:r.button,go:r.go||"",fix:r.fix||""},checks:c,step:s?s.step:null,tip:t?t.id:null,stuck:k?k.lesson+":"+k.card:null}};';
const ctx={document:{createElement:()=>({}),head:{appendChild(){}}},console};
vm.createContext(ctx);vm.runInContext(src,ctx);
const states=JSON.parse(fs.readFileSync('states.json','utf8')).states;
console.log(JSON.stringify(states.map(s=>({name:s.name,got:ctx.out(s.facts,s.retired)}))));
`
	dir := t.TempDir()
	js := filepath.Join(dir, "run.js")
	if err := os.WriteFile(js, []byte(script), 0o600); err != nil {
		t.Fatal(err)
	}
	cmd := exec.Command(node, js)
	cmd.Dir = "."
	out, err := cmd.CombinedOutput()
	if err != nil {
		t.Fatalf("node: %v\n%s", err, out)
	}
	var got []struct {
		Name string `json:"name"`
		Got  expect `json:"got"`
	}
	if err := json.Unmarshal(out, &got); err != nil {
		t.Fatalf("%v\n%s", err, out)
	}
	for i, s := range doc.States {
		g, w := got[i].Got, s.Expect
		if g.Ready.Button != w.Ready.Button || g.Ready.Go != w.Ready.Go || g.Ready.Fix != w.Ready.Fix {
			t.Errorf("%s: ready is %+v, want %+v", s.Name, g.Ready, w.Ready)
		}
		for k, v := range w.Checks {
			if g.Checks[k] != v {
				t.Errorf("%s: check %s is %q, want %q", s.Name, k, g.Checks[k], v)
			}
		}
		if (g.Step == nil) != (w.Step == nil) || g.Step != nil && *g.Step != *w.Step {
			t.Errorf("%s: step is %v, want %v", s.Name, ptr(g.Step), ptr(w.Step))
		}
		if (g.Tip == nil) != (w.Tip == nil) || g.Tip != nil && *g.Tip != *w.Tip {
			t.Errorf("%s: tip is %v, want %v", s.Name, ptr(g.Tip), ptr(w.Tip))
		}
		if (g.Stuck == nil) != (w.Stuck == nil) || g.Stuck != nil && *g.Stuck != *w.Stuck {
			t.Errorf("%s: stuck hint is %v, want %v", s.Name, ptr(g.Stuck), ptr(w.Stuck))
		}
	}
}

func ptr(s *string) string {
	if s == nil {
		return "none"
	}
	return *s
}
