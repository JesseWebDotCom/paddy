package demo

import (
	"encoding/json"
	"os/exec"
	"strings"
	"testing"
)

// web/saver.js and the Tab5's paddy_core must agree on the screen saver: the stage for a given idle time, and where
// the roaming clock goes on each hop. The Tab5 side checks the same numbers in tab5/tests/test_core.c.
func TestSaverRulesMatchTheTab5(t *testing.T) {
	node, err := exec.LookPath("node")
	if err != nil {
		t.Skip("node is not installed")
	}
	script := `const S=require('./web/saver.js');
const out={spots:[],stages:[]};
for(let n=0;n<8;n++){const p=S.spot(n,680,400,1280,720);out.spots.push([n,p.x,p.y,S.hopMs(n)])}
const cases=[[10,30,0,false,false],[10,30,599999,false,false],[10,30,600000,false,false],[10,30,2399999,false,false],[10,30,2400000,false,false],[2,0,4000000,false,false],[0,30,99999999,false,false],[2,10,99999999,false,true],[2,10,99999999,true,false]];
for(const c of cases)out.stages.push(S.stageFor(...c));
let min=1e9,ok=true,prev=S.spot(0,680,400,1280,720);
for(let n=1;n<3000;n++){const p=S.spot(n,680,400,1280,720);if(p.x<12||p.y<12||p.x+680>1268||p.y+400>708)ok=false;min=Math.min(min,Math.abs(p.x-prev.x)+Math.abs(p.y-prev.y));prev=p;const h=S.hopMs(n);if(h<30000||h>60000)ok=false}
out.min=min;out.ok=ok;
console.log(JSON.stringify(out))`
	cmd := exec.Command(node, "-e", script)
	cmd.Dir = "../.."
	b, err := cmd.Output()
	if err != nil {
		t.Fatal(err)
	}
	var got struct {
		Spots  [][4]int
		Stages []string
		Min    int
		Ok     bool
	}
	if err := json.Unmarshal(b, &got); err != nil {
		t.Fatal(err)
	}
	want := [][4]int{{0, 106, 94, 34317}, {1, 421, 260, 38370}, {2, 515, 69, 30548}, {3, 149, 268, 40510}, {4, 35, 49, 31347}, {5, 436, 246, 37574}, {6, 567, 14, 45576}, {7, 174, 286, 31110}}
	for i := range want {
		if got.Spots[i] != want[i] {
			t.Errorf("hop %d: %v, want %v (the same numbers are in tab5/tests/test_core.c)", i, got.Spots[i], want[i])
		}
	}
	wantStages := "full full dim dim off dim full dim full"
	if g := strings.Join(got.Stages, " "); g != wantStages {
		t.Errorf("stages %q, want %q", g, wantStages)
	}
	if !got.Ok || got.Min < 100 {
		t.Errorf("hops must stay on screen, last 30 to 60 s, and move at least 100 px (min %d, ok %v)", got.Min, got.Ok)
	}
}

// The saver gate and the dialog timeouts: the same numbers as tab5/tests/test_core.c (test_saver).
func TestDialogTimeoutsMatchTheTab5(t *testing.T) {
	node, err := exec.LookPath("node")
	if err != nil {
		t.Skip("node is not installed")
	}
	script := `const S=require('./web/saver.js');
console.log(JSON.stringify([S.saverBlocked(true,true),S.saverBlocked(true,false),S.saverBlocked(false,true),S.saverBlocked(false,false),
S.dialogSecs('toast'),S.dialogSecs('alert'),S.dialogSecs('done'),S.dialogSecs('sheet'),S.dialogSecs('plate'),S.dialogLeft('plate',5000),
S.dialogLeft('alert',0),S.dialogLeft('alert',1),S.dialogLeft('alert',40000),S.dialogLeft('alert',59001),S.dialogLeft('alert',60000),S.dialogLeft('alert',90000),
S.dialogPct('sheet',0),S.dialogPct('sheet',15000),S.dialogPct('sheet',30000),S.dialogPct('plate',0)]))`
	cmd := exec.Command(node, "-e", script)
	cmd.Dir = "../.."
	b, err := cmd.Output()
	if err != nil {
		t.Fatal(err)
	}
	want := `[true,false,false,false,6,60,60,30,0,-1,60,60,20,1,0,0,100,50,0,0]`
	if g := strings.TrimSpace(string(b)); g != want {
		t.Errorf("got %s, want %s", g, want)
	}
}
