package fetch

import (
	"archive/zip"
	"bytes"
	"context"
	"crypto/x509"
	"encoding/binary"
	"errors"
	"fmt"
	"net"
	"net/http"
	"net/http/httptest"
	"net/url"
	"os"
	"strings"
	"testing"
	"time"
)

func zipOf(parts map[string][]byte) []byte {
	var b bytes.Buffer
	w := zip.NewWriter(&b)
	for n, d := range parts {
		f, _ := w.Create(n)
		f.Write(d)
	}
	w.Close()
	return b.Bytes()
}

// a server on the loopback address that stands in for a model site called example.com
func site(t *testing.T, h http.Handler) (*Fetcher, string) {
	t.Helper()
	srv := httptest.NewTLSServer(h)
	t.Cleanup(srv.Close)
	pool := x509.NewCertPool()
	pool.AddCert(srv.Certificate())
	u, _ := url.Parse(srv.URL)
	f := New(func() []string { return []string{"example.com"} })
	f.TempDir = t.TempDir()
	f.Port = u.Port()
	f.RootCAs = pool
	f.LookupIP = func(ctx context.Context, host string) ([]net.IP, error) {
		return []net.IP{net.ParseIP("127.0.0.1")}, nil
	}
	f.IsPublic = func(net.IP) bool { return true } // the real rule is tested below
	f.Timeout = 5 * time.Second
	return f, "https://example.com:" + u.Port()
}

func wantMsg(t *testing.T, err error, sub string) {
	t.Helper()
	if err == nil {
		t.Fatalf("no error, wanted one mentioning %q", sub)
	}
	var pe *Error
	if !errors.As(err, &pe) {
		t.Fatalf("not a friendly error: %T %v", err, err)
	}
	if !strings.Contains(strings.ToLower(err.Error()), strings.ToLower(sub)) {
		t.Fatalf("error %q does not mention %q", err, sub)
	}
}

func TestDownloadsASlicedFile(t *testing.T) {
	data := zipOf(map[string][]byte{"Metadata/slice_info.config": []byte("<config/>")})
	f, base := site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/octet-stream")
		w.Header().Set("Content-Disposition", `attachment; filename="Phone stand.gcode.3mf"`)
		w.Write(data)
	}))
	got, err := f.Download(context.Background(), base+"/download/1")
	if err != nil {
		t.Fatal(err)
	}
	defer got.Close()
	if got.Kind != Sliced3MF || got.Name != "Phone stand.gcode.3mf" || got.Size != int64(len(data)) {
		t.Fatalf("%+v", got)
	}
}

func TestNameComesFromTheLinkWhenThereIsNoHeader(t *testing.T) {
	f, base := site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write(zipOf(map[string][]byte{"a": []byte("x")})) }))
	got, err := f.Download(context.Background(), base+"/files/cube%20one.3mf")
	if err != nil {
		t.Fatal(err)
	}
	defer got.Close()
	if got.Name != "cube one.3mf" {
		t.Fatal(got.Name)
	}
}

func TestLinkRules(t *testing.T) {
	f := New(func() []string { return []string{"example.com"} })
	for link, want := range map[string]string{
		"http://example.com/a.3mf":             "https",
		"ftp://example.com/a.3mf":              "https",
		"https://user:pw@example.com/a.3mf":    "name or password",
		"https://127.0.0.1/a.3mf":              "name of the site",
		"https://192.168.1.10/a.3mf":           "name of the site",
		"https://[::1]/a.3mf":                  "name of the site",
		"https://example.com:8443/a.3mf":       "standard https port",
		"https://evil.com/a.3mf":               "not on your list",
		"https://example.com.evil.com/a.3mf":   "not on your list",
		"https://notexample.com/a.3mf":         "not on your list",
		"":                                     "paste a link",
		"not a link":                           "link",
		"https://" + strings.Repeat("a", 2100): "paste a link",
	} {
		_, err := f.CheckURL(link)
		wantMsg(t, err, want)
	}
	for _, ok := range []string{"https://example.com/a.3mf", "https://files.example.com/x/y.3mf?token=1", "https://EXAMPLE.com./a.3mf"} {
		if _, err := f.CheckURL(ok); err != nil {
			t.Errorf("%s: %v", ok, err)
		}
	}
}

func TestPageAndLoginAreRefused(t *testing.T) {
	f, base := site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		switch r.URL.Path {
		case "/page":
			w.Header().Set("Content-Type", "text/html; charset=utf-8")
			w.Write([]byte("<html>Log in</html>"))
		case "/json":
			w.Header().Set("Content-Type", "application/json")
			w.Write([]byte("{}"))
		case "/forbidden":
			http.Error(w, "no", 403)
		case "/missing":
			http.NotFound(w, r)
		}
	}))
	for path, want := range map[string]string{"/page": "web page", "/json": "not a model file", "/forbidden": "login", "/missing": "404"} {
		_, err := f.Download(context.Background(), base+path)
		wantMsg(t, err, want)
	}
}

func TestRedirectsAreCheckedEveryHop(t *testing.T) {
	data := zipOf(map[string][]byte{"a": []byte("x")})
	var f *Fetcher
	var base string
	f, base = site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		switch r.URL.Path {
		case "/to-lan":
			http.Redirect(w, r, "https://192.168.1.5/x.3mf", 302)
		case "/to-loopback":
			http.Redirect(w, r, "https://127.0.0.1/x.3mf", 302)
		case "/to-http":
			http.Redirect(w, r, "http://example.com/x.3mf", 302)
		case "/to-other":
			http.Redirect(w, r, "https://other.example.org/x.3mf", 302)
		case "/to-port":
			http.Redirect(w, r, "https://example.com:22/x.3mf", 302)
		case "/loop":
			http.Redirect(w, r, "/loop", 302)
		case "/good":
			http.Redirect(w, r, "/final.3mf", 302)
		case "/final.3mf":
			w.Write(data)
		}
	}))
	for path, want := range map[string]string{"/to-lan": "may not go", "/to-loopback": "may not go", "/to-http": "https", "/to-other": "not on your list", "/to-port": "standard https port", "/loop": "too many"} {
		_, err := f.Download(context.Background(), base+path)
		wantMsg(t, err, want)
	}
	got, err := f.Download(context.Background(), base+"/good")
	if err != nil {
		t.Fatal(err)
	}
	got.Close()
}

// The address check is made on what the name resolves to, and every answer must be public.
func TestNamesThatResolveInsideTheNetworkAreRefused(t *testing.T) {
	for _, ips := range [][]string{{"127.0.0.1"}, {"192.168.1.20"}, {"10.0.0.7"}, {"172.16.5.5"}, {"169.254.169.254"}, {"::1"}, {"fd00::1"},
		{"93.184.216.34", "10.0.0.1"}, // DNS rebinding style: one good answer hides a private one
		{"::ffff:127.0.0.1"}} {
		dialed := false
		f, base := site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { dialed = true; w.Write(zipOf(nil)) }))
		f.IsPublic = nil // use the real rule
		f.LookupIP = func(ctx context.Context, host string) ([]net.IP, error) {
			var out []net.IP
			for _, s := range ips {
				out = append(out, net.ParseIP(s))
			}
			return out, nil
		}
		_, err := f.Download(context.Background(), base+"/a.3mf")
		wantMsg(t, err, "inside a network")
		if dialed {
			t.Fatalf("%v: the server was reached", ips)
		}
	}
}

func TestEachConnectionResolvesOnceAndUsesThatAnswer(t *testing.T) {
	calls := 0
	f, base := site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write(zipOf(map[string][]byte{"a": []byte("x")})) }))
	f.LookupIP = func(ctx context.Context, host string) ([]net.IP, error) {
		calls++
		if calls > 1 { // a name that changes its answer after the check
			return []net.IP{net.ParseIP("10.0.0.1")}, nil
		}
		return []net.IP{net.ParseIP("127.0.0.1")}, nil
	}
	got, err := f.Download(context.Background(), base+"/a.3mf")
	if err != nil {
		t.Fatal(err)
	}
	got.Close()
	if calls != 1 {
		t.Fatalf("resolved %d times", calls)
	}
}

func TestPublicAddresses(t *testing.T) {
	for s, want := range map[string]bool{
		"93.184.216.34": true, "8.8.8.8": true, "2606:2800:220:1::1": true,
		"127.0.0.1": false, "127.5.5.5": false, "10.1.2.3": false, "172.16.0.1": false, "172.31.255.255": false, "192.168.0.1": false,
		"169.254.1.1": false, "0.0.0.0": false, "100.64.0.1": false, "100.127.255.255": false, "224.0.0.1": false, "255.255.255.255": false,
		"198.18.0.1": false, "192.0.2.4": false, "::1": false, "::": false, "fc00::1": false, "fe80::1": false, "ff02::1": false,
		"::ffff:127.0.0.1": false, "::ffff:192.168.1.1": false, "::ffff:8.8.8.8": true, "64:ff9b::1": false, "2001:db8::1": false,
	} {
		if got := Public(net.ParseIP(s)); got != want {
			t.Errorf("Public(%s) = %v, want %v", s, got, want)
		}
	}
}

func TestSizeAndTimeLimits(t *testing.T) {
	f, base := site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		switch "/" + strings.Split(r.URL.Path, "/")[1] {
		case "/declared":
			w.Header().Set("Content-Length", "500000")
			w.Write(make([]byte, 500000))
		case "/stream": // no Content-Length: the cap has to hold anyway
			fl := w.(http.Flusher)
			for i := 0; i < 100; i++ {
				w.Write(make([]byte, 10000))
				fl.Flush()
			}
		case "/slow":
			time.Sleep(2 * time.Second)
			w.Write(zipOf(nil))
		}
	}))
	f.MaxBytes = 100000
	for _, p := range []string{"/declared", "/stream"} {
		_, err := f.Download(context.Background(), base+p+"/big.3mf")
		wantMsg(t, err, "larger than")
	}
	f.Timeout = 300 * time.Millisecond
	_, err := f.Download(context.Background(), base+"/slow/a.3mf")
	wantMsg(t, err, "too long")
}

func TestContentHasToMatchTheName(t *testing.T) {
	stlBin := func(n int) []byte {
		b := make([]byte, 84+50*n)
		binary.LittleEndian.PutUint32(b[80:], uint32(n))
		return b
	}
	bomb := zipOf(map[string][]byte{"Metadata/big.gcode": make([]byte, 4<<20)}) // zeros: shrinks about a thousand to one
	var many bytes.Buffer
	zw := zip.NewWriter(&many)
	for i := 0; i < maxEntries+10; i++ {
		zw.Create(fmt.Sprintf("p%d", i))
	}
	zw.Close()
	files := map[string][]byte{
		"/a.3mf":        zipOf(map[string][]byte{"x": []byte("y")}),
		"/fake.3mf":     []byte("this is plain text, not a zip"),
		"/page.3mf":     []byte("<html><body>Sign in</body></html>"),
		"/bomb.3mf":     bomb,
		"/many.3mf":     many.Bytes(),
		"/trunc.3mf":    zipOf(map[string][]byte{"x": []byte("y")})[:20],
		"/ok.stl":       stlBin(3),
		"/ascii.stl":    []byte("solid cube\n facet normal 0 0 1\n  outer loop\n  endloop\n endfacet\nendsolid cube\n"),
		"/fake.stl":     []byte("hello"),
		"/short.stl":    stlBin(3)[:100],
		"/ok.gcode":     []byte("; generated\nG28\nG1 X10 Y10\nM104 S200\n"),
		"/binary.gcode": append([]byte("G28\n"), make([]byte, 400)...),
		"/note.txt":     []byte("hello"),
	}
	f, base := site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if d, ok := files[r.URL.Path]; ok {
			w.Header().Set("Content-Type", "application/octet-stream")
			w.Write(d)
		}
	}))
	for p, want := range map[string]Kind{"/a.3mf": Sliced3MF, "/ok.stl": STL, "/ascii.stl": STL, "/ok.gcode": GCode} {
		got, err := f.Download(context.Background(), base+p)
		if err != nil {
			t.Fatalf("%s: %v", p, err)
		}
		if got.Kind != want {
			t.Errorf("%s: kind %s", p, got.Kind)
		}
		got.Close()
	}
	for p, want := range map[string]string{
		"/fake.3mf": "not one", "/page.3mf": "not one", "/bomb.3mf": "shrinks", "/many.3mf": "too many parts", "/trunc.3mf": "damaged",
		"/fake.stl": "not a sound one", "/short.stl": "not a sound one", "/binary.gcode": "does not look like", "/note.txt": "not one",
	} {
		_, err := f.Download(context.Background(), base+p)
		wantMsg(t, err, want)
	}
}

func TestNothingIsLeftBehindOnAFailure(t *testing.T) {
	f, base := site(t, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write([]byte("not a zip")) }))
	dir := f.TempDir
	if _, err := f.Download(context.Background(), base+"/a.3mf"); err == nil {
		t.Fatal("wanted an error")
	}
	ents, _ := readDir(dir)
	if len(ents) != 0 {
		t.Fatalf("left behind: %v", ents)
	}
}

func readDir(d string) ([]string, error) {
	es, err := os.ReadDir(d)
	var out []string
	for _, e := range es {
		out = append(out, e.Name())
	}
	return out, err
}
