package demo

import (
	"archive/zip"
	"bytes"
	"encoding/binary"
	"io"
	"net/http"
	"strings"
)

// FetchHost is a made-up model site. In demo mode the fetch route may fetch from it, and the answers are made up here,
// so "paste a link" can be tried without the internet. Try https://models.demo/cube.gcode.3mf (works),
// /gear.stl, /plain.gcode, /model.3mf (not sliced), /gone.3mf (404), /login (a web page), /en/models/123-cube (a model page).
const FetchHost = "models.demo"

type fetchRT struct{}

// FetchTransport answers requests for FetchHost with made-up files and nothing else (it never touches the network).
func FetchTransport() http.RoundTripper { return fetchRT{} }

func reply(req *http.Request, code int, ctype string, body []byte) (*http.Response, error) {
	h := http.Header{}
	if ctype != "" {
		h.Set("Content-Type", ctype)
	}
	return &http.Response{StatusCode: code, Status: http.StatusText(code), Header: h, Body: io.NopCloser(bytes.NewReader(body)),
		ContentLength: int64(len(body)), Request: req, Proto: "HTTP/1.1", ProtoMajor: 1, ProtoMinor: 1}, nil
}

func (fetchRT) RoundTrip(req *http.Request) (*http.Response, error) {
	if req.URL.Hostname() != FetchHost {
		return reply(req, http.StatusForbidden, "text/plain", []byte("no"))
	}
	p := strings.ToLower(req.URL.Path)
	switch {
	case strings.HasSuffix(p, "cube.gcode.3mf"):
		return reply(req, 200, "application/octet-stream", threeMF([]plateDef{{1500, 6.2, [][3]string{{"PLA", "1F74FF", "6.2"}},
			[]objDef{{601, "Cube", [4]float64{200, 140, 300, 240}}}}}))
	case strings.HasSuffix(p, "model.3mf"):
		return reply(req, 200, "application/octet-stream", zipOf("3D/3dmodel.model", "<model/>"))
	case strings.HasSuffix(p, ".stl"):
		b := make([]byte, 84+50*2)
		binary.LittleEndian.PutUint32(b[80:], 2)
		return reply(req, 200, "model/stl", b)
	case strings.HasSuffix(p, ".gcode"):
		return reply(req, 200, "text/plain", []byte("; demo\nG28\nG1 X10 Y10\nM104 S200\n"))
	case strings.HasSuffix(p, "gone.3mf"):
		return reply(req, 404, "text/plain", []byte("not here"))
	case p == "/login":
		return reply(req, 200, "text/html", []byte("<html>Log in</html>"))
	}
	return reply(req, 404, "text/plain", []byte("not here"))
}

func zipOf(name, data string) []byte {
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	w, _ := zw.Create(name)
	w.Write([]byte(data))
	zw.Close()
	return b.Bytes()
}
