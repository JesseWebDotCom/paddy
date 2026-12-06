// Package mwcover fetches the cover picture of a MakerWorld model, once, and keeps it on disk.
//
// It asks one public address, Bambu's design service (https://api.bambulab.com/v1/design-service/design/<id>, no account and no sign-in),
// reads the cover address from the answer and downloads that one picture from MakerWorld's picture host. It never reads a model page,
// never sends a cookie or a login, and only talks to two fixed hosts over https. A model with no cover, or a failed look, is remembered
// for a day so a screen asking again does not ask the site again.
package mwcover

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/url"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"sync"
	"time"
)

// These are variables only so a test can point them at a local server; the hosts check below still applies to whatever they say.
var (
	APIBase    = "https://api.bambulab.com/v1/design-service/design/"
	allowHosts = map[string]bool{"api.bambulab.com": true, "makerworld.bblmw.com": true}
	NoneTTL    = 24 * time.Hour
)

const (
	maxJSON  = 2 << 20
	maxImage = 4 << 20
)

var idRe = regexp.MustCompile(`^[0-9]{1,12}$`)

// ErrNone means the model has no cover (or the site could not be asked); the answer is remembered.
var ErrNone = errors.New("mwcover: no cover picture")

type Fetcher struct {
	Dir    string // the cache folder; the pictures live in Dir/<id>.img
	Client *http.Client
	mu     sync.Mutex
}

func (f *Fetcher) client() *http.Client {
	if f.Client != nil {
		return f.Client
	}
	return &http.Client{Timeout: 20 * time.Second, CheckRedirect: func(req *http.Request, _ []*http.Request) error {
		return checkHost(req.URL)
	}}
}

func checkHost(u *url.URL) error {
	if !allowHosts[u.Hostname()] && !testHost(u) {
		return fmt.Errorf("mwcover: %s is not a MakerWorld address", u.Hostname())
	}
	if u.Scheme != "https" && !testHost(u) {
		return errors.New("mwcover: https only")
	}
	return nil
}

// testHost lets a test use a plain http server on 127.0.0.1 once it has set APIBase there.
func testHost(u *url.URL) bool {
	return strings.HasPrefix(APIBase, "http://127.0.0.1") && u.Hostname() == "127.0.0.1"
}

// Get returns the cover picture bytes (PNG or JPEG) of design id, from the disk cache or the site. Only digits are accepted as an id.
func (f *Fetcher) Get(ctx context.Context, id string) ([]byte, error) {
	if !idRe.MatchString(id) {
		return nil, errors.New("mwcover: not a design number")
	}
	if f.Dir == "" {
		return nil, ErrNone
	}
	f.mu.Lock() // one look at a time: screens that ask together share the answer
	defer f.mu.Unlock()
	img := filepath.Join(f.Dir, id+".img")
	none := filepath.Join(f.Dir, id+".none")
	if b, err := os.ReadFile(img); err == nil {
		return b, nil
	}
	if st, err := os.Stat(none); err == nil && time.Since(st.ModTime()) < NoneTTL {
		return nil, ErrNone
	}
	b, err := f.fetch(ctx, id)
	if err != nil {
		os.MkdirAll(f.Dir, 0o700)
		os.WriteFile(none, []byte(err.Error()), 0o600)
		return nil, ErrNone
	}
	os.MkdirAll(f.Dir, 0o700)
	tmp := img + ".tmp"
	if os.WriteFile(tmp, b, 0o600) == nil {
		os.Rename(tmp, img)
	}
	os.Remove(none)
	return b, nil
}

func (f *Fetcher) get(ctx context.Context, u string, limit int64) ([]byte, string, error) {
	pu, err := url.Parse(u)
	if err != nil {
		return nil, "", err
	}
	if err := checkHost(pu); err != nil {
		return nil, "", err
	}
	req, _ := http.NewRequestWithContext(ctx, "GET", u, nil)
	req.Header.Set("User-Agent", "Paddy (a touch screen for Bambu Lab printers)")
	resp, err := f.client().Do(req)
	if err != nil {
		return nil, "", err
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		return nil, "", fmt.Errorf("mwcover: %s answered %d", pu.Hostname(), resp.StatusCode)
	}
	b, err := io.ReadAll(io.LimitReader(resp.Body, limit+1))
	if err != nil {
		return nil, "", err
	}
	if int64(len(b)) > limit {
		return nil, "", errors.New("mwcover: the answer is too large")
	}
	return b, resp.Header.Get("Content-Type"), nil
}

func (f *Fetcher) fetch(ctx context.Context, id string) ([]byte, error) {
	b, _, err := f.get(ctx, APIBase+id, maxJSON)
	if err != nil {
		return nil, err
	}
	var d struct {
		CoverURL string `json:"coverUrl"`
	}
	if err := json.Unmarshal(b, &d); err != nil || d.CoverURL == "" {
		return nil, errors.New("mwcover: the model has no cover address")
	}
	img, ct, err := f.get(ctx, d.CoverURL, maxImage)
	if err != nil {
		return nil, err
	}
	if !strings.HasPrefix(ct, "image/") {
		return nil, errors.New("mwcover: the cover is not a picture")
	}
	return img, nil
}
