package mqtt_test

import (
	"context"
	"sync"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/mqtt"
	"github.com/JesseWebDotCom/paddy/internal/mqtt/mqtttest"
)

func plainClient(b *mqtttest.Broker) *mqtt.Client {
	return &mqtt.Client{Addr: b.Addr(), ClientID: "t", Plain: true, KeepAlive: time.Second}
}

func TestTopicMatch(t *testing.T) {
	for _, c := range []struct {
		f, topic string
		want     bool
	}{
		{"a/b", "a/b", true}, {"a/b", "a/c", false}, {"a/+", "a/b", true}, {"a/+", "a/b/c", false},
		{"a/#", "a/b/c", true}, {"a/#", "a", true}, {"#", "x/y", true}, {"+/b", "a/b", true}, {"a/b/c", "a/b", false},
		{"a/b", "a/b/c", false}, {"homeassistant/status", "homeassistant/status", true},
	} {
		if got := mqtt.TopicMatch(c.f, c.topic); got != c.want {
			t.Errorf("TopicMatch(%q, %q) = %v, want %v", c.f, c.topic, got, c.want)
		}
	}
}

func TestPlainConnectWillRetainAndHandle(t *testing.T) {
	b, err := mqtttest.New()
	if err != nil {
		t.Fatal(err)
	}
	defer b.Close()
	b.User, b.Pass = "ha", "secret"

	c := plainClient(b)
	c.Username, c.Password = "ha", "secret"
	c.Will = &mqtt.Will{Topic: "dev/availability", Payload: []byte("offline"), Retain: true}
	var mu sync.Mutex
	var got []string
	c.Handle("dev/cmd/+", func(topic string, p []byte) { mu.Lock(); got = append(got, topic+"="+string(p)); mu.Unlock() })
	up := make(chan struct{}, 4)
	c.OnConnect = func() { up <- struct{}{} }
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go c.Run(ctx)
	select {
	case <-up:
	case <-time.After(3 * time.Second):
		t.Fatal("did not connect")
	}

	ci := b.Connects()[0]
	if ci.Username != "ha" || ci.Password != "secret" || ci.Will == nil ||
		ci.Will.Topic != "dev/availability" || string(ci.Will.Payload) != "offline" || !ci.Will.Retain {
		t.Fatalf("CONNECT: %+v will=%+v", ci, ci.Will)
	}
	if err := c.PublishRetain("dev/state", []byte("on"), true); err != nil {
		t.Fatal(err)
	}
	if err := c.Publish("dev/live", []byte("x")); err != nil {
		t.Fatal(err)
	}
	if !b.Wait(2*time.Second, func() bool { _, ok := b.Retained("dev/state"); return ok && len(b.Published()) == 2 }) {
		t.Fatalf("broker saw %+v", b.Published())
	}
	if m, _ := b.Retained("dev/state"); string(m.Payload) != "on" || !m.Retain {
		t.Fatalf("retained: %+v", m)
	}
	if _, ok := b.Retained("dev/live"); ok {
		t.Fatal("a plain publish was retained")
	}

	// Messages reach the handler only when the filter matches.
	b.Inject("dev/cmd/pause", []byte("PRESS"), false)
	b.Inject("dev/other", []byte("no"), false)
	if !b.Wait(2*time.Second, func() bool { mu.Lock(); defer mu.Unlock(); return len(got) >= 1 }) {
		t.Fatal("handler not called")
	}
	time.Sleep(50 * time.Millisecond)
	mu.Lock()
	if len(got) != 1 || got[0] != "dev/cmd/pause=PRESS" {
		t.Fatalf("handler got %v", got)
	}
	mu.Unlock()

	// A handler added while connected is subscribed at once.
	late := make(chan string, 1)
	c.Handle("late/#", func(topic string, p []byte) { late <- topic })
	if !b.Wait(2*time.Second, func() bool { return b.Subscribers() == 1 }) {
		t.Fatal("no subscriber")
	}
	time.Sleep(50 * time.Millisecond)
	b.Inject("late/a/b", []byte("1"), false)
	select {
	case tp := <-late:
		if tp != "late/a/b" {
			t.Fatalf("late topic %q", tp)
		}
	case <-time.After(2 * time.Second):
		t.Fatal("late handler not called")
	}

	// Dropping the connection makes the broker publish the will, and the
	// client reconnects and subscribes again by itself.
	b.DropAll()
	if !b.Wait(2*time.Second, func() bool { m, ok := b.Retained("dev/availability"); return ok && string(m.Payload) == "offline" }) {
		t.Fatal("the will was not published")
	}
	select {
	case <-up:
	case <-time.After(5 * time.Second):
		t.Fatal("did not reconnect")
	}
	time.Sleep(100 * time.Millisecond)
	b.Inject("dev/cmd/resume", []byte("PRESS"), false)
	if !b.Wait(2*time.Second, func() bool { mu.Lock(); defer mu.Unlock(); return len(got) == 2 }) {
		t.Fatalf("handler not resubscribed after reconnect: %v", got)
	}
}

func TestWrongPasswordIsAuthError(t *testing.T) {
	b, _ := mqtttest.New()
	defer b.Close()
	b.User, b.Pass = "ha", "secret"
	c := plainClient(b)
	c.Username, c.Password = "ha", "nope"
	errs := make(chan error, 1)
	c.OnState = func(up bool, err error) {
		select {
		case errs <- err:
		default:
		}
	}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go c.Run(ctx)
	select {
	case err := <-errs:
		if err != mqtt.ErrAuth {
			t.Fatalf("got %v", err)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("no answer")
	}
}

func TestPublishBeforeConnectedIsRefused(t *testing.T) {
	c := &mqtt.Client{Addr: "127.0.0.1:1", Plain: true}
	if err := c.Publish("a", []byte("b")); err == nil {
		t.Fatal("publish while not connected should fail")
	}
}
