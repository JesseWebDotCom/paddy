package hamqtt

import (
	"context"
	"crypto/tls"
	"encoding/json"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/mqtt/mqtttest"
	"github.com/JesseWebDotCom/paddy/internal/tlsgen"
)

type rig struct {
	b       *Bridge
	broker  *mqtttest.Broker
	mu      sync.Mutex
	st      State
	actions []string
	cancel  context.CancelFunc
	done    chan struct{}
}

func (r *rig) set(f func(*State)) {
	r.mu.Lock()
	f(&r.st)
	r.mu.Unlock()
	r.b.Notify()
}

func (r *rig) got() []string {
	r.mu.Lock()
	defer r.mu.Unlock()
	return append([]string(nil), r.actions...)
}

func newRig(t *testing.T, broker *mqtttest.Broker, cfg Config) *rig {
	t.Helper()
	r := &rig{broker: broker, st: State{Connected: true, Phase: "idle"}, done: make(chan struct{})}
	if cfg.Broker == "" {
		cfg.Broker = broker.Addr()
	}
	b, err := New(cfg, func() State { r.mu.Lock(); defer r.mu.Unlock(); return r.st },
		func(a string, v int) {
			r.mu.Lock()
			r.actions = append(r.actions, a+":"+string(rune('0'+v)))
			r.mu.Unlock()
		})
	if err != nil {
		t.Fatal(err)
	}
	b.MinGap = 10 * time.Millisecond
	r.b = b
	ctx, cancel := context.WithCancel(context.Background())
	r.cancel = cancel
	go func() { b.Run(ctx); close(r.done) }()
	t.Cleanup(func() { cancel(); <-r.done })
	return r
}

func (r *rig) waitConnected(t *testing.T) {
	t.Helper()
	if !r.broker.Wait(3*time.Second, func() bool {
		m, ok := r.broker.Retained("paddy/paddy/availability")
		up, _ := r.b.Status()
		return ok && string(m.Payload) == "online" && up
	}) {
		_, p := r.b.Status()
		t.Fatalf("did not connect: %s", p)
	}
	// Subscriptions are sent right after the connect callbacks.
	if !r.broker.Wait(3*time.Second, func() bool { return r.broker.Subscribers() == 1 }) {
		t.Fatal("bridge did not subscribe")
	}
	time.Sleep(30 * time.Millisecond)
}

func plainBroker(t *testing.T) *mqtttest.Broker {
	b, err := mqtttest.New()
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(b.Close)
	return b
}

func TestNormalizeDefaultsAndErrors(t *testing.T) {
	c, err := Config{Broker: "192.0.2.10"}.Normalize()
	if err != nil || c.Broker != "192.0.2.10:1883" || c.TopicPrefix != "paddy" || c.DiscoveryPrefix != "homeassistant" || c.DeviceID != "paddy" || c.Name == "" {
		t.Fatalf("defaults: %+v %v", c, err)
	}
	c, _ = Config{Broker: "ha.local", TLS: true}.Normalize()
	if c.Broker != "ha.local:8883" {
		t.Fatalf("tls port: %s", c.Broker)
	}
	c, _ = Config{Broker: "ha.local:1999", TopicPrefix: "/home/printers/", DeviceID: "p1s_garage"}.Normalize()
	if c.Broker != "ha.local:1999" || c.TopicPrefix != "home/printers" || c.DeviceID != "p1s_garage" {
		t.Fatalf("custom: %+v", c)
	}
	for _, bad := range []Config{
		{}, {Broker: "mqtt://x"}, {Broker: "x", DeviceID: "a b"}, {Broker: "x", DeviceID: "a/b"}, {Broker: "x", TopicPrefix: "a/#"},
	} {
		if _, err := bad.Normalize(); err == nil {
			t.Errorf("%+v: expected an error", bad)
		}
	}
	if _, err := New(Config{}, func() State { return State{} }, nil); err == nil {
		t.Fatal("New accepted an empty config")
	}
}

func TestDiscoveryAvailabilityAndWill(t *testing.T) {
	broker := plainBroker(t)
	broker.User, broker.Pass = "ha", "secret"
	r := newRig(t, broker, Config{Username: "ha", Password: "secret", Name: "Garage P1S", Model: "P1S", Version: "1.2.3"})
	r.waitConnected(t)

	ci := broker.Connects()[0]
	if ci.ClientID != "paddy-paddy" || ci.Will == nil || ci.Will.Topic != "paddy/paddy/availability" ||
		string(ci.Will.Payload) != "offline" || !ci.Will.Retain {
		t.Fatalf("CONNECT: %+v will=%+v", ci, ci.Will)
	}

	want := map[string]string{ // topic -> kind
		"homeassistant/sensor/paddy/state/config":             "sensor",
		"homeassistant/sensor/paddy/progress/config":          "sensor",
		"homeassistant/sensor/paddy/minutes_remaining/config": "sensor",
		"homeassistant/sensor/paddy/nozzle/config":            "sensor",
		"homeassistant/sensor/paddy/bed/config":               "sensor",
		"homeassistant/sensor/paddy/job/config":               "sensor",
		"homeassistant/sensor/paddy/layer/config":             "sensor",
		"homeassistant/binary_sensor/paddy/connected/config":  "binary_sensor",
		"homeassistant/light/paddy/light/config":              "light",
		"homeassistant/button/paddy/pause/config":             "button",
		"homeassistant/button/paddy/resume/config":            "button",
		"homeassistant/button/paddy/stop/config":              "button",
	}
	if len(broker.RetainedTopics()) != len(want)+2 { // plus availability and state
		t.Fatalf("retained topics: %v", broker.RetainedTopics())
	}
	ids := map[string]bool{}
	for topic := range want {
		m, ok := broker.Retained(topic)
		if !ok {
			t.Fatalf("missing discovery topic %s", topic)
		}
		var c map[string]any
		if err := json.Unmarshal(m.Payload, &c); err != nil {
			t.Fatalf("%s: %v", topic, err)
		}
		uid, _ := c["unique_id"].(string)
		if uid == "" || ids[uid] {
			t.Fatalf("%s: unique_id %q repeated or empty", topic, uid)
		}
		ids[uid] = true
		dev := c["device"].(map[string]any)
		if dev["name"] != "Garage P1S" || dev["model"] != "P1S" || dev["sw_version"] != "1.2.3" || dev["identifiers"].([]any)[0] != "paddy_paddy" {
			t.Fatalf("%s: device %v", topic, dev)
		}
		av := c["availability"].([]any)
		if av[0].(map[string]any)["topic"] != "paddy/paddy/availability" || c["availability_mode"] != "all" {
			t.Fatalf("%s: availability %v", topic, av)
		}
		if st, ok := c["state_topic"]; ok && st != "paddy/paddy/state" {
			t.Fatalf("%s: state_topic %v", topic, st)
		}
		if ct, ok := c["command_topic"]; ok && !strings.HasPrefix(ct.(string), "paddy/paddy/cmd/") {
			t.Fatalf("%s: command_topic %v", topic, ct)
		}
		if kind := want[topic]; kind == "button" && c["payload_press"] != "PRESS" {
			t.Fatalf("%s: payload_press %v", topic, c["payload_press"])
		}
	}
	// The printer-state sensor and the connection sensor stay available while the printer is unreachable.
	for _, id := range []string{"state", "connected"} {
		comp := "sensor"
		if id == "connected" {
			comp = "binary_sensor"
		}
		m, _ := broker.Retained("homeassistant/" + comp + "/paddy/" + id + "/config")
		var c map[string]any
		json.Unmarshal(m.Payload, &c)
		if len(c["availability"].([]any)) != 1 {
			t.Fatalf("%s should depend only on the bridge: %v", id, c["availability"])
		}
	}
	// Temperatures carry a device class and unit.
	m, _ := broker.Retained("homeassistant/sensor/paddy/nozzle/config")
	var nz map[string]any
	json.Unmarshal(m.Payload, &nz)
	if nz["device_class"] != "temperature" || nz["unit_of_measurement"] != "°C" || nz["value_template"] != "{{ value_json.nozzle }}" {
		t.Fatalf("nozzle config: %v", nz)
	}

	// Dropping the connection makes the broker publish the will; the bridge comes back and says online again.
	broker.DropAll()
	if !broker.Wait(2*time.Second, func() bool {
		m, _ := broker.Retained("paddy/paddy/availability")
		return string(m.Payload) == "offline"
	}) {
		t.Fatal("will not published")
	}
	if !broker.Wait(6*time.Second, func() bool { m, _ := broker.Retained("paddy/paddy/availability"); return string(m.Payload) == "online" }) {
		t.Fatal("did not reconnect and republish availability")
	}
}

func TestStatePublishedOnlyWhenChanged(t *testing.T) {
	broker := plainBroker(t)
	r := newRig(t, broker, Config{})
	r.waitConnected(t)

	count := func() int {
		n := 0
		for _, m := range broker.Published() {
			if m.Topic == "paddy/paddy/state" {
				n++
			}
		}
		return n
	}
	read := func() map[string]any {
		m, _ := broker.Retained("paddy/paddy/state")
		var s map[string]any
		json.Unmarshal(m.Payload, &s)
		return s
	}
	if s := read(); s["state"] != "idle" || s["connected"] != "ON" {
		t.Fatalf("initial state: %v", s)
	}
	base := count()
	r.set(func(s *State) {}) // nothing changed
	time.Sleep(100 * time.Millisecond)
	if count() != base {
		t.Fatal("an unchanged state was published again")
	}
	r.set(func(s *State) {
		s.Phase, s.Percent, s.MinutesLeft, s.Nozzle, s.Bed, s.Job, s.Layer, s.Light = "printing", 42, 37, 215.04, 60, "Benchy", 12, true
	})
	if !broker.Wait(2*time.Second, func() bool { return count() == base+1 }) {
		t.Fatalf("state not published, count %d", count())
	}
	s := read()
	if s["state"] != "printing" || s["progress"] != float64(42) || s["minutes_remaining"] != float64(37) || s["nozzle"] != 215.0 ||
		s["bed"] != float64(60) || s["job"] != "Benchy" || s["layer"] != float64(12) || s["light"] != "ON" {
		t.Fatalf("state: %v", s)
	}
	// Printer unreachable: the state says offline and the connection sensor is OFF.
	r.set(func(s *State) { s.Connected = false })
	if !broker.Wait(2*time.Second, func() bool { x := read(); return x["state"] == "offline" && x["connected"] == "OFF" }) {
		t.Fatalf("offline state: %v", read())
	}
	// A wake while disconnected is picked up on the next connect.
	broker.DropAll()
	r.set(func(s *State) { s.Connected, s.Phase, s.Percent = true, "printing", 50 })
	if !broker.Wait(8*time.Second, func() bool { x := read(); return x["progress"] == float64(50) && x["connected"] == "ON" }) {
		t.Fatalf("state after reconnect: %v", read())
	}
}

func TestCommandsRunControl(t *testing.T) {
	broker := plainBroker(t)
	r := newRig(t, broker, Config{})
	r.waitConnected(t)

	broker.Inject("paddy/paddy/cmd/pause", []byte("PRESS"), false)
	broker.Inject("paddy/paddy/cmd/resume", []byte("press"), false)
	broker.Inject("paddy/paddy/cmd/stop", []byte("PRESS"), false)
	broker.Inject("paddy/paddy/cmd/light", []byte("ON"), false)
	broker.Inject("paddy/paddy/cmd/light", []byte("OFF"), false)
	if !broker.Wait(2*time.Second, func() bool { return len(r.got()) == 5 }) {
		t.Fatalf("actions: %v", r.got())
	}
	got := strings.Join(sorted(r.got()), ",")
	if got != "light:0,light:1,pause:0,resume:0,stop:0" {
		t.Fatalf("actions: %s", got)
	}
	// Anything else is ignored.
	broker.Inject("paddy/paddy/cmd/pause", []byte("hello"), false)
	broker.Inject("paddy/paddy/cmd/light", []byte("DIM"), false)
	broker.Inject("paddy/paddy/cmd/stop", []byte(""), false)
	broker.Inject("paddy/paddy/cmd/format", []byte("PRESS"), false)
	broker.Inject("paddy/other/cmd/stop", []byte("PRESS"), false)
	time.Sleep(150 * time.Millisecond)
	if len(r.got()) != 5 {
		t.Fatalf("ignored commands ran: %v", r.got())
	}
}

func sorted(s []string) []string {
	for i := range s {
		for j := i + 1; j < len(s); j++ {
			if s[j] < s[i] {
				s[i], s[j] = s[j], s[i]
			}
		}
	}
	return s
}

func TestRetainedCommandIsNotReplayed(t *testing.T) {
	broker := plainBroker(t)
	// Someone left a retained "stop" on the broker before Paddy connected.
	broker.Inject("paddy/paddy/cmd/stop", []byte("PRESS"), true)
	r := newRig(t, broker, Config{})
	r.waitConnected(t)
	time.Sleep(150 * time.Millisecond)
	if len(r.got()) != 0 {
		t.Fatalf("a stored command ran: %v", r.got())
	}
	// A live command still works.
	broker.Inject("paddy/paddy/cmd/stop", []byte("PRESS"), false)
	if !broker.Wait(2*time.Second, func() bool { return len(r.got()) == 1 }) {
		t.Fatal("live command ignored")
	}
}

func TestHomeAssistantRestartRepublishesDiscovery(t *testing.T) {
	broker := plainBroker(t)
	r := newRig(t, broker, Config{})
	r.waitConnected(t)
	count := func() int {
		n := 0
		for _, m := range broker.Published() {
			if strings.HasPrefix(m.Topic, "homeassistant/") && strings.HasSuffix(m.Topic, "/config") {
				n++
			}
		}
		return n
	}
	base := count()
	broker.Inject("homeassistant/status", []byte("offline"), false)
	time.Sleep(100 * time.Millisecond)
	if count() != base {
		t.Fatal("republished on offline")
	}
	broker.Inject("homeassistant/status", []byte("online"), false)
	if !broker.Wait(2*time.Second, func() bool { return count() == 2*base }) {
		t.Fatalf("discovery not republished: %d then %d", base, count())
	}
}

func TestCleanStopSaysOffline(t *testing.T) {
	broker := plainBroker(t)
	r := newRig(t, broker, Config{})
	r.waitConnected(t)
	r.cancel()
	<-r.done
	if !broker.Wait(2*time.Second, func() bool {
		m, _ := broker.Retained("paddy/paddy/availability")
		return string(m.Payload) == "offline"
	}) {
		t.Fatal("availability not set to offline on a clean stop")
	}
}

func TestWrongPasswordIsExplained(t *testing.T) {
	broker := plainBroker(t)
	broker.User, broker.Pass = "ha", "secret"
	r := newRig(t, broker, Config{Username: "ha", Password: "wrong"})
	if !broker.Wait(3*time.Second, func() bool { _, p := r.b.Status(); return strings.Contains(p, "username or password") }) {
		_, p := r.b.Status()
		t.Fatalf("problem: %q", p)
	}
}

func TestNoBrokerIsExplained(t *testing.T) {
	broker := plainBroker(t)
	addr := broker.Addr()
	broker.Close()
	r := newRig(t, broker, Config{Broker: addr})
	if !broker.Wait(3*time.Second, func() bool {
		up, p := r.b.Status()
		return !up && strings.Contains(p, "Could not reach the MQTT broker")
	}) {
		_, p := r.b.Status()
		t.Fatalf("problem: %q", p)
	}
}

func tlsBroker(t *testing.T) *mqtttest.Broker {
	t.Helper()
	dir := t.TempDir()
	cert, key, err := tlsgen.Ensure(dir)
	if err != nil {
		t.Fatal(err)
	}
	kp, err := tls.LoadX509KeyPair(cert, key)
	if err != nil {
		t.Fatal(err)
	}
	b, err := mqtttest.NewTLS(kp)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(b.Close)
	return b
}

func TestTLSWithSelfSignedBroker(t *testing.T) {
	broker := tlsBroker(t)
	// Verifying a self-signed certificate must fail by default.
	strict := newRig(t, broker, Config{TLS: true})
	if !broker.Wait(3*time.Second, func() bool { up, p := strict.b.Status(); return !up && p != "" }) {
		t.Fatal("a self-signed certificate was accepted without the owner allowing it")
	}
	strict.cancel()
	<-strict.done
	// With the owner's say-so it connects and publishes.
	r := newRig(t, broker, Config{TLS: true, TLSInsecure: true})
	if !broker.Wait(3*time.Second, func() bool {
		m, ok := broker.Retained("paddy/paddy/availability")
		return ok && string(m.Payload) == "online"
	}) {
		_, p := r.b.Status()
		t.Fatalf("no TLS connection: %s", p)
	}
}
