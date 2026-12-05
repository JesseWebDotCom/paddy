// Package notify sends alerts to an ntfy topic or a webhook. It is off unless
// the owner sets a URL. A public ntfy server sees the message, so a private
// home should run its own.
package notify

import (
	"bytes"
	"encoding/json"
	"log"
	"net/http"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/events"
)

type Notifier struct {
	NtfyURL, WebhookURL string
	Printer             string
	OfflineAfter        time.Duration // how long offline before alerting
	Client              *http.Client

	mu      sync.Mutex
	offline *time.Timer
}

func New(ntfy, webhook, printer string) *Notifier {
	return &Notifier{NtfyURL: ntfy, WebhookURL: webhook, Printer: printer, OfflineAfter: 2 * time.Minute,
		Client: &http.Client{Timeout: 8 * time.Second}}
}

// Enabled says whether anything will be sent.
func (n *Notifier) Enabled() bool { return n.NtfyURL != "" || n.WebhookURL != "" }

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
		n.offline = time.AfterFunc(n.OfflineAfter, func() { n.send(e) })
		n.mu.Unlock()
		return
	}
	n.mu.Unlock()
	n.send(e)
}

func (n *Notifier) send(e events.Event) {
	m, ok := describe(e)
	if !ok {
		return
	}
	if n.NtfyURL != "" {
		req, _ := http.NewRequest("POST", n.NtfyURL, strings.NewReader(m.text))
		req.Header.Set("Title", "Paddy: "+n.Printer)
		req.Header.Set("Tags", m.tags)
		req.Header.Set("Priority", m.priority)
		n.do(req)
	}
	if n.WebhookURL != "" {
		b, _ := json.Marshal(map[string]any{"event": string(e.Type), "printer": n.Printer, "job": e.Job, "message": m.text, "time": e.At.UTC().Format(time.RFC3339)})
		req, _ := http.NewRequest("POST", n.WebhookURL, bytes.NewReader(b))
		req.Header.Set("Content-Type", "application/json")
		n.do(req)
	}
}

func (n *Notifier) do(req *http.Request) {
	resp, err := n.Client.Do(req)
	if err != nil {
		log.Printf("Alert not sent: %v", err)
		return
	}
	resp.Body.Close()
	if resp.StatusCode >= 300 {
		log.Printf("Alert not accepted: %s", resp.Status)
	}
}
