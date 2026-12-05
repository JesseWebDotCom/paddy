// Package help only holds the test that keeps the guided help in step. The lessons are written once, in
// lessons.json, and tools/genhelp.py turns them into the tables the web app and the Tab5 read.
package help

import (
	"encoding/json"
	"os"
	"strings"
	"testing"
)

type card struct {
	Title string `json:"title"`
	Text  string `json:"text"`
	Scene string `json:"scene"`
}

type lesson struct {
	ID    string `json:"id"`
	Title string `json:"title"`
	Cards []card `json:"cards"`
}

type doc struct {
	Limits struct {
		Title    int `json:"title"`
		Text     int `json:"text"`
		Cards    int `json:"cards"`
		MinCards int `json:"minCards"`
	} `json:"limits"`
	Screens []string                    `json:"screens"`
	Context map[string]string           `json:"context"`
	Lessons []lesson                    `json:"lessons"`
	Scenes  map[string][]map[string]any `json:"scenes"`
}

func load(t *testing.T) doc {
	t.Helper()
	b, err := os.ReadFile("lessons.json")
	if err != nil {
		t.Fatal(err)
	}
	var d doc
	if err := json.Unmarshal(b, &d); err != nil {
		t.Fatal(err)
	}
	return d
}

func read(t *testing.T, p string) string {
	t.Helper()
	b, err := os.ReadFile(p)
	if err != nil {
		t.Fatal(err)
	}
	return string(b)
}

func TestEveryCardIsShortAndHasAPicture(t *testing.T) {
	d := load(t)
	if len(d.Lessons) < 10 {
		t.Fatalf("only %d lessons", len(d.Lessons))
	}
	for _, l := range d.Lessons {
		if len(l.Cards) < d.Limits.MinCards || len(l.Cards) > d.Limits.Cards {
			t.Errorf("%s has %d cards", l.ID, len(l.Cards))
		}
		for i, c := range l.Cards {
			where := l.ID + " card " + string(rune('1'+i))
			if n := len([]rune(c.Title)); n == 0 || n > d.Limits.Title {
				t.Errorf("%s: title is %d characters (limit %d)", where, n, d.Limits.Title)
			}
			if n := len([]rune(c.Text)); n == 0 || n > d.Limits.Text {
				t.Errorf("%s: text is %d characters (limit %d)", where, n, d.Limits.Text)
			}
			if strings.ContainsRune(c.Text+c.Title, '—') {
				t.Errorf("%s: em dash", where)
			}
			for _, w := range []string{" simply ", " just "} {
				if strings.Contains(" "+strings.ToLower(c.Text)+" ", w) {
					t.Errorf("%s: do not write%q", where, w)
				}
			}
			if len(d.Scenes[c.Scene]) == 0 {
				t.Errorf("%s: scene %q is missing or empty", where, c.Scene)
			}
		}
	}
}

// The topics a beginner needs. A lesson that is renamed or dropped fails here.
func TestTheRequiredTopicsExist(t *testing.T) {
	have := map[string]bool{}
	for _, l := range load(t).Lessons {
		have[l.ID] = true
	}
	for _, id := range []string{"meet", "start", "printing", "finished", "problems", "filament", "pairing", "safety", "signals", "screens"} {
		if !have[id] {
			t.Errorf("lesson %q is missing", id)
		}
	}
}

// The web app and the Tab5 are generated from lessons.json: both must hold every card, word for word.
func TestBothClientsHaveEveryCard(t *testing.T) {
	d := load(t)
	web := read(t, "../web/lessons.js")
	c := read(t, "../tab5/components/paddy_ui/paddy_lessons.h")
	js := strings.TrimSuffix(strings.TrimSpace(strings.TrimPrefix(web, strings.SplitAfterN(web, "\n", 2)[0])), ";")
	js = strings.TrimPrefix(js, "const LESSONS=")
	var w doc
	if err := json.Unmarshal([]byte(js), &w); err != nil {
		t.Fatalf("web/lessons.js: %v", err)
	}
	if len(w.Lessons) != len(d.Lessons) {
		t.Fatalf("web has %d lessons, lessons.json has %d. Run python3 tools/genhelp.py", len(w.Lessons), len(d.Lessons))
	}
	for i, l := range d.Lessons {
		if w.Lessons[i].ID != l.ID || len(w.Lessons[i].Cards) != len(l.Cards) {
			t.Errorf("web: lesson %s differs. Run python3 tools/genhelp.py", l.ID)
			continue
		}
		if !strings.Contains(c, `HELP_LESSONS[]`) || !strings.Contains(c, `{"`+l.ID+`", `) {
			t.Errorf("tab5: lesson %s is missing", l.ID)
		}
		if n := strings.Count(c, "static const help_card_t HL_"+cIdent(l.ID)+"[]"); n != 1 {
			t.Errorf("tab5: lesson %s card table appears %d times", l.ID, n)
		}
		for j, cd := range l.Cards {
			if w.Lessons[i].Cards[j] != cd {
				t.Errorf("web: %s card %d differs. Run python3 tools/genhelp.py", l.ID, j+1)
			}
			tt, _ := json.Marshal(cd.Title)
			tx, _ := json.Marshal(cd.Text)
			if !strings.Contains(c, "{"+string(tt)+", "+string(tx)+", ") {
				t.Errorf("tab5: %s card %d (%s) is missing or different. Run python3 tools/genhelp.py", l.ID, j+1, cd.Title)
			}
		}
	}
	if n := strings.Count(c, "static const help_el_t HS_"); n != len(d.Scenes) {
		t.Errorf("tab5 has %d scenes, lessons.json has %d", n, len(d.Scenes))
	}
}

// Both drawing programs must know every kind of shape and motion the lessons use.
func TestBothClientsCanDrawEveryScene(t *testing.T) {
	d := load(t)
	kinds, anims := map[string]bool{}, map[string]bool{}
	for _, els := range d.Scenes {
		for _, e := range els {
			kinds[e["k"].(string)] = true
			if a, ok := e["a"].(map[string]any); ok {
				anims[a["t"].(string)] = true
			}
		}
	}
	web := read(t, "../web/help.js")
	tab := read(t, "../tab5/components/paddy_ui/paddy_help.c")
	for k, hk := range map[string]string{"r": "HK_RECT", "c": "HK_CIRCLE", "t": "HK_TEXT"} {
		if kinds[k] && (!strings.Contains(tab, hk) || !strings.Contains(web, "e.k==='"+k+"'") && k != "t") {
			t.Errorf("a client cannot draw the %q shape", k)
		}
	}
	for a, ha := range map[string]string{"move": "HA_MOVE", "fade": "HA_FADE", "scale": "HA_SCALE", "growx": "HA_GROWX"} {
		if anims[a] && (!strings.Contains(tab, "case "+ha) || !strings.Contains(web, "@keyframes h-"+a)) {
			t.Errorf("a client cannot play the %q motion", a)
		}
	}
}

// cIdent is how tools/genhelp.py turns a lesson id into a C name: anything that is not a letter, digit or underscore
// (the hyphen in fix-offline) becomes an underscore.
func cIdent(id string) string {
	return strings.Map(func(r rune) rune {
		if r == '_' || r >= '0' && r <= '9' || r >= 'a' && r <= 'z' || r >= 'A' && r <= 'Z' {
			return r
		}
		return '_'
	}, id)
}

// Every screen and sheet has a ? button, and the button opens a lesson of 3 to 6 cards about that screen.
func TestEveryScreenHasItsLesson(t *testing.T) {
	d := load(t)
	if len(d.Screens) < 40 {
		t.Fatalf("only %d screens listed", len(d.Screens))
	}
	by := map[string]lesson{}
	for _, l := range d.Lessons {
		by[l.ID] = l
	}
	for _, sc := range d.Screens {
		v, ok := d.Context[sc]
		if !ok {
			t.Errorf("screen %q has no lesson in context", sc)
			continue
		}
		id := strings.SplitN(v, ":", 2)[0]
		l, ok := by[id]
		if !ok {
			t.Errorf("screen %q points at the missing lesson %q", sc, id)
			continue
		}
		if len(l.Cards) < 3 || len(l.Cards) > 6 {
			t.Errorf("screen %q: lesson %q has %d cards, it needs 3 to 6", sc, id, len(l.Cards))
		}
	}
	for _, must := range []string{"idle", "printing", "paused", "runout", "lowfil", "done", "failed", "controls", "move", "filaments", "library", "filedetail", "queue", "history", "maint", "activity", "photos", "timelapse", "camera", "people", "settings", "network", "pair", "offline", "cantconnect", "sheet:stop", "sheet:plate"} {
		if _, ok := d.Context[must]; !ok {
			t.Errorf("context has no %q", must)
		}
	}
}
