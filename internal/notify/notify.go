// Package notify sends alerts to an ntfy topic or a webhook. It is off unless
// the owner sets a URL. A public ntfy server sees the message, so a private
// home should run its own.
package notify

import (
	"bytes"
	"encoding/json"
	"errors"
	"log"
	"net/http"
	"net/url"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/netguard"
	"github.com/JesseWebDotCom/paddy/internal/webpush"
)

// Target is one place to send an alert. Own is set for the addresses the owner put on the command line (-ntfy, -webhook): those
// are trusted and may be on this machine. Every other target was typed in by a person on a screen and may not be.
type Target struct {
	Type, URL string
	Own       bool
}

type Notifier struct {
	NtfyURL, WebhookURL string
	BarkDefault         string // the address given at start (PADDY_BARK_URL); Settings can replace it
	BarkURL, BarkLink   string // BarkURL: the address of a bark-router /notify (see docs/notifications.md in the homelab); BarkLink: where a tap lands (this server's web address)
	Printer             string
	OfflineAfter        time.Duration                // how long offline before alerting
	Client              *http.Client                 // for the owner's own addresses
	Guarded             *http.Client                 // for addresses people typed in: refuses this machine, link-local and multicast addresses
	AllowLocal          bool                         // tests only: lets people's targets reach this machine
	Extra               func(t events.Type) []Target // people's own alert methods, asked at send time
	Push                *webpush.Sender              // sends "push" targets (a Target.URL is the subscription JSON); nil: push targets are skipped
	OnPushGone          func(target string)          // called with the Target.URL when the push service says the phone is gone

	mu      sync.Mutex
	offline *time.Timer
}

func New(ntfy, webhook, printer string) *Notifier {
	return &Notifier{NtfyURL: ntfy, WebhookURL: webhook, Printer: printer, OfflineAfter: 2 * time.Minute,
		Client: &http.Client{Timeout: 8 * time.Second}, Guarded: netguard.Client(netguard.Local, 8*time.Second)}
}

func (n *Notifier) clientFor(t Target) *http.Client {
	if t.Own || n.AllowLocal {
		return n.Client
	}
	return n.Guarded
}

// Enabled says whether anything will be sent.
func (n *Notifier) Enabled() bool {
	return n.NtfyURL != "" || n.WebhookURL != "" || n.BarkURL != "" || n.Extra != nil
}

// SetBark changes the shared Bark address while running; empty goes back to the address given at start (BarkDefault).
func (n *Notifier) SetBark(u string) {
	if u == "" {
		u = n.BarkDefault
	}
	n.BarkURL = u
}

// SharedTargets are the shared destinations, in the same form the alerts use.
func (n *Notifier) SharedTargets() []Target {
	var t []Target
	if n.NtfyURL != "" {
		t = append(t, Target{"ntfy", n.NtfyURL, true})
	}
	if n.WebhookURL != "" {
		t = append(t, Target{"webhook", n.WebhookURL, true})
	}
	if n.BarkURL != "" {
		t = append(t, Target{"bark", n.BarkURL, true})
	}
	return t
}

// Destination names the shared destinations for a screen: "Bark", "ntfy and Bark", "a web address". Empty when nothing is shared.
func (n *Notifier) Destination() string {
	var d []string
	if n.BarkURL != "" {
		d = append(d, "Bark")
	}
	if n.NtfyURL != "" {
		d = append(d, "ntfy")
	}
	if n.WebhookURL != "" {
		d = append(d, "a web address")
	}
	return strings.Join(d, " and ")
}

// Shared says whether the owner set one destination that gets every alert (ntfy topic, web address or Bark). Then nobody is asked about alerts per print.
func (n *Notifier) Shared() bool { return n.NtfyURL != "" || n.WebhookURL != "" || n.BarkURL != "" }

type msg struct{ text, tags, priority string }

func describe(e events.Event) (msg, bool) {
	job := e.Job
	if job == "" {
		job = "Your print"
	}
	switch e.Type {
	case events.Done:
		return msg{job + " is finished.", "white_check_mark", "default"}, true
	case events.Failed:
		return msg{job + " failed.", "x", "high"}, true
	case events.Runout:
		return msg{"Filament ran out. " + job + " is paused.", "warning", "high"}, true
	case events.LowFil:
		return msg{"Filament is running low.", "warning", "default"}, true
	case events.Offline:
		return msg{"The printer is offline.", "electric_plug", "default"}, true
	case events.FirstLayer:
		return msg{"The first layer of " + job + " is done. A good moment to check it.", "eyes", "low"}, true
	case events.Nearly:
		return msg{job + " is almost done.", "hourglass", "low"}, true
	case events.Watch:
		return msg{"AI Watch: " + job + ". " + e.Detail, "warning", "high"}, true
	case events.Safety:
		if e.Level == "error" {
			return msg{e.Detail, "rotating_light", "urgent"}, true
		}
		return msg{e.Detail, "warning", "high"}, true
	case events.Cooled:
		return msg{"The plate is cool. You can take " + job + " off.", "snowflake", "default"}, true
	}
	return msg{}, false
}

// Handle sends an alert for events worth interrupting someone for.
// Offline is held back until it lasts, so a short Wi-Fi blip stays quiet.
func (n *Notifier) Handle(e events.Event) {
	if !n.Enabled() {
		return
	}
	n.mu.Lock()
	if e.Type == events.Online && n.offline != nil {
		n.offline.Stop()
		n.offline = nil
	}
	if e.Type == events.Offline {
		if n.offline != nil {
			n.offline.Stop()
		}
		t := n.targets(e.Type)
		n.offline = time.AfterFunc(n.OfflineAfter, func() { n.send(e, t) })
		n.mu.Unlock()
		return
	}
	n.mu.Unlock()
	t := n.targets(e.Type) // chosen now, so a print that just ended still reaches who asked
	go n.send(e, t)
}

func (n *Notifier) targets(typ events.Type) []Target {
	var t []Target
	if n.NtfyURL != "" {
		t = append(t, Target{"ntfy", n.NtfyURL, true})
	}
	if n.WebhookURL != "" {
		t = append(t, Target{"webhook", n.WebhookURL, true})
	}
	if n.BarkURL != "" {
		t = append(t, Target{"bark", n.BarkURL, true})
	}
	if n.Extra != nil {
		t = append(t, n.Extra(typ)...)
	}
	return t
}

func (n *Notifier) send(e events.Event, targets []Target) {
	m, ok := describe(e)
	if !ok {
		return
	}
	for _, t := range targets {
		switch t.Type {
		case "ntfy":
			req, _ := http.NewRequest("POST", t.URL, strings.NewReader(m.text))
			req.Header.Set("Title", "Paddy: "+n.Printer)
			req.Header.Set("Tags", m.tags)
			req.Header.Set("Priority", m.priority)
			n.do(n.clientFor(t), req)
		case "webhook":
			b, _ := json.Marshal(map[string]any{"event": string(e.Type), "printer": n.Printer, "job": e.Job, "message": m.text, "time": e.At.UTC().Format(time.RFC3339)})
			req, _ := http.NewRequest("POST", t.URL, bytes.NewReader(b))
			req.Header.Set("Content-Type", "application/json")
			n.do(n.clientFor(t), req)
		case "bark":
			if b, ok := n.barkBody(e, m); ok {
				req, _ := http.NewRequest("POST", t.URL, bytes.NewReader(b))
				req.Header.Set("Content-Type", "application/json")
				n.do(n.clientFor(t), req)
			}
		case "push":
			if err := n.push(t.URL, m.text, time.Hour); err != nil {
				log.Printf("Alert not sent: %v", err)
			}
		}
	}
}

// barkBody is the push for the homelab's bark-router. House rules: success is silence (a finished print, a cooled plate and the milestones send nothing),
// a short title with one leading emoji, one stable id so a new alert edits the old one, and a level that matches how urgent it is.
func (n *Notifier) barkBody(e events.Event, m msg) ([]byte, bool) {
	level, emoji, what := "timeSensitive", "🖨️", ""
	switch e.Type {
	case events.Failed:
		what = "print failed"
	case events.Runout:
		what = "out of filament"
	case events.Watch:
		what = "needs a look"
		if strings.HasPrefix(e.Detail, "Paused") {
			what = "paused"
		}
	case events.Safety:
		what = "safety alert"
		if e.Level == "error" {
			level = "critical"
		}
	case events.Offline:
		what, level = "offline", "active"
	default:
		return nil, false
	}
	body := m.text
	if e.Type == events.Watch && e.Detail != "" {
		body = e.Detail
		if e.Job != "" {
			body = e.Job + ". " + body
		}
	}
	p := map[string]any{"title": emoji + " Paddy — " + what, "body": body, "level": level, "group": "home", "id": "paddy-print"}
	if n.BarkLink != "" {
		p["url"] = n.BarkLink
	}
	b, _ := json.Marshal(p)
	return b, true
}

// push sends one browser push alert. A subscription the push service has
// dropped (404 or 410) is reported through OnPushGone so it can be forgotten.
func (n *Notifier) push(target, text string, ttl time.Duration) error {
	if n.Push == nil {
		return errors.New("browser push is not set up on this server")
	}
	sub, err := webpush.ParseSubscription(target)
	if err != nil {
		return err
	}
	payload, _ := json.Marshal(map[string]string{"title": "Paddy: " + n.Printer, "body": text})
	err = n.Push.Send(sub, payload, ttl)
	if errors.Is(err, webpush.ErrGone) && n.OnPushGone != nil {
		n.OnPushGone(target)
	}
	return err
}

func (n *Notifier) do(c *http.Client, req *http.Request) {
	resp, err := c.Do(req)
	if err != nil {
		log.Printf("Alert not sent: %v", bare(err))
		return
	}
	resp.Body.Close()
	if resp.StatusCode >= 300 {
		log.Printf("Alert not accepted: %s", resp.Status)
	}
}

// Test sends a sample alert to the given targets and says what went wrong.
func (n *Notifier) Test(targets []Target) error {
	if len(targets) == 0 {
		return errors.New("This person has no alert method yet.")
	}
	var first error
	for _, t := range targets {
		var req *http.Request
		switch t.Type {
		case "push":
			err := n.push(t.URL, "This is a test from Paddy. Alerts are working.", 5*time.Minute)
			if err != nil && first == nil {
				log.Printf("Test alert to a phone failed: %v", err)
				first = errors.New("Could not reach the phone. Turn alerts off and on again on that phone.")
			}
			continue
		case "bark":
			b, _ := json.Marshal(map[string]any{"title": "🖨️ Paddy — test", "body": "This is a test from Paddy. Alerts are working.", "level": "passive", "group": "home", "id": "paddy-test"})
			req, _ = http.NewRequest("POST", t.URL, bytes.NewReader(b))
			req.Header.Set("Content-Type", "application/json")
		case "ntfy":
			req, _ = http.NewRequest("POST", t.URL, strings.NewReader("This is a test from Paddy. Alerts are working."))
			req.Header.Set("Title", "Paddy: "+n.Printer)
			req.Header.Set("Tags", "bell")
		default:
			b, _ := json.Marshal(map[string]any{"event": "test", "printer": n.Printer, "message": "This is a test from Paddy. Alerts are working.", "time": time.Now().UTC().Format(time.RFC3339)})
			req, _ = http.NewRequest("POST", t.URL, bytes.NewReader(b))
			req.Header.Set("Content-Type", "application/json")
		}
		resp, err := n.clientFor(t).Do(req)
		if err == nil {
			resp.Body.Close()
			if resp.StatusCode >= 300 {
				err = errors.New("not accepted")
			}
		}
		if err != nil && first == nil {
			// A fixed sentence on purpose: the real reason ("dial tcp 10.0.0.7:22: refused") would let a screen map the network.
			log.Printf("Test alert to a %s address failed: %v", t.Type, bare(err))
			first = errors.New("Could not send to that address. Check that it is right and that the service is running.")
		}
	}
	return first
}

// bare drops the address from an HTTP client error. A webhook address or ntfy topic is a secret; it must not reach the log.
func bare(err error) error {
	var ue *url.Error
	if errors.As(err, &ue) {
		return ue.Err
	}
	return err
}
