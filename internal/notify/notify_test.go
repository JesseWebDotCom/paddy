package notify

import (
	"crypto/ecdh"
	"crypto/rand"
	"encoding/base64"
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/webpush"
)

func TestNtfyAndWebhookBodies(t *testing.T) {
	got := make(chan [3]string, 4)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := io.ReadAll(r.Body)
		got <- [3]string{r.URL.Path, r.Header.Get("Title") + "|" + r.Header.Get("Priority"), string(b)}
	}))
	defer srv.Close()
	n := New(srv.URL+"/topic", srv.URL+"/hook", "Garage printer")
	n.Handle(events.Event{Type: events.Failed, Job: "Benchy", At: time.Unix(1000, 0)})
	a, b := <-got, <-got
	if a[0] != "/topic" || a[1] != "Paddy: Garage printer|high" || a[2] != "Benchy failed." {
		t.Fatalf("ntfy: %v", a)
	}
	var j map[string]string
	json.Unmarshal([]byte(b[2]), &j)
	if b[0] != "/hook" || j["event"] != "failed" || j["job"] != "Benchy" || j["printer"] != "Garage printer" {
		t.Fatalf("webhook: %v", b)
	}
}

func TestOffTunnelsNothingAndIgnoresQuietEvents(t *testing.T) {
	hits := 0
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { hits++ }))
	defer srv.Close()
	New("", "", "x").Handle(events.Event{Type: events.Done}) // nothing configured
	n := New(srv.URL, "", "x")
	n.Handle(events.Event{Type: events.Started})
	n.Handle(events.Event{Type: events.Stopped})
	n.Handle(events.Event{Type: events.Online})
	time.Sleep(50 * time.Millisecond)
	if hits != 0 {
		t.Fatalf("sent %d alerts for events that should be quiet", hits)
	}
}

func TestOfflineWaitsAndCancels(t *testing.T) {
	hits := make(chan struct{}, 4)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { hits <- struct{}{} }))
	defer srv.Close()
	n := New(srv.URL, "", "x")
	n.OfflineAfter = 80 * time.Millisecond
	n.Handle(events.Event{Type: events.Offline}) // blip: comes back in time
	n.Handle(events.Event{Type: events.Online})
	select {
	case <-hits:
		t.Fatal("alerted on a short blip")
	case <-time.After(200 * time.Millisecond):
	}
	n.Handle(events.Event{Type: events.Offline}) // stays offline
	select {
	case <-hits:
	case <-time.After(time.Second):
		t.Fatal("no alert for a lasting outage")
	}
}

// pushTarget makes a subscription whose receiver keys the test holds, so the
// test can read what was sent.
func pushTarget(t *testing.T, endpoint string) (string, *ecdh.PrivateKey, []byte) {
	t.Helper()
	ua, err := ecdh.P256().GenerateKey(rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	auth := make([]byte, 16)
	rand.Read(auth)
	var sub webpush.Subscription
	sub.Endpoint = endpoint
	sub.Keys.P256dh = base64.RawURLEncoding.EncodeToString(ua.PublicKey().Bytes())
	sub.Keys.Auth = base64.RawURLEncoding.EncodeToString(auth)
	return sub.Compact(), ua, auth
}

func TestPushTargetGetsJSONTitleAndBody(t *testing.T) {
	got := make(chan []byte, 2)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := io.ReadAll(r.Body)
		got <- b
		w.WriteHeader(201)
	}))
	defer srv.Close()
	target, ua, auth := pushTarget(t, srv.URL+"/p/1")
	sender, err := webpush.Open(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	n := New("", "", "Garage printer")
	n.Push = sender
	n.Extra = func(events.Type) []Target { return []Target{{Type: "push", URL: target}} }
	n.Handle(events.Event{Type: events.Done, Job: "Benchy"})
	select {
	case b := <-got:
		plain, err := webpush.Decrypt(b, ua, auth)
		if err != nil {
			t.Fatal(err)
		}
		var m map[string]string
		json.Unmarshal(plain, &m)
		if m["title"] != "Paddy: Garage printer" || m["body"] != "Benchy is finished." {
			t.Fatalf("payload %v", m)
		}
	case <-time.After(2 * time.Second):
		t.Fatal("no push sent")
	}
	// Test() reaches it too.
	if err := n.Test([]Target{{Type: "push", URL: target}}); err != nil {
		t.Fatal(err)
	}
	<-got
}

func TestPushGoneIsReported(t *testing.T) {
	for _, code := range []int{404, 410} {
		srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.WriteHeader(code) }))
		target, _, _ := pushTarget(t, srv.URL+"/p/1")
		sender, _ := webpush.Open(t.TempDir())
		gone := make(chan string, 1)
		n := New("", "", "x")
		n.Push = sender
		n.OnPushGone = func(t string) { gone <- t }
		n.Extra = func(events.Type) []Target { return []Target{{Type: "push", URL: target}} }
		n.Handle(events.Event{Type: events.Failed})
		select {
		case g := <-gone:
			if g != target {
				t.Fatalf("%d: gone target %q", code, g)
			}
		case <-time.After(2 * time.Second):
			t.Fatalf("%d: OnPushGone not called", code)
		}
		if err := n.Test([]Target{{Type: "push", URL: target}}); err == nil {
			t.Fatalf("%d: Test should say the phone could not be reached", code)
		}
		srv.Close()
	}
}

func TestPushWithoutSenderIsSkipped(t *testing.T) {
	n := New("", "", "x")
	n.Extra = func(events.Type) []Target { return []Target{{Type: "push", URL: "{}"}} }
	n.Handle(events.Event{Type: events.Done}) // must not panic
	if err := n.Test([]Target{{Type: "push", URL: "{}"}}); err == nil {
		t.Fatal("expected an error when push is not set up")
	}
}

// A person's own alert address must not be a way to reach this machine or probe it: a webhook that points at the server itself is
// refused when it is used, and the answer says nothing about why (no "dial tcp 127.0.0.1:..." text).
func TestPersonTargetsCannotReachThisMachine(t *testing.T) {
	hit := make(chan struct{}, 2)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { hit <- struct{}{} }))
	defer srv.Close()
	n := New("", "", "x")
	for _, typ := range []string{"webhook", "ntfy"} {
		err := n.Test([]Target{{Type: typ, URL: srv.URL + "/x"}})
		if err == nil {
			t.Fatalf("%s: a loopback target was reached", typ)
		}
		for _, leak := range []string{"dial", "tcp", "127.0.0.1", "connect", "refused"} {
			if strings.Contains(err.Error(), leak) {
				t.Errorf("%s: the error %q leaks %q", typ, err, leak)
			}
		}
	}
	select {
	case <-hit:
		t.Fatal("the server was called")
	default:
	}
	// The owner's own flag URLs are trusted and may be local (they are set on the command line).
	n = New(srv.URL, "", "x")
	if err := n.Test(n.targets(events.Done)); err != nil {
		t.Fatalf("owner address: %v", err)
	}
}

// What the owner types as an address stays out of the error: a wrong host must not be mapped by reading the message.
func TestTestErrorsAreFixedSentences(t *testing.T) {
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.WriteHeader(404) }))
	defer srv.Close()
	n := New("", "", "x")
	n.AllowLocal = true
	err := n.Test([]Target{{Type: "webhook", URL: srv.URL + "/missing"}})
	if err == nil || strings.Contains(err.Error(), "404") || strings.Contains(err.Error(), srv.URL) {
		t.Fatalf("error = %v", err)
	}
}

func TestBarkGetsRouterJSONAndStaysQuietOnSuccess(t *testing.T) {
	got := make(chan map[string]string, 4)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		var m map[string]string
		json.NewDecoder(r.Body).Decode(&m)
		got <- m
	}))
	defer srv.Close()
	n := New("", "", "P1S")
	n.BarkURL, n.BarkLink = srv.URL+"/notify", "https://paddy.example"
	n.Handle(events.Event{Type: events.Done, Job: "Benchy", At: time.Unix(1000, 0)})
	n.Handle(events.Event{Type: events.Watch, Job: "Pen pot", Detail: "Paused the print: The bare bed shows.", At: time.Unix(1000, 0)})
	m := <-got
	if m["title"] != "🖨️ Paddy — paused" || m["level"] != "timeSensitive" || m["group"] != "home" || m["id"] != "paddy-print" || m["url"] != "https://paddy.example" || !strings.Contains(m["body"], "bare bed") {
		t.Fatalf("bark: %v", m)
	}
	select {
	case x := <-got:
		t.Fatalf("a finished print must send nothing, got %v", x)
	case <-time.After(150 * time.Millisecond):
	}
}

func TestASharedAddressMeansNobodyIsAsked(t *testing.T) {
	n := New("", "", "P1S")
	if n.Shared() {
		t.Fatal("no shared address yet")
	}
	for _, set := range []func(){func() { n.NtfyURL = "http://x/t" }, func() { n.NtfyURL, n.WebhookURL = "", "http://x/h" }, func() { n.WebhookURL, n.BarkURL = "", "http://x/n" }} {
		set()
		if !n.Shared() {
			t.Fatal("a shared address must stop the per-print question")
		}
	}
}
