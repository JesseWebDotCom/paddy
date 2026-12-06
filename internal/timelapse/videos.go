package timelapse

import (
	"errors"
	"io"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

// The printer's own timelapse videos (MP4 files from its SD card), kept as plain files in a folder beside the
// picture recordings. The file name is the printer's file name, so a video that is already here is not fetched twice.

// Video is one stored video.
type Video struct {
	Name string    `json:"name"`
	Size int64     `json:"size"`
	When time.Time `json:"when"`
}

func (s *Store) vdir() string {
	d := filepath.Join(filepath.Dir(s.dir), "timelapse-video")
	os.MkdirAll(d, 0o700)
	return d
}

// SafeVideoName reports whether a name is a plain video file name (no folders, no dots at the start).
func SafeVideoName(n string) bool {
	l := strings.ToLower(n)
	return n != "" && n == filepath.Base(n) && !strings.HasPrefix(n, ".") && !strings.ContainsAny(n, "/\\\x00") &&
		(strings.HasSuffix(l, ".mp4") || strings.HasSuffix(l, ".avi"))
}

// HasVideo is true when a video of that name is stored.
func (s *Store) HasVideo(name string) bool {
	if !SafeVideoName(name) {
		return false
	}
	st, err := os.Stat(filepath.Join(s.vdir(), name))
	return err == nil && !st.IsDir()
}

// SaveVideo writes a video through fill, into a temporary file that becomes the video only when fill succeeds.
func (s *Store) SaveVideo(name string, fill func(io.Writer) error) error {
	if !SafeVideoName(name) {
		return errors.New("bad video name")
	}
	tmp, err := os.CreateTemp(s.vdir(), ".part-*")
	if err != nil {
		return err
	}
	defer os.Remove(tmp.Name())
	if err := fill(tmp); err != nil {
		tmp.Close()
		return err
	}
	if err := tmp.Close(); err != nil {
		return err
	}
	return os.Rename(tmp.Name(), filepath.Join(s.vdir(), name))
}

// Videos lists the stored videos, newest first (by file time).
func (s *Store) Videos() []Video {
	es, _ := os.ReadDir(s.vdir())
	out := []Video{}
	for _, e := range es {
		if e.IsDir() || !SafeVideoName(e.Name()) {
			continue
		}
		if st, err := e.Info(); err == nil {
			out = append(out, Video{Name: e.Name(), Size: st.Size(), When: st.ModTime()})
		}
	}
	sort.Slice(out, func(i, j int) bool { return out[i].When.After(out[j].When) })
	return out
}

// VideoPath is the file of a stored video.
func (s *Store) VideoPath(name string) (string, bool) {
	if !s.HasVideo(name) {
		return "", false
	}
	return filepath.Join(s.vdir(), name), true
}

// DeleteVideo removes a stored video.
func (s *Store) DeleteVideo(name string) bool {
	p, ok := s.VideoPath(name)
	return ok && os.Remove(p) == nil
}

// PurgeVideos removes videos older than keep (0 keeps all ages), then the oldest ones until the total is within
// maxBytes (0 for no cap). It returns the names it removed.
func (s *Store) PurgeVideos(keep time.Duration, maxBytes int64) []string {
	var gone []string
	vs := s.Videos() // newest first
	now := s.Now()
	var kept []Video
	for _, v := range vs {
		if keep > 0 && now.Sub(v.When) > keep && s.DeleteVideo(v.Name) {
			gone = append(gone, v.Name)
			continue
		}
		kept = append(kept, v)
	}
	if maxBytes > 0 {
		var total int64
		for _, v := range kept {
			total += v.Size
		}
		for i := len(kept) - 1; i >= 0 && total > maxBytes; i-- { // oldest first
			if s.DeleteVideo(kept[i].Name) {
				gone = append(gone, kept[i].Name)
				total -= kept[i].Size
			}
		}
	}
	return gone
}
