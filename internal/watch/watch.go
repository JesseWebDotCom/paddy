// Package watch is AI Watch: it asks a vision model whether a print still looks right, keeps the answers, and decides when one is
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
	"sort"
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
// A Paddy that runs on another machine needs the hub's own network address instead (see the AI Watch page).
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
	// NoPlateGuard turns off the one automatic pause that needs no typed phrase: a print started with no build plate in the printer. Off (guard active) by default.
	NoPlateGuard bool `json:"noPlateGuard,omitempty"`
	AutoPause    bool `json:"autoPause"` // pause the print when the watch is sure it is failing. Off unless the owner typed ConfirmAutoPause.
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
	At      int64  `json:"at"` // unix seconds
	Job     string `json:"job"`
	Status  string `json:"status"`  // ok, warning, failing
	Problem string `json:"problem"` // spaghetti, detached, blob, layer-shift, no-extrusion, other, none
	// Class says what kind of finding this is: print (the part, the plate or the printer going wrong), safety (smoke or flame), camera (no picture, a frozen
	// or blocked camera, the whole picture blurred, steam or glare over the part), light (too dark to judge) or unclear (the part is in view but one picture
	// cannot be judged). It decides which rule counts the verdict (see Tracker).
	Class      string  `json:"class,omitempty"`
	Confidence float64 `json:"confidence"`
	Reason     string  `json:"reason"`
	Source     string  `json:"source"`          // model, or agent for one an outside program posted
	Stage      string  `json:"stage,omitempty"` // which look: start (before the print), firstlayer, end; empty for the regular looks
	Percent    int     `json:"percent,omitempty"`
	Layer      int     `json:"layer,omitempty"`
	Alerted    bool    `json:"alerted,omitempty"`
	// The evidence: how many agreeing verdicts stood behind this one, how many a confirmed state needs, whether it was confirmed, and how many pictures the
	// model compared (2 for a re-check, which sends the older and the newer picture).
	Votes     int  `json:"votes,omitempty"`
	Need      int  `json:"need,omitempty"`
	Confirmed bool `json:"confirmed,omitempty"`
	Frames    int  `json:"frames,omitempty"`
}

var problems = map[string]bool{"no-image": true, "frozen": true, "lens-blocked": true, "blur": true, "glare": true, "dark": true, "spaghetti": true, "detached": true, "blob": true, "layer-shift": true, "no-extrusion": true, "smoke": true, "flame": true, "toolhead-off": true, "plate-off": true, "plate-missing": true, "knocked-loose": true, "toolhead-hit": true, "first-layer": true, "plate-not-clear": true, "plate-type": true, "other": true, "none": true}

// The classes of a verdict.
const (
	ClassPrint   = "print"
	ClassSafety  = "safety"
	ClassCamera  = "camera"
	ClassLight   = "light"
	ClassUnclear = "unclear"
)

// ClassOf is the class a verdict belongs to: the problem decides (smoke and flame are safety, a camera problem is camera, too dark is light); a
// problem of the print itself is print; the model's own class settles the rest.
func ClassOf(v Verdict) string {
	switch v.Problem {
	case "smoke", "flame":
		return ClassSafety
	case "no-image", "frozen", "lens-blocked", "blur", "glare":
		return ClassCamera
	case "dark":
		return ClassLight
	case "spaghetti", "detached", "blob", "layer-shift", "no-extrusion", "toolhead-off", "plate-off", "plate-missing", "knocked-loose", "toolhead-hit", "first-layer", "plate-not-clear", "plate-type":
		return ClassPrint
	}
	switch v.Class {
	case ClassCamera, ClassLight, ClassUnclear, ClassSafety, ClassPrint:
		return v.Class
	}
	return ClassPrint
}

// inconsistent says a verdict calls something wrong while its own reason says the print looks fine ("mostly intact", "no sign of ..."): such an answer is not
// a finding. The words are what a model says when it is unsure and picked warning to be safe.
var fineWords = []string{"mostly intact", "appears fine", "looks fine", "appears normal", "looks normal", "no sign of", "no signs of", "not detached", "hard to confirm", "hard to tell", "cannot confirm", "can't confirm"}

func inconsistent(v Verdict) bool {
	if v.Status == "ok" || Critical(v.Problem) || ClassOf(v) != ClassPrint {
		return false
	}
	r := strings.ToLower(v.Reason)
	for _, w := range fineWords {
		if strings.Contains(r, w) {
			return true
		}
	}
	return false
}

// PlateMissing says whether a problem is the missing build plate. The nozzle would print onto the bare bed, so it is treated like an emergency: it
// counts as failing, two looks in a few seconds confirm it, and the print is paused (unless the owner turned the plate guard off).
func PlateMissing(problem string) bool { return problem == "plate-missing" }

// Critical is a problem that is confirmed fast (two looks close together) and re-checked after seconds, not minutes.
func Critical(problem string) bool { return Emergency(problem) || PlateMissing(problem) }

// PlateSpan is how close together two plate-missing looks must be to confirm it.
const PlateSpan = 90 // seconds

// Emergency says whether a problem is smoke or flame. Such a verdict is failing, whatever the model called it, and raises an alert at once.
func Emergency(problem string) bool { return problem == "smoke" || problem == "flame" }

// EmergencyLook is how often AI Watch looks after a smoke or flame verdict, and for how long it keeps looking that often.
const (
	EmergencyEvery = 30 * time.Second
	EmergencySpan  = 5 * time.Minute
)

// Normalize makes a verdict safe to store and show: known words only, a plain short reason.
func (v *Verdict) Normalize() error {
	v.Status = strings.ToLower(strings.TrimSpace(v.Status))
	v.Class = strings.ToLower(strings.TrimSpace(v.Class))
	if v.Status == "unclear" { // an old habit of some models: not a status, a class
		v.Status, v.Class = "ok", ClassUnclear
	}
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
	if Critical(v.Problem) && v.Status != "ok" {
		v.Status = "failing" // smoke, flame or a missing plate is never "only a warning"
	}
	if v.Class == ClassUnclear && v.Status != "ok" { // unclear never raises anything
		v.Status, v.Problem = "ok", "none"
	}
	v.Class = ClassOf(*v)
	if v.Status == "ok" && v.Class != ClassUnclear && v.Class != ClassCamera && v.Class != ClassLight {
		v.Class = ClassPrint
	}
	if inconsistent(*v) {
		v.Reason += " (Paddy ignored this look: the AI's own words say the print looks fine.)"
		v.Status, v.Problem, v.Class, v.Confidence = "ok", "none", ClassUnclear, 0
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
Also look for the printer itself going wrong: the nozzle or toolhead hanging loose, dangling or tilted away from where it should be (toolhead-off); the build plate fallen, tilted or out of place (plate-off); no build plate in the printer at all, so the bare heated bed shows (plate-missing: answer failing, because the nozzle will hit the bed; a missing plate looks like a plain dark metal or black bed with no textured sheet and no print on it, usually with a few small magnets or a bare edge visible, while a nozzle is printing or about to print on it); a print that was knocked loose and now sits off its spot or on its side while still printing (knocked-loose); or the toolhead pushing into or having struck the print, with the part knocked or torn (toolhead-hit).
Smoke or flame is an emergency: wisps or a haze of smoke rising from the printer, the nozzle or the part, or any flame or glowing fire, is problem smoke or flame with status failing. Steam, dust and a bright light are not smoke.
The toolhead, the gantry and the nozzle are normally blurred while they move: that is normal and never a problem. Judge only the printed part, the build plate and the filament.
Pick one class for what you see and say why in one sentence: print (the part, the plate or the printer going wrong, as above), safety (smoke or flame), camera (no picture or a black picture, a frozen picture, the lens blocked, the whole picture blurred, steam or glare covering the part), light (too dark to judge the part) or unclear (the part is in view but this one picture cannot be judged, for example it is partly hidden by the moving toolhead). Use unclear, with status ok, instead of warning when you cannot tell: never answer warning just because the picture is imperfect.
Reply with one JSON object and nothing else, in this form:
{"seen":"one short sentence on what is on the plate","status":"ok|warning|failing","class":"print|safety|camera|light|unclear","problem":"spaghetti|detached|blob|layer-shift|no-extrusion|smoke|flame|toolhead-off|plate-off|plate-missing|knocked-loose|toolhead-hit|first-layer|plate-not-clear|plate-type|no-image|frozen|lens-blocked|blur|glare|dark|other|none","confidence":0.0,"reason":"one plain sentence a person can read"}
status ok: the part looks like it is printing normally. warning: something looks off and a person should look soon. failing: the print has clearly gone wrong. problem none goes with status ok. confidence is how sure you are, from 0 to 1.
If the picture is dark, say class light with problem dark; if it is blocked, black, frozen or blurred over the whole picture, say class camera with the matching problem, and say why. Do not call a print failing only because the picture is dark or the nozzle is moving.`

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
	Prev      []byte // the older picture of a re-check (JPEG): the model compares it with Frame, the newer one
	PrevAgo   int    // how many seconds older Prev is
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
		n += " Then look at the build plate itself. If the heated bed is bare and there is no build plate on it, answer failing with problem plate-missing (that is not a plate-type question)."
		if in.BedType != "" {
			n += " The file was sliced for a " + in.BedType + ". If it clearly looks like another kind of plate, answer warning with problem plate-type and a confidence of 0.5 or less. Plates are hard to tell apart on a camera: never claim to be sure."
		} else {
			n += " If it looks like an unusual plate, answer warning with problem plate-type and a confidence of 0.5 or less."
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
	if len(in.Prev) > 0 {
		fmt.Fprintf(&b, " You get two pictures of the camera: the first is %d seconds older than the second. Compare them: say whether the trouble is still there, is growing or is gone, and judge by the newer one.", in.PrevAgo)
	}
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
	ErrAuth    = errors.New("The vision server refused the key. Check the key in AI Watch.")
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
	v.Frames = 1
	if len(in.Prev) > 0 {
		v.Frames = 2
	}
	return v, nil
}

func hostOf(u string) string {
	if p, err := url.Parse(u); err == nil && p.Host != "" {
		return p.Host
	}
	return "that address"
}

func openaiBody(c Config, in Input) ([]byte, error) {
	parts := []any{map[string]any{"type": "text", "text": in.note()}}
	if len(in.Prev) > 0 {
		parts = append(parts, map[string]any{"type": "image_url", "image_url": map[string]any{"url": dataURI(in.Prev)}})
	}
	parts = append(parts, map[string]any{"type": "image_url", "image_url": map[string]any{"url": dataURI(in.Frame)}})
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
	parts := []any{}
	if len(in.Prev) > 0 {
		parts = append(parts, img(in.Prev))
	}
	parts = append(parts, img(in.Frame))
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

// Tracker decides which verdicts raise an alert, and never from one picture alone. A suspicious verdict (warning or failing, any problem) is only
// "unconfirmed" until others agree: a WARNING needs 2 verdicts in a row about the same kind of problem; an ERROR needs 3 agreeing failing verdicts
// within 10 minutes, or 2 failing ones that were both at least 90 percent sure; smoke or flame needs 2 agreeing verdicts within 30 seconds (the fastest
// path, with re-checks every 10 seconds). An ok verdict clears the pending state. A verdict from an outside program counts as one verdict like the rest.
// Each level alerts once per run of trouble: it speaks again only when things get worse or after an ok.
type Tracker struct {
	mu    sync.Mutex
	job   string
	run   []Verdict // the suspicious verdicts in a row about one kind of problem, newest last
	level int       // the highest level alerted since the last ok
	shown int       // the level the latest verdicts confirm right now
	// camera and light findings are never print alerts: CameraLooks and LightLooks count the looks in a row of that class (an unclear look counts toward the
	// camera only after UnclearToCamera in a row), and the matching Finding is set once the count is high enough, until a look of the print itself says otherwise.
	cam, lite, unclear  int
	camFound, liteFound bool
}

// How many looks in a row make a camera or light finding.
const (
	CameraLooks     = 3
	LightLooks      = 3
	UnclearToCamera = 5
)

// Findings says whether AI Watch currently cannot see the part (camera) or the picture is too dark (light), confirmed by several looks in a row.
func (t *Tracker) Findings() (camera, light bool) {
	t.mu.Lock()
	defer t.mu.Unlock()
	return t.camFound, t.liteFound
}

// The numbers behind the rules, in one place.
const (
	WarnVerdicts   = 2
	ErrorVerdicts  = 3
	ErrorSpan      = 10 * 60 // seconds
	ErrorSureVotes = 2
	ErrorSure      = 0.9
	AlertSure      = 0.85 // no alert leaves Paddy unless two agreeing looks were at least this sure
	EmergVotes     = 2
	EmergSpan      = 30 // seconds
	RecheckAfter   = 12 * time.Second
	RecheckEmerg   = 10 * time.Second
	maxRun         = 8
)

// Decision is what a verdict changed.
type Decision struct {
	Alert   bool          // raise the alert now
	Level   int           // the confirmed level after this verdict: 0 none, 1 warning, 2 error
	Pending bool          // suspicious but not confirmed yet: the screens say only "checking again"
	Votes   int           // agreeing verdicts so far
	Need    int           // how many the next level needs
	Recheck time.Duration // when to look again with a fresh picture (0: no need)
}

// Observe takes a verdict and says what it changes.
func (t *Tracker) Observe(v Verdict, threshold string) Decision {
	t.mu.Lock()
	defer t.mu.Unlock()
	if v.Job != t.job {
		t.job, t.run, t.level, t.shown = v.Job, nil, 0, 0
		t.cam, t.lite, t.unclear, t.camFound, t.liteFound = 0, 0, 0, false, false
	}
	switch ClassOf(v) {
	case ClassCamera: // the part cannot be seen: three looks in a row make a finding, never a print alert
		t.lite, t.unclear = 0, 0
		if t.cam++; t.cam >= CameraLooks {
			t.camFound = true
		}
		return Decision{Level: t.shown, Votes: t.cam, Need: CameraLooks}
	case ClassLight:
		t.cam, t.unclear = 0, 0
		if t.lite++; t.lite >= LightLooks {
			t.liteFound = true
		}
		return Decision{Level: t.shown, Votes: t.lite, Need: LightLooks}
	case ClassUnclear: // ignored for alerts; five in a row count as a camera problem
		if t.unclear++; t.unclear >= UnclearToCamera {
			t.camFound = true
		}
		return Decision{Level: t.shown}
	}
	t.cam, t.lite, t.unclear, t.camFound, t.liteFound = 0, 0, 0, false, false // a real look at the print: the camera and the light are fine
	if rank(v.Status) == 0 {
		t.run, t.level, t.shown = nil, 0, 0
		return Decision{}
	}
	if n := len(t.run); n > 0 && t.run[n-1].Problem != v.Problem {
		t.run = nil
	}
	keep := t.run[:0]
	for _, p := range t.run {
		if v.At-p.At <= ErrorSpan {
			keep = append(keep, p)
		}
	}
	t.run = append(keep, v)
	if len(t.run) > maxRun {
		t.run = t.run[len(t.run)-maxRun:]
	}
	n := len(t.run)
	d := Decision{Votes: n, Need: WarnVerdicts}
	lvl := 0
	failing, sure := 0, 0
	for _, p := range t.run {
		if p.Status == "failing" {
			failing++
			if p.Confidence >= ErrorSure {
				sure++
			}
		}
	}
	if Critical(v.Problem) {
		c := 0
		span := int64(EmergSpan)
		if PlateMissing(v.Problem) {
			span = PlateSpan
		}
		for _, p := range t.run {
			if v.At-p.At <= span {
				c++
			}
		}
		d.Votes, d.Need = c, EmergVotes
		if c >= EmergVotes {
			lvl = 2
		}
	} else {
		if failing >= ErrorVerdicts || sure >= ErrorSureVotes {
			lvl = 2
		} else if n >= WarnVerdicts {
			lvl = 1
			if failing > 0 {
				d.Need = ErrorVerdicts
			}
		}
	}
	d.Level = lvl
	t.shown = lvl
	sureVotes := 0
	for _, p := range t.run {
		if p.Confidence >= AlertSure {
			sureVotes++
		}
	}
	// Smoke, flame and a missing plate alert on agreement alone. Everything else needs two looks the model was sure of.
	if lvl > t.level && !(lvl == 1 && threshold == "failing") && (Critical(v.Problem) || sureVotes >= ErrorSureVotes) {
		t.level = lvl
		d.Alert = true
	}
	d.Pending = lvl == 0
	switch {
	case lvl == 0 && n < maxRun:
		d.Recheck = RecheckAfter
		if Critical(v.Problem) {
			d.Recheck = RecheckEmerg
		}
	case lvl == 1 && failing > 0 && n < maxRun:
		d.Recheck = RecheckAfter // the verdicts say failing: look again to settle between warning and error
	case lvl == 2 && Emergency(v.Problem) && n < maxRun:
		d.Recheck = RecheckEmerg
	}
	return d
}

// Confirmed is the level the screens may show: 0 until verdicts agree, then 1 (warning) or 2 (error), until an ok.
func (t *Tracker) Confirmed() int {
	t.mu.Lock()
	defer t.mu.Unlock()
	return t.shown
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

// keepFrames is how many saved look pictures the data folder keeps (the oldest go first).
const keepFrames = 400

// SaveFrame keeps the camera picture behind a look, with its verdict beside it, in <data>/watch-frames. It keeps every look that found something
// (a warning, an error, a camera or light finding) and the looks with a question of their own (before the print, the first layers, the end), so a
// failed print leaves labelled pictures to learn from. Plain good looks in the middle of a print are not kept. It returns the file name, or "".
func (s *Store) SaveFrame(v Verdict, frame []byte) string {
	if len(frame) == 0 || (v.Status == "ok" && v.Stage == "") {
		return ""
	}
	dir := filepath.Join(s.dir, "watch-frames")
	if os.MkdirAll(dir, 0o700) != nil {
		return ""
	}
	job := strings.Map(func(r rune) rune {
		if r >= 'a' && r <= 'z' || r >= 'A' && r <= 'Z' || r >= '0' && r <= '9' {
			return r
		}
		return '-'
	}, v.Job)
	if len(job) > 40 {
		job = job[:40]
	}
	name := fmt.Sprintf("%s_%s-%s_%s", time.Unix(v.At, 0).Format("20060102-150405"), v.Status, v.Problem, job)
	if v.Stage != "" {
		name += "_" + v.Stage
	}
	meta, _ := json.Marshal(v)
	if os.WriteFile(filepath.Join(dir, name+".jpg"), frame, 0o600) != nil {
		return ""
	}
	os.WriteFile(filepath.Join(dir, name+".json"), meta, 0o600)
	if ents, err := os.ReadDir(dir); err == nil {
		var jpgs []string
		for _, e := range ents {
			if strings.HasSuffix(e.Name(), ".jpg") {
				jpgs = append(jpgs, e.Name())
			}
		}
		sort.Strings(jpgs) // the name starts with the time, so oldest first
		for len(jpgs) > keepFrames {
			base := strings.TrimSuffix(jpgs[0], ".jpg")
			os.Remove(filepath.Join(dir, base+".jpg"))
			os.Remove(filepath.Join(dir, base+".json"))
			jpgs = jpgs[1:]
		}
	}
	return name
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
