// Package watch is Print watch: it asks a vision model whether a print still looks right, keeps the answers, and decides when one is
// worth an alert. The model is whatever the owner points it at (MaiPai Home, any OpenAI-compatible server, or Anthropic). Frames go only
// to that address.
package watch

import (
	"bytes"
	"context"
	"crypto/rand"
	"crypto/subtle"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"time"
)

// Providers.
const (
	MaiPai    = "maipai"
	OpenAI    = "openai"
	Anthropic = "anthropic"
)

// The MaiPai Home preset: the Stack on the hub's own machine answers OpenAI-style requests on this address, and its vision role reads pictures.
// A Paddy that runs on another machine needs the hub's own network address instead (see the Print watch page).
const (
	MaiPaiURL   = "http://127.0.0.1:8770"
	MaiPaiModel = "vision"
)

// ConfirmAutoPause is the text the owner types to turn automatic pausing on.
const ConfirmAutoPause = "pause my prints"

type Config struct {
	On        bool   `json:"on"`
	Provider  string `json:"provider"`  // maipai, openai or anthropic
	URL       string `json:"url"`       // the server's base address
	Model     string `json:"model"`     // the model name the server knows
	Minutes   int    `json:"minutes"`   // how often to look while a print runs (1 to 60)
	Threshold string `json:"threshold"` // warning: alert on a warning or worse; failing: only on failing
	AutoPause bool   `json:"autoPause"` // pause the print when the watch is sure it is failing. Off unless the owner typed ConfirmAutoPause.
}

// Default is the first-run setting: off, pointing at MaiPai Home.
func Default() Config {
	return Config{Provider: MaiPai, URL: MaiPaiURL, Model: MaiPaiModel, Minutes: 3, Threshold: "warning"}
}

// Clean checks a config and fills what it can. A bad address or number is an error the owner can read.
func (c Config) Clean() (Config, error) {
	c.URL = strings.TrimRight(strings.TrimSpace(c.URL), "/")
	c.Model = strings.TrimSpace(c.Model)
	switch c.Provider {
	case MaiPai, OpenAI, Anthropic:
	default:
		return c, errors.New("Pick MaiPai Home, an OpenAI-compatible server or Anthropic.")
	}
	if c.Provider == Anthropic && c.URL == "" {
		c.URL = "https://api.anthropic.com"
	}
	u, err := url.Parse(c.URL)
	if err != nil || (u.Scheme != "http" && u.Scheme != "https") || u.Host == "" || u.User != nil {
		return c, errors.New("The server address must start with http:// or https:// and be a normal web address.")
	}
	if c.Model == "" || len(c.Model) > 120 {
		return c, errors.New("Type the name of the model to ask.")
	}
	if c.Minutes < 1 || c.Minutes > 60 {
		return c, errors.New("Look every 1 to 60 minutes.")
	}
	if c.Threshold != "warning" && c.Threshold != "failing" {
		c.Threshold = "warning"
	}
	return c, nil
}

// Verdict is one answer about the print.
type Verdict struct {
	At         int64   `json:"at"` // unix seconds
	Job        string  `json:"job"`
	Status     string  `json:"status"`  // ok, warning, failing
	Problem    string  `json:"problem"` // spaghetti, detached, blob, layer-shift, no-extrusion, other, none
	Confidence float64 `json:"confidence"`
	Reason     string  `json:"reason"`
	Source     string  `json:"source"`          // model, or agent for one an outside program posted
	Stage      string  `json:"stage,omitempty"` // which look: start (before the print), firstlayer, end; empty for the regular looks
	Percent    int     `json:"percent,omitempty"`
	Layer      int     `json:"layer,omitempty"`
	Alerted    bool    `json:"alerted,omitempty"`
}

var problems = map[string]bool{"spaghetti": true, "detached": true, "blob": true, "layer-shift": true, "no-extrusion": true, "smoke": true, "flame": true, "toolhead-off": true, "plate-off": true, "knocked-loose": true, "toolhead-hit": true, "first-layer": true, "plate-not-clear": true, "plate-type": true, "other": true, "none": true}

// Emergency says whether a problem is smoke or flame. Such a verdict is failing, whatever the model called it, and raises an alert at once.
func Emergency(problem string) bool { return problem == "smoke" || problem == "flame" }

// EmergencyLook is how often Print watch looks after a smoke or flame verdict, and for how long it keeps looking that often.
const (
	EmergencyEvery = 30 * time.Second
	EmergencySpan  = 5 * time.Minute
)

// Normalize makes a verdict safe to store and show: known words only, a plain short reason.
func (v *Verdict) Normalize() error {
	v.Status = strings.ToLower(strings.TrimSpace(v.Status))
	if v.Status != "ok" && v.Status != "warning" && v.Status != "failing" {
		return errors.New("status must be ok, warning or failing")
	}
	v.Problem = strings.ToLower(strings.TrimSpace(v.Problem))
	if !problems[v.Problem] {
		v.Problem = "other"
	}
	if v.Status == "ok" {
		v.Problem = "none"
	}
	if v.Problem == "plate-type" {
		// The camera cannot tell plate types apart with any certainty: never more than a low-confidence warning.
		if v.Status == "failing" {
			v.Status = "warning"
		}
		if v.Confidence > 0.5 {
			v.Confidence = 0.5
		}
	}
	if Emergency(v.Problem) && v.Status != "ok" {
		v.Status = "failing" // smoke or flame is never "only a warning"
	}
	if v.Confidence < 0 || v.Confidence != v.Confidence {
		v.Confidence = 0
	}
	if v.Confidence > 1 {
		v.Confidence = 1
	}
	v.Reason = strings.Join(strings.Fields(v.Reason), " ")
	if r := []rune(v.Reason); len(r) > 240 {
		v.Reason = string(r[:240])
	}
	return nil
}

// ---- the question ----

// Prompt is the fixed instruction every model gets.
const Prompt = `You watch a 3D print on a Bambu Lab printer through its camera, which looks down into the printer at the build plate. Look at the picture and say whether the print looks right.
A good print is a solid part standing on the plate: smooth walls, layers lined up, the nozzle above it. A failed print looks like loose, tangled strands of filament piled on the plate (spaghetti), a part lying on its side or off the plate (detached), a lump of filament stuck to the nozzle (blob), layers that slid sideways (layer-shift), or a nozzle laying down nothing over a part that stops growing (no-extrusion). A picture that is mostly strands or a heap of thin lines instead of a solid part is spaghetti, even when it is blurry.
Also look for the printer itself going wrong: the nozzle or toolhead hanging loose, dangling or tilted away from where it should be (toolhead-off); the build plate fallen, tilted or out of place (plate-off); a print that was knocked loose and now sits off its spot or on its side while still printing (knocked-loose); or the toolhead pushing into or having struck the print, with the part knocked or torn (toolhead-hit).
Smoke or flame is an emergency: wisps or a haze of smoke rising from the printer, the nozzle or the part, or any flame or glowing fire, is problem smoke or flame with status failing. Steam, dust and a bright light are not smoke.
Reply with one JSON object and nothing else, in this form:
{"seen":"one short sentence on what is on the plate","status":"ok|warning|failing","problem":"spaghetti|detached|blob|layer-shift|no-extrusion|smoke|flame|toolhead-off|plate-off|knocked-loose|toolhead-hit|first-layer|plate-not-clear|plate-type|other|none","confidence":0.0,"reason":"one plain sentence a person can read"}
status ok: the part looks like it is printing normally. warning: something looks off and a person should look soon. failing: the print has clearly gone wrong. problem none goes with status ok. confidence is how sure you are, from 0 to 1.
If the picture is dark or blocked so you cannot see the plate at all, say warning with problem other and say why. Do not call a print failing only because the picture is dark or the nozzle is moving.`

// Input is what is sent with the question.
type Input struct {
	Frame     []byte   // the camera picture (JPEG)
	Plate     []byte   // the picture of the finished plate, when there is one (PNG or JPEG)
	Job       string   // the job's name
	Filaments []string // such as "PLA #E24B4B"
	Layer     int
	Layers    int
	Percent   int
	Final     bool   // the print has ended: judge how it came out
	Stage     string // start, firstlayer or end: a look with its own question (see Stage* below)
	BedType   string // the build plate the file was sliced for, such as "Textured PEI Plate"
}

// The looks with a question of their own. A regular look has no stage.
const (
	StageStart      = "start"      // before the print: is the plate clear, and is the expected plate in?
	StageFirstLayer = "firstlayer" // layers 1 to 3: adhesion, gaps, blobs
	StageEnd        = "end"        // the print ended: is the part ready to take off?
)

func stageNote(in Input) string {
	switch in.Stage {
	case StageStart:
		n := " The print has not started yet. If any object, part or debris is already on the build plate, answer warning with problem plate-not-clear."
		n += " Then look at the build plate itself."
		if in.BedType != "" {
			n += " The file was sliced for a " + in.BedType + ". If you cannot see a build plate in the printer, or it clearly looks like another kind of plate, answer warning with problem plate-type and a confidence of 0.5 or less. Plates are hard to tell apart on a camera: never claim to be sure."
		} else {
			n += " If you cannot see a build plate in the printer, answer warning with problem plate-type and a confidence of 0.5 or less."
		}
		return n
	case StageFirstLayer:
		return " The first layers are printing. Look at how well the filament sticks to the plate, gaps between the lines, and blobs. Answer warning with problem first-layer for any of them."
	case StageEnd:
		return " Also say in the reason whether the finished part looks ready to take off the plate."
	}
	return ""
}

func (in Input) note() string {
	var b strings.Builder
	fmt.Fprintf(&b, "Print: %s.", orElse(in.Job, "unnamed"))
	if in.Final {
		b.WriteString(" The print has just ended: judge how it came out.")
	} else {
		fmt.Fprintf(&b, " Progress %d%%", in.Percent)
		if in.Layers > 0 {
			fmt.Fprintf(&b, ", layer %d of %d", in.Layer, in.Layers)
		}
		b.WriteString(".")
	}
	if len(in.Filaments) > 0 {
		b.WriteString(" Filament: " + strings.Join(in.Filaments, ", ") + ".")
	}
	b.WriteString(stageNote(in))
	if len(in.Plate) > 0 {
		b.WriteString(" The first picture is the camera now. The second picture is what the finished plate should look like.")
	}
	return b.String()
}

func orElse(a, b string) string {
	if strings.TrimSpace(a) == "" {
		return b
	}
	return a
}

// Errors the screens can show as they are.
var (
	ErrAuth    = errors.New("The vision server refused the key. Check the key in Print watch.")
	ErrTimeout = errors.New("The vision server did not answer in time.")
	ErrForm    = errors.New("The model did not answer in the form Paddy asked for.")
)

// Timeout is how long one question may take. A test shortens it.
var Timeout = 120 * time.Second

func mime(b []byte) string {
	if len(b) > 3 && b[0] == 0x89 && b[1] == 'P' {
		return "image/png"
	}
	return "image/jpeg"
}

func dataURI(b []byte) string {
	return "data:" + mime(b) + ";base64," + base64.StdEncoding.EncodeToString(b)
}

// Endpoint is the address a request goes to.
func (c Config) Endpoint() string {
	u := strings.TrimRight(c.URL, "/")
	if c.Provider == Anthropic {
		if strings.HasSuffix(u, "/v1/messages") {
			return u
		}
		return strings.TrimSuffix(u, "/v1") + "/v1/messages"
	}
	switch {
	case strings.HasSuffix(u, "/chat/completions"):
		return u
	case strings.HasSuffix(u, "/v1"):
		return u + "/chat/completions"
	}
	return u + "/v1/chat/completions"
}

// Ask sends one question and returns the verdict. The key is sent as a header and is never part of an error.
func Ask(ctx context.Context, hc *http.Client, c Config, key string, in Input) (Verdict, error) {
	if len(in.Frame) == 0 {
		return Verdict{}, errors.New("There is no camera picture to look at.")
	}
	var body []byte
	var err error
	if c.Provider == Anthropic {
		body, err = anthropicBody(c, in)
	} else {
		body, err = openaiBody(c, in)
	}
	if err != nil {
		return Verdict{}, err
	}
	ctx, cancel := context.WithTimeout(ctx, Timeout)
	defer cancel()
	req, err := http.NewRequestWithContext(ctx, "POST", c.Endpoint(), bytes.NewReader(body))
	if err != nil {
		return Verdict{}, errors.New("The server address is not usable.")
	}
	req.Header.Set("Content-Type", "application/json")
	if c.Provider == Anthropic {
		req.Header.Set("anthropic-version", "2023-06-01")
		if key != "" {
			req.Header.Set("x-api-key", key)
		}
	} else if key != "" {
		req.Header.Set("Authorization", "Bearer "+key)
	}
	if hc == nil {
		hc = &http.Client{}
	}
	resp, err := hc.Do(req)
	if err != nil {
		if errors.Is(ctx.Err(), context.DeadlineExceeded) || strings.Contains(err.Error(), "deadline exceeded") || strings.Contains(err.Error(), "Client.Timeout") {
			return Verdict{}, ErrTimeout
		}
		return Verdict{}, errors.New("Could not reach the vision server at " + hostOf(c.URL) + ".")
	}
	defer resp.Body.Close()
	raw, err := io.ReadAll(io.LimitReader(resp.Body, 1<<20))
	if err != nil {
		if errors.Is(ctx.Err(), context.DeadlineExceeded) {
			return Verdict{}, ErrTimeout
		}
		return Verdict{}, errors.New("The vision server's answer was cut off.")
	}
	switch {
	case resp.StatusCode == 401 || resp.StatusCode == 403:
		return Verdict{}, ErrAuth
	case resp.StatusCode == 404:
		return Verdict{}, errors.New("The vision server does not know that address or model (404). Check the address and the model name.")
	case resp.StatusCode >= 300:
		return Verdict{}, fmt.Errorf("The vision server answered %d.", resp.StatusCode)
	}
	text, err := answerText(c.Provider, raw)
	if err != nil {
		return Verdict{}, err
	}
	v, err := ParseVerdict(text)
	if err != nil {
		return Verdict{}, err
	}
	v.At, v.Job, v.Source = time.Now().Unix(), in.Job, "model"
	v.Percent, v.Layer = in.Percent, in.Layer
	return v, nil
}

func hostOf(u string) string {
	if p, err := url.Parse(u); err == nil && p.Host != "" {
		return p.Host
	}
	return "that address"
}

func openaiBody(c Config, in Input) ([]byte, error) {
	parts := []any{
		map[string]any{"type": "text", "text": in.note()},
		map[string]any{"type": "image_url", "image_url": map[string]any{"url": dataURI(in.Frame)}},
	}
	if len(in.Plate) > 0 {
		parts = append(parts, map[string]any{"type": "image_url", "image_url": map[string]any{"url": dataURI(in.Plate)}})
	}
	return json.Marshal(map[string]any{
		"model": c.Model, "temperature": 0, "max_tokens": 300, "stream": false,
		"messages": []any{
			map[string]any{"role": "system", "content": Prompt},
			map[string]any{"role": "user", "content": parts},
		},
	})
}

func anthropicBody(c Config, in Input) ([]byte, error) {
	img := func(b []byte) any {
		return map[string]any{"type": "image", "source": map[string]any{"type": "base64", "media_type": mime(b), "data": base64.StdEncoding.EncodeToString(b)}}
	}
	parts := []any{img(in.Frame)}
	if len(in.Plate) > 0 {
		parts = append(parts, img(in.Plate))
	}
	parts = append(parts, map[string]any{"type": "text", "text": in.note()})
	return json.Marshal(map[string]any{
		"model": c.Model, "max_tokens": 300, "system": Prompt,
		"messages": []any{map[string]any{"role": "user", "content": parts}},
	})
}

func answerText(provider string, raw []byte) (string, error) {
	if provider == Anthropic {
		var r struct {
			Content []struct{ Type, Text string } `json:"content"`
		}
		if json.Unmarshal(raw, &r) != nil || len(r.Content) == 0 {
			return "", ErrForm
		}
		var sb strings.Builder
		for _, p := range r.Content {
			if p.Type == "text" {
				sb.WriteString(p.Text)
			}
		}
		return sb.String(), nil
	}
	var r struct {
		Choices []struct {
			Message struct {
				Content json.RawMessage `json:"content"`
			} `json:"message"`
		} `json:"choices"`
	}
	if json.Unmarshal(raw, &r) != nil || len(r.Choices) == 0 {
		return "", ErrForm
	}
	c := r.Choices[0].Message.Content
	var s string
	if json.Unmarshal(c, &s) == nil {
		return s, nil
	}
	var parts []struct{ Type, Text string } // some servers answer a list of parts
	if json.Unmarshal(c, &parts) == nil {
		var sb strings.Builder
		for _, p := range parts {
			sb.WriteString(p.Text)
		}
		return sb.String(), nil
	}
	return "", ErrForm
}

// ParseVerdict reads the model's text: one JSON object, perhaps inside a code fence or after a reasoning block.
func ParseVerdict(text string) (Verdict, error) {
	if i := strings.Index(text, "</think>"); i >= 0 {
		text = text[i+len("</think>"):]
	}
	i, j := strings.Index(text, "{"), strings.LastIndex(text, "}")
	if i < 0 || j <= i {
		return Verdict{}, ErrForm
	}
	var v Verdict
	if err := json.Unmarshal([]byte(text[i:j+1]), &v); err != nil {
		return Verdict{}, ErrForm
	}
	if err := v.Normalize(); err != nil {
		return Verdict{}, ErrForm
	}
	return v, nil
}

// ---- what to alert on ----

func rank(s string) int {
	switch s {
	case "warning":
		return 1
	case "failing":
		return 2
	}
	return 0
}

// Tracker decides which verdicts raise an alert. A failing verdict needs two in a row, so one odd frame stays quiet; a warning alerts at
// once when the threshold is warning. Each level alerts once per run of trouble: it speaks again only when things get worse or after an ok.
// A verdict from an outside agent has done its own thinking, so a failing one alerts at once. So does smoke or flame: nobody waits for a second look.
type Tracker struct {
	mu    sync.Mutex
	job   string
	prev  string
	level int // the highest level alerted since the last ok
}

// Observe takes a verdict and says whether it raises an alert.
func (t *Tracker) Observe(v Verdict, threshold string) bool {
	t.mu.Lock()
	defer t.mu.Unlock()
	if v.Job != t.job {
		t.job, t.prev, t.level = v.Job, "", 0
	}
	prev := t.prev
	t.prev = v.Status
	r := rank(v.Status)
	if r == 0 {
		t.level = 0
		return false
	}
	if r <= t.level {
		return false
	}
	if r == 2 {
		if prev != "failing" && v.Source != "agent" && !Emergency(v.Problem) {
			return false
		}
	} else if threshold == "failing" {
		return false
	}
	t.level = r
	return true
}

// ---- storage ----

const keepVerdicts = 50

// Store keeps the setting, the key, the outside-program token and the last verdicts in the data folder. The key and token files are
// readable by the owner only, and neither is ever returned by an API or written to a log.
type Store struct {
	dir  string
	mu   sync.Mutex
	cfg  Config
	hist []Verdict
}

func Open(dir string) (*Store, error) {
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return nil, err
	}
	s := &Store{dir: dir, cfg: Default()}
	if b, err := os.ReadFile(filepath.Join(dir, "watch.json")); err == nil {
		json.Unmarshal(b, &s.cfg)
		if c, err := s.cfg.Clean(); err == nil {
			s.cfg = c
		} else {
			s.cfg = Default()
		}
	}
	if b, err := os.ReadFile(filepath.Join(dir, "watch-history.json")); err == nil {
		json.Unmarshal(b, &s.hist)
	}
	return s, nil
}

func (s *Store) Config() Config { s.mu.Lock(); defer s.mu.Unlock(); return s.cfg }

// SetConfig saves a cleaned config.
func (s *Store) SetConfig(c Config) error {
	c, err := c.Clean()
	if err != nil {
		return err
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	s.cfg = c
	b, _ := json.Marshal(c)
	return os.WriteFile(filepath.Join(s.dir, "watch.json"), b, 0o600)
}

func (s *Store) secret(name string) string {
	b, err := os.ReadFile(filepath.Join(s.dir, name))
	if err != nil {
		return ""
	}
	return strings.TrimSpace(string(b))
}

// Key is the vision server's key ("" when none is set).
func (s *Store) Key() string { return s.secret("watch-key") }

// SetKey saves the key; an empty one removes it.
func (s *Store) SetKey(k string) error {
	k = strings.TrimSpace(k)
	p := filepath.Join(s.dir, "watch-key")
	if k == "" {
		if err := os.Remove(p); err != nil && !os.IsNotExist(err) {
			return err
		}
		return nil
	}
	if len(k) > 512 || strings.ContainsAny(k, "\r\n") {
		return errors.New("That key does not look right.")
	}
	return os.WriteFile(p, []byte(k), 0o600)
}

// Token is what an outside program (an MCP client) sends as its bearer token. It is made on first use.
func (s *Store) Token() string {
	if t := s.secret("mcp-token"); t != "" {
		return t
	}
	return s.RotateToken()
}

// RotateToken makes a new token and forgets the old one.
func (s *Store) RotateToken() string {
	b := make([]byte, 24)
	rand.Read(b)
	t := "pdy_" + hex.EncodeToString(b)
	os.WriteFile(filepath.Join(s.dir, "mcp-token"), []byte(t), 0o600)
	return t
}

// TokenOK compares a bearer token in constant time.
func (s *Store) TokenOK(got string) bool {
	want := s.Token()
	return got != "" && subtle.ConstantTimeCompare([]byte(got), []byte(want)) == 1
}

// Add stores a verdict (newest last, the last 50 kept).
func (s *Store) Add(v Verdict) {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.hist = append(s.hist, v)
	if len(s.hist) > keepVerdicts {
		s.hist = s.hist[len(s.hist)-keepVerdicts:]
	}
	b, _ := json.Marshal(s.hist)
	os.WriteFile(filepath.Join(s.dir, "watch-history.json"), b, 0o600)
}

// History is the stored verdicts, oldest first.
func (s *Store) History() []Verdict {
	s.mu.Lock()
	defer s.mu.Unlock()
	return append([]Verdict{}, s.hist...)
}

// Last is the newest verdict, if any.
func (s *Store) Last() (Verdict, bool) {
	s.mu.Lock()
	defer s.mu.Unlock()
	if len(s.hist) == 0 {
		return Verdict{}, false
	}
	return s.hist[len(s.hist)-1], true
}

// TokenFrom reads the outside-program token from a data folder without making one ("" when there is none yet).
func TokenFrom(dir string) string {
	b, err := os.ReadFile(filepath.Join(dir, "mcp-token"))
	if err != nil {
		return ""
	}
	return strings.TrimSpace(string(b))
}
