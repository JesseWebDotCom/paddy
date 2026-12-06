package server

import (
	"encoding/json"
	"log"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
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
	w.Header().Set("Content-Type", "application/octet-stream")
	w.Header().Set("Cache-Control", "no-store")
	http.ServeContent(w, r, firmwareImage, st.ModTime(), f)
}
