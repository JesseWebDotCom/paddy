package server

import (
	"archive/zip"
	"bytes"
	"context"
	"crypto/x509"
	"encoding/json"
	"net"
	"net/http"
	"net/http/httptest"
	"net/url"
	"strings"
	"sync/atomic"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/audit"
	"github.com/JesseWebDotCom/paddy/internal/fetch"
)

// aSite makes a model site on this machine for the fetch route to talk to, called example.com.
func aSite(t *testing.T, e *env, h http.Handler) (base string, hits *int32) {
	t.Helper()
	var n int32
	srv := httptest.NewTLSServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { atomic.AddInt32(&n, 1); h.ServeHTTP(w, r) }))
	t.Cleanup(srv.Close)
	pool := x509.NewCertPool()
	pool.AddCert(srv.Certificate())
	u, _ := url.Parse(srv.URL)
	f := fetch.New(func() []string { return []string{"example.com"} })
	f.Port, f.RootCAs, f.TempDir = u.Port(), pool, t.TempDir()
	f.LookupIP = func(context.Context, string) ([]net.IP, error) { return []net.IP{net.ParseIP("127.0.0.1")}, nil }
	f.IsPublic = func(net.IP) bool { return true }
	e.s.jobs.Fetcher = f
	a, err := audit.Open(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	e.s.Audit = a
	return "https://example.com:" + u.Port(), &n
}

func zipWith(parts map[string]string) []byte {
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	for n, d := range parts {
		w, _ := zw.Create(n)
		w.Write([]byte(d))
	}
	zw.Close()
	return b.Bytes()
}

type reply struct {
	Saved   bool   `json:"saved"`
	Kind    string `json:"kind"`
	Name    string `json:"name"`
	Message string `json:"message"`
}

func fetchIt(t *testing.T, e *env, link string) (int, reply, string) {
	code, body := e.post("/api/library/fetch", `{"url":`+jsonStr(link)+`}`)
	var r reply
	json.Unmarshal([]byte(body), &r)
	return code, r, body
}

func jsonStr(s string) string { b, _ := json.Marshal(s); return string(b) }

func auditHas(e *env, sub string) bool {
	for _, en := range e.s.Audit.Recent(50) {
		if strings.Contains(en.What, sub) {
			return true
		}
	}
	return false
}

func TestFetchPutsASlicedFileInTheLibraryAndStartsNothing(t *testing.T) {
	e := newEnv(t)
	data := sliced3mf()
	base, _ := aSite(t, e, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/octet-stream")
		w.Write(data)
	}))
	code, r, body := fetchIt(t, e, base+"/files/Cube.gcode.3mf")
	if code != 200 || !r.Saved || r.Name != "Cube.gcode.3mf" || !strings.Contains(r.Message, "Nothing starts by itself") {
		t.Fatalf("%d %s", code, body)
	}
	_, list := e.post("/api/library", "{}")
	_ = list
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/library", nil))
	if !strings.Contains(w.Body.String(), "Cube.gcode.3mf") {
		t.Fatalf("not in the library: %s", w.Body.String())
	}
	if sawProjectFile(e) || len(e.ff.stored) != 0 {
		t.Fatal("fetching sent something to the printer")
	}
	if !auditHas(e, "fetched Cube.gcode.3mf from example.com") {
		t.Fatalf("not in the activity log: %+v", e.s.Audit.Recent(10))
	}
}

func TestFetchSaysWhatToDoWithFilesItCannotKeep(t *testing.T) {
	e := newEnv(t)
	stl := make([]byte, 84+50)
	stl[80] = 1
	base, _ := aSite(t, e, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		switch {
		case strings.HasSuffix(r.URL.Path, ".stl"):
			w.Write(stl)
		case strings.HasSuffix(r.URL.Path, ".gcode"):
			w.Write([]byte("; sliced\nG28\nG1 X5\n"))
		default: // a model 3mf: a zip with no slice information
			w.Write(zipWith(map[string]string{"3D/3dmodel.model": "<model/>"}))
		}
	}))
	for path, want := range map[string]string{"/m.stl": "cannot slice", "/m.gcode": "does not say which printer", "/m.3mf": "not a sliced file"} {
		code, r, body := fetchIt(t, e, base+path)
		if code != 200 || r.Saved || !strings.Contains(r.Message, want) {
			t.Fatalf("%s: %d %s", path, code, body)
		}
	}
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/library", nil))
	if strings.TrimSpace(w.Body.String()) != "[]" && strings.TrimSpace(w.Body.String()) != "null" {
		t.Fatalf("something was kept: %s", w.Body.String())
	}
}

func TestAModelPageIsExplainedWithoutConnecting(t *testing.T) {
	e := newEnv(t)
	base, hits := aSite(t, e, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write([]byte("x")) }))
	for _, p := range []string{"/en/models/123-cube", "/model/456-gear", "/thing:789", "/en/models/1/print-profile"} {
		code, r, body := fetchIt(t, e, base+p)
		if code != 200 || r.Kind != "page" || !strings.Contains(r.Message, "download") {
			t.Fatalf("%s: %d %s", p, code, body)
		}
	}
	if atomic.LoadInt32(hits) != 0 {
		t.Fatal("Paddy connected to a model page")
	}
}

func TestFetchRefusesWhatItShould(t *testing.T) {
	e := newEnv(t)
	base, hits := aSite(t, e, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		http.Redirect(w, r, "https://192.168.1.9/x.3mf", 302)
	}))
	for link, want := range map[string]string{
		"http://example.com/a.3mf": "https",
		"https://evil.com/a.3mf":   "not on your list",
		"https://127.0.0.1/a.3mf":  "name of the site",
		"https://10.0.0.5/a.3mf":   "name of the site",
		"file:///etc/passwd":       "link",
		"":                         "paste a link",
		base + "/redirect.3mf":     "may not go",
	} {
		code, _, body := fetchIt(t, e, link)
		if code != 400 || !strings.Contains(strings.ToLower(body), want) {
			t.Fatalf("%q: %d %s", link, code, body)
		}
	}
	if atomic.LoadInt32(hits) != 1 { // only the redirecting one reached the (fake) site
		t.Fatalf("hits: %d", atomic.LoadInt32(hits))
	}
	if !auditHas(e, "refused") {
		t.Fatal("refusals are not in the activity log")
	}
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/library/fetch", nil))
	if w.Code != 405 {
		t.Fatalf("GET: %d", w.Code)
	}
}

func TestTheSitesList(t *testing.T) {
	e := newEnv(t)
	get := func() (int, map[string]any) {
		w := httptest.NewRecorder()
		e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/sites", nil))
		var m map[string]any
		json.Unmarshal(w.Body.Bytes(), &m)
		return w.Code, m
	}
	if code, m := get(); code != 200 || m["custom"] != false || len(m["sites"].([]any)) != 5 || !strings.Contains(jsonStr(toJSON(m)), "MakerWorld") {
		t.Fatalf("%d %v", code, m)
	}
	if code, body := e.post("/api/sites", `{"sites":[{"name":"My site","url":"https://models.example.net/"}]}`); code != 200 {
		t.Fatalf("%d %s", code, body)
	}
	_, m := get()
	if m["custom"] != true || len(m["sites"].([]any)) != 1 {
		t.Fatalf("%v", m)
	}
	hosts := e.s.jobs.Settings.FetchHosts()
	if len(hosts) != 1 || hosts[0] != "models.example.net" {
		t.Fatalf("fetch hosts: %v", hosts)
	}
	for _, bad := range []string{`{"sites":[{"name":"x","url":"http://a.example.com/"}]}`, `{"sites":[{"name":"x","url":"https://192.168.1.2/"}]}`,
		`{"sites":[{"name":"","url":"https://a.example.com/"}]}`, `{"sites":[{"name":"x","url":"https://localhost/"}]}`} {
		if code, _ := e.post("/api/sites", bad); code != 400 {
			t.Fatalf("accepted %s", bad)
		}
	}
	// saving the costs does not touch the sites list
	e.post("/api/settings", `{"pricePerKg":20,"watts":100,"currency":"$"}`)
	if _, m := get(); m["custom"] != true {
		t.Fatal("the costs screen wiped the sites list")
	}
	e.post("/api/sites", `{"reset":true}`)
	if _, m := get(); m["custom"] != false {
		t.Fatal("reset did not work")
	}
}

func toJSON(v any) string { b, _ := json.Marshal(v); return string(b) }

func TestTheSendPageIsServed(t *testing.T) {
	e := newEnv(t)
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/send", nil))
	if w.Code != 200 || !strings.Contains(w.Body.String(), "send page") {
		t.Fatalf("%d %s", w.Code, w.Body.String())
	}
}

// A blocker that is a judgment call can be confirmed past by the owner. A hard stop cannot.
func TestOverridingABlocker(t *testing.T) {
	e := newEnv(t)
	other := zipWith(map[string]string{
		"Metadata/slice_info.config": `<config><plate><metadata key="index" value="1"/><metadata key="printer_model_id" value="N1"/>
<filament id="1" type="PLA" color="#ff0000" used_g="10"/></plate></config>`,
		"Metadata/plate_1.gcode": "G1",
	})
	if code, body := e.upload(t, "mini.gcode.3mf", other); code != 200 {
		t.Fatalf("%d %s", code, body)
	}
	start := func(extra string) (int, string) {
		return e.post("/api/print/start", `{"source":"library","name":"mini.gcode.3mf","plate":1,"useAms":true,"ams":[0]`+extra+`}`)
	}
	code, body := e.post("/api/print/check", `{"source":"library","name":"mini.gcode.3mf","plate":1,"useAms":true,"ams":[0]}`)
	if code != 200 || !strings.Contains(body, `"code":"model"`) || !strings.Contains(body, `"canOverride":true`) || !strings.Contains(body, "Slice it again for the P1S") {
		t.Fatalf("check: %d %s", code, body)
	}
	if code, _ := start(""); code != 409 {
		t.Fatalf("started with a blocker: %d", code)
	}
	if code, _ := start(`,"override":true`); code != 204 {
		t.Fatalf("owner override: %d", code)
	}
	if !sawProjectFile(e) {
		t.Fatal("nothing was sent after the override")
	}
	e.p.got = nil
	if code, _ := e.post("/api/print/start", `{"source":"library","name":"mini.gcode.3mf","plate":1,"useAms":true,"ams":[3],"override":true}`); code != 409 {
		t.Fatalf("an empty slot was overridden: %d", code)
	}
	if sawProjectFile(e) {
		t.Fatal("a hard stop was overridden")
	}
}
