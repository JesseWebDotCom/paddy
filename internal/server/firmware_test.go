package server

import (
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"testing"
)

func publish(t *testing.T, dir string, body []byte, version string) {
	t.Helper()
	sum := sha256.Sum256(body)
	m, _ := json.Marshal(firmwareInfo{Version: version, Size: int64(len(body)), SHA256: hex.EncodeToString(sum[:])})
	os.MkdirAll(dir, 0o755)
	os.WriteFile(filepath.Join(dir, firmwareImage), body, 0o644)
	os.WriteFile(filepath.Join(dir, firmwareManifest), m, 0o644)
}

func TestFirmwareRoutes(t *testing.T) {
	dir := filepath.Join(t.TempDir(), "firmware")
	s := &Server{FirmwareDir: dir}
	mux := http.NewServeMux()
	s.firmwareRoutes(mux, func(h http.Handler) http.Handler { return h })
	get := func(path string) *httptest.ResponseRecorder {
		w := httptest.NewRecorder()
		mux.ServeHTTP(w, httptest.NewRequest("GET", path, nil))
		return w
	}
	if w := get("/api/firmware"); w.Code != 404 {
		t.Fatalf("nothing published should be 404, got %d", w.Code)
	}
	body := []byte("pretend firmware image")
	publish(t, dir, body, "abc1234")
	w := get("/api/firmware")
	var fi firmwareInfo
	if w.Code != 200 || json.Unmarshal(w.Body.Bytes(), &fi) != nil || fi.Version != "abc1234" || fi.Size != int64(len(body)) {
		t.Fatalf("manifest: %d %s", w.Code, w.Body.String())
	}
	if w := get("/api/firmware/image"); w.Code != 200 || w.Body.String() != string(body) {
		t.Fatalf("image: %d %q", w.Code, w.Body.String())
	}
	os.WriteFile(filepath.Join(dir, firmwareImage), []byte("short"), 0o644) // the image no longer matches its manifest
	if w := get("/api/firmware"); w.Code != 404 {
		t.Fatalf("a mismatched image must not be offered, got %d", w.Code)
	}
	if w := get("/api/firmware/image"); w.Code != 404 {
		t.Fatalf("a mismatched image must not be served, got %d", w.Code)
	}
}

func TestFirmwareRoutesOffWithoutDir(t *testing.T) {
	s := &Server{}
	mux := http.NewServeMux()
	s.firmwareRoutes(mux, func(h http.Handler) http.Handler { return h })
	w := httptest.NewRecorder()
	mux.ServeHTTP(w, httptest.NewRequest("GET", "/api/firmware", nil))
	if w.Code != 404 {
		t.Fatalf("got %d", w.Code)
	}
}

func TestFirmwareManifestCarriesTheSignature(t *testing.T) {
	dir := filepath.Join(t.TempDir(), "firmware")
	s := &Server{FirmwareDir: dir}
	mux := http.NewServeMux()
	s.firmwareRoutes(mux, func(h http.Handler) http.Handler { return h })
	body := []byte("signed image")
	sum := sha256.Sum256(body)
	m, _ := json.Marshal(firmwareInfo{Version: "abc1234", Size: int64(len(body)), SHA256: hex.EncodeToString(sum[:]), Sig: "3045022100aa"})
	os.MkdirAll(dir, 0o755)
	os.WriteFile(filepath.Join(dir, firmwareImage), body, 0o644)
	os.WriteFile(filepath.Join(dir, firmwareManifest), m, 0o644)
	w := httptest.NewRecorder()
	mux.ServeHTTP(w, httptest.NewRequest("GET", "/api/firmware", nil))
	var fi firmwareInfo
	if w.Code != 200 || json.Unmarshal(w.Body.Bytes(), &fi) != nil || fi.Sig != "3045022100aa" {
		t.Fatalf("the signature must reach the Tab5 untouched: %d %s", w.Code, w.Body.String())
	}
}
