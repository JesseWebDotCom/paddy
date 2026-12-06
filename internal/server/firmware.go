package server

import (
	"encoding/json"
	"log"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"sync"
	"time"
)

// The Tab5 updates itself over the home network from this server. tools/publish-firmware.sh copies a build into
// <data>/firmware/: paddy-tab5.bin and manifest.json ({"version","size","sha256"}). Nothing here talks to the internet.
const (
	firmwareImage    = "paddy-tab5.bin"
	firmwareManifest = "manifest.json"
)

var sha256Hex = regexp.MustCompile(`^[0-9a-f]{64}$`)

type firmwareInfo struct {
	Version string `json:"version"`
	Size    int64  `json:"size"`
	SHA256  string `json:"sha256"`
	Sig     string `json:"sig,omitempty"` // hex DER ECDSA signature over "paddy-tab5|version|size|sha256", from tools/publish-firmware.sh when a signing key exists
}

// firmwareRoutes adds the manifest and the image, behind the same sign-in as everything else.
func (s *Server) firmwareRoutes(mux *http.ServeMux, guard func(http.Handler) http.Handler) {
	if s.FirmwareDir == "" {
		return
	}
	mux.Handle("/api/firmware", guard(http.HandlerFunc(s.firmwareInfo)))
	mux.Handle("/api/firmware/image", guard(http.HandlerFunc(s.firmwareFile)))
}

// readFirmware returns the published manifest when it is complete and the image matches its size.
func (s *Server) readFirmware() (firmwareInfo, bool) {
	var fi firmwareInfo
	b, err := os.ReadFile(filepath.Join(s.FirmwareDir, firmwareManifest))
	if err != nil || json.Unmarshal(b, &fi) != nil {
		return fi, false
	}
	st, err := os.Stat(filepath.Join(s.FirmwareDir, firmwareImage))
	if err != nil || !st.Mode().IsRegular() || st.Size() != fi.Size || fi.Size <= 0 || fi.Version == "" || !sha256Hex.MatchString(fi.SHA256) {
		return fi, false
	}
	return fi, true
}

func (s *Server) firmwareInfo(w http.ResponseWriter, r *http.Request) {
	log.Printf("firmware: manifest asked for by %s (Tab5 runs %q)", r.RemoteAddr, r.Header.Get("X-Tab5-Version"))
	fi, ok := s.readFirmware()
	if !ok {
		http.Error(w, "no Tab5 firmware is published on this server", http.StatusNotFound)
		return
	}
	writeJSON(w, fi)
}

func (s *Server) firmwareFile(w http.ResponseWriter, r *http.Request) {
	log.Printf("firmware: image requested by %s (Tab5 runs %q, range %q)", r.RemoteAddr, r.Header.Get("X-Tab5-Version"), r.Header.Get("Range"))
	if _, ok := s.readFirmware(); !ok {
		http.Error(w, "no Tab5 firmware is published on this server", http.StatusNotFound)
		return
	}
	f, err := os.Open(filepath.Join(s.FirmwareDir, firmwareImage))
	if err != nil {
		http.Error(w, "the firmware file cannot be read", http.StatusInternalServerError)
		return
	}
	defer f.Close()
	st, _ := f.Stat()
	defer s.markDownload()() // tools/publish-firmware.sh refuses to replace the image while this file exists
	w.Header().Set("Content-Type", "application/octet-stream")
	w.Header().Set("Cache-Control", "no-store")
	cw := &countWriter{ResponseWriter: w}
	start := time.Now()
	http.ServeContent(cw, r, firmwareImage, st.ModTime(), f)
	want, _ := strconv.ParseInt(cw.Header().Get("Content-Length"), 10, 64)
	state := "stopped early (the Tab5 disconnected)"
	if want > 0 && cw.n >= want {
		state = "complete"
	}
	log.Printf("firmware: image to %s: %d of %d bytes in %s, %s", r.RemoteAddr, cw.n, want, time.Since(start).Round(time.Millisecond), state)
}

var (
	dlMu sync.Mutex
	dlN  int
)

// markDownload records a download in progress in <data>/firmware.active (touched while any download runs and for two
// minutes after, since an install makes several requests) and returns the function that ends it.
func (s *Server) markDownload() func() {
	flag := filepath.Join(filepath.Dir(s.FirmwareDir), "firmware.active")
	dlMu.Lock()
	dlN++
	dlMu.Unlock()
	os.WriteFile(flag, []byte(time.Now().Format(time.RFC3339)+"\n"), 0o600)
	return func() {
		dlMu.Lock()
		dlN--
		dlMu.Unlock()
		os.WriteFile(flag, []byte(time.Now().Format(time.RFC3339)+"\n"), 0o600)
	}
}

// countWriter counts the bytes a download really sent, so the log shows whether an install finished.
type countWriter struct {
	http.ResponseWriter
	n int64
}

func (c *countWriter) Write(b []byte) (int, error) {
	k, err := c.ResponseWriter.Write(b)
	c.n += int64(k)
	return k, err
}
