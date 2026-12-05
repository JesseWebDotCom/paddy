// Package hamqtt shows the printer in Home Assistant through MQTT discovery.
// Paddy connects to the broker the owner already runs (Home Assistant's
// Mosquitto add-on, for example), publishes retained discovery messages so the
// printer appears as one device with its sensors, light and buttons, keeps the
// state up to date, and runs the commands Home Assistant sends back.
//
// It is off unless the owner gives a broker address. Nothing here talks to
// anything but that broker.
package hamqtt

import (
	"context"
	"crypto/tls"
	"encoding/json"
	"errors"
	"fmt"
	"math"
	"net"
	"regexp"
	"strings"
	"sync"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/mqtt"
)

// Config says where the broker is and how topics are named.
type Config struct {
	Broker      string // host or host:port; the port defaults to 1883, or 8883 with TLS
	Username    string
	Password    string
	TLS         bool   // connect with TLS
	TLSInsecure bool   // with TLS: accept a self-signed broker certificate
	TopicPrefix string // base of Paddy's own topics; default "paddy"
	// DiscoveryPrefix is the prefix Home Assistant listens on; default "homeassistant".
	DiscoveryPrefix string
	DeviceID        string // names the device and its topics; default "paddy"
	Name            string // the device name Home Assistant shows; default "Paddy printer"
	Model           string // optional, shown as the device model
	Version         string // optional, shown as the software version
}

var idRe = regexp.MustCompile(`^[A-Za-z0-9_-]{1,40}$`)

// Normalize fills the defaults and says what is wrong in words the owner can act on.
func (c Config) Normalize() (Config, error) {
	c.Broker = strings.TrimSpace(c.Broker)
	if c.Broker == "" {
		return c, errors.New("Enter the address of your MQTT broker, for example 192.0.2.10 or homeassistant.local.")
	}
	if strings.Contains(c.Broker, "://") {
		return c, errors.New("Enter the broker as a host name or address with an optional port, without mqtt:// in front.")
	}
	if _, _, err := net.SplitHostPort(c.Broker); err != nil {
		port := "1883"
		if c.TLS {
			port = "8883"
		}
		host := strings.Trim(c.Broker, "[]")
		c.Broker = net.JoinHostPort(host, port)
	}
	c.TopicPrefix = strings.Trim(strings.TrimSpace(c.TopicPrefix), "/")
	if c.TopicPrefix == "" {
		c.TopicPrefix = "paddy"
	}
	c.DiscoveryPrefix = strings.Trim(strings.TrimSpace(c.DiscoveryPrefix), "/")
	if c.DiscoveryPrefix == "" {
		c.DiscoveryPrefix = "homeassistant"
	}
	for _, p := range []string{c.TopicPrefix, c.DiscoveryPrefix} {
		if strings.ContainsAny(p, "+#\x00") {
			return c, errors.New("A topic prefix cannot contain + or #.")
		}
	}
	if c.DeviceID == "" {
		c.DeviceID = "paddy"
	}
	if !idRe.MatchString(c.DeviceID) {
		return c, errors.New("The device ID can use letters, numbers, dashes and underscores, up to 40 characters.")
	}
	if strings.TrimSpace(c.Name) == "" {
		c.Name = "Paddy printer"
	}
	return c, nil
}

// State is what Paddy reports. The caller fills it from the printer's state.
type State struct {
	Connected   bool    // Paddy can reach the printer
	Phase       string  // idle, prepare, printing, paused, done, failed, offline
	Percent     int     // progress, 0 to 100
	MinutesLeft int     // minutes remaining in the print
	Nozzle      float64 // degrees C
	Bed         float64 // degrees C
	Job         string  // current job name, empty when idle
	Layer       int
	Light       bool // chamber light is on
}

// Bridge is one connection to the broker. Create it with New and start it
// with Run.
type Bridge struct {
	cfg      Config
	getState func() State
	control  func(action string, value int)

	// MinGap is the shortest time between two state publishes. Default 500 ms.
	MinGap time.Duration

	client *mqtt.Client
	wake   chan struct{}

	mu       sync.Mutex
	lastJSON []byte
	up       bool
	problem  string
}

// New checks the config and prepares a bridge. getState is read whenever the
// state is published. control runs a command from Home Assistant with one of
// the actions "pause", "resume", "stop" (value 0) or "light" (value 1 for on,
// 0 for off); it is called on its own goroutine.
func New(cfg Config, getState func() State, control func(action string, value int)) (*Bridge, error) {
	cfg, err := cfg.Normalize()
	if err != nil {
		return nil, err
	}
	if getState == nil {
		return nil, errors.New("hamqtt: getState is required")
	}
	b := &Bridge{cfg: cfg, getState: getState, control: control, MinGap: 500 * time.Millisecond, wake: make(chan struct{}, 1)}
	return b, nil
}

func (b *Bridge) base() string             { return b.cfg.TopicPrefix + "/" + b.cfg.DeviceID }
func (b *Bridge) availTopic() string       { return b.base() + "/availability" }
func (b *Bridge) stateTopic() string       { return b.base() + "/state" }
func (b *Bridge) cmdTopic(a string) string { return b.base() + "/cmd/" + a }
func (b *Bridge) statusTopic() string      { return b.cfg.DiscoveryPrefix + "/status" }

// Status says whether the broker is connected and, if not, why.
func (b *Bridge) Status() (connected bool, problem string) {
	b.mu.Lock()
	defer b.mu.Unlock()
	return b.up, b.problem
}

// Notify tells the bridge the printer's state may have changed. It returns at
// once; the state is published soon after, and only if it changed.
func (b *Bridge) Notify() {
	select {
	case b.wake <- struct{}{}:
	default:
	}
}

// Run connects and serves until ctx is done, reconnecting on its own.
func (b *Bridge) Run(ctx context.Context) {
	c := &mqtt.Client{
		Addr:      b.cfg.Broker,
		ClientID:  "paddy-" + b.cfg.DeviceID,
		Username:  b.cfg.Username,
		Password:  b.cfg.Password,
		KeepAlive: 30 * time.Second,
		Plain:     !b.cfg.TLS,
		Will:      &mqtt.Will{Topic: b.availTopic(), Payload: []byte("offline"), Retain: true},
	}
	if b.cfg.TLS {
		c.TLSConfig = &tls.Config{InsecureSkipVerify: b.cfg.TLSInsecure, MinVersion: tls.VersionTLS12} //nolint:gosec // owner's choice for a self-signed broker
	}
	c.OnState = func(up bool, err error) {
		b.mu.Lock()
		b.up = up
		switch {
		case up:
			b.problem = ""
		case errors.Is(err, mqtt.ErrAuth):
			b.problem = "The broker refused the username or password. Check them in the MQTT settings."
		case err != nil:
			b.problem = "Could not reach the MQTT broker at " + b.cfg.Broker + ": " + err.Error()
		}
		b.mu.Unlock()
	}
	c.OnConnect = b.onConnect
	for _, a := range []string{"pause", "resume", "stop", "light"} {
		c.HandleMessage(b.cmdTopic(a), b.onCommand)
	}
	// Home Assistant says "online" here after it restarts and has forgotten
	// the devices it learned from retained messages.
	c.HandleMessage(b.statusTopic(), func(m mqtt.Message) {
		if string(m.Payload) == "online" {
			b.publishDiscovery()
			b.publishState(true)
		}
	})
	b.mu.Lock()
	b.client = c
	b.mu.Unlock()

	runCtx, stop := context.WithCancel(context.Background())
	done := make(chan struct{})
	go func() { c.Run(runCtx); close(done) }()
	defer func() {
		// A clean disconnect does not fire the will, so say "offline" ourselves.
		c.PublishRetain(b.availTopic(), []byte("offline"), true)
		time.Sleep(50 * time.Millisecond)
		stop()
		<-done
	}()
	for {
		select {
		case <-ctx.Done():
			return
		case <-b.wake:
			b.publishState(false)
			select {
			case <-ctx.Done():
				return
			case <-time.After(b.MinGap):
			}
		}
	}
}

func (b *Bridge) onConnect() {
	b.client.PublishRetain(b.availTopic(), []byte("online"), true)
	b.publishDiscovery()
	b.publishState(true)
}

func round1(f float64) float64 { return math.Round(f*10) / 10 }

func onOff(v bool) string {
	if v {
		return "ON"
	}
	return "OFF"
}

func (b *Bridge) stateJSON() []byte {
	s := b.getState()
	phase := s.Phase
	if !s.Connected {
		phase = "offline"
	}
	out, _ := json.Marshal(map[string]any{
		"state":             phase,
		"connected":         onOff(s.Connected),
		"progress":          s.Percent,
		"minutes_remaining": s.MinutesLeft,
		"nozzle":            round1(s.Nozzle),
		"bed":               round1(s.Bed),
		"job":               s.Job,
		"layer":             s.Layer,
		"light":             onOff(s.Light),
	})
	return out
}

// publishState sends the state when it changed (or when force is set).
func (b *Bridge) publishState(force bool) {
	j := b.stateJSON()
	b.mu.Lock()
	same := string(j) == string(b.lastJSON)
	b.mu.Unlock()
	if same && !force {
		return
	}
	if err := b.client.PublishRetain(b.stateTopic(), j, true); err == nil {
		b.mu.Lock()
		b.lastJSON = j
		b.mu.Unlock()
	}
}

// entity is one discovery message.
type entity struct {
	component, id, name string
	cfg                 map[string]any
	printerOnly         bool // unavailable while the printer is unreachable
}

func (b *Bridge) entities() []entity {
	val := func(key string) string { return "{{ value_json." + key + " }}" }
	sensor := func(id, name, key string, extra map[string]any, printerOnly bool) entity {
		c := map[string]any{"state_topic": b.stateTopic(), "value_template": val(key)}
		for k, v := range extra {
			c[k] = v
		}
		return entity{"sensor", id, name, c, printerOnly}
	}
	button := func(id, name, icon string) entity {
		return entity{"button", id, name, map[string]any{
			"command_topic": b.cmdTopic(id), "payload_press": "PRESS", "icon": icon,
		}, true}
	}
	return []entity{
		sensor("state", "Status", "state", map[string]any{"icon": "mdi:printer-3d"}, false),
		sensor("progress", "Progress", "progress", map[string]any{"unit_of_measurement": "%", "state_class": "measurement", "icon": "mdi:progress-clock"}, true),
		sensor("minutes_remaining", "Time remaining", "minutes_remaining", map[string]any{"unit_of_measurement": "min", "device_class": "duration", "state_class": "measurement"}, true),
		sensor("nozzle", "Nozzle temperature", "nozzle", map[string]any{"unit_of_measurement": "°C", "device_class": "temperature", "state_class": "measurement"}, true),
		sensor("bed", "Bed temperature", "bed", map[string]any{"unit_of_measurement": "°C", "device_class": "temperature", "state_class": "measurement"}, true),
		sensor("job", "Current job", "job", map[string]any{"icon": "mdi:file-cad"}, true),
		sensor("layer", "Layer", "layer", map[string]any{"state_class": "measurement", "icon": "mdi:layers"}, true),
		{"binary_sensor", "connected", "Printer connection", map[string]any{
			"state_topic": b.stateTopic(), "value_template": val("connected"),
			"payload_on": "ON", "payload_off": "OFF", "device_class": "connectivity",
		}, false},
		{"light", "light", "Chamber light", map[string]any{
			"command_topic": b.cmdTopic("light"), "state_topic": b.stateTopic(),
			"state_value_template": val("light"), "payload_on": "ON", "payload_off": "OFF",
		}, true},
		button("pause", "Pause print", "mdi:pause"),
		button("resume", "Resume print", "mdi:play"),
		button("stop", "Stop print", "mdi:stop"),
	}
}

func (b *Bridge) discoveryTopic(e entity) string {
	return b.cfg.DiscoveryPrefix + "/" + e.component + "/" + b.cfg.DeviceID + "/" + e.id + "/config"
}

// publishDiscovery sends every entity's retained config.
func (b *Bridge) publishDiscovery() {
	dev := map[string]any{
		"identifiers":  []string{"paddy_" + b.cfg.DeviceID},
		"name":         b.cfg.Name,
		"manufacturer": "Bambu Lab",
	}
	if b.cfg.Model != "" {
		dev["model"] = b.cfg.Model
	}
	if b.cfg.Version != "" {
		dev["sw_version"] = b.cfg.Version
	}
	for _, e := range b.entities() {
		c := map[string]any{}
		for k, v := range e.cfg {
			c[k] = v
		}
		c["name"] = e.name
		c["unique_id"] = "paddy_" + b.cfg.DeviceID + "_" + e.id
		c["has_entity_name"] = true
		c["device"] = dev
		avail := []map[string]string{{"topic": b.availTopic()}}
		if e.printerOnly {
			avail = append(avail, map[string]string{
				"topic":          b.stateTopic(),
				"value_template": "{{ 'online' if value_json.connected == 'ON' else 'offline' }}",
			})
		}
		c["availability"] = avail
		c["availability_mode"] = "all"
		j, _ := json.Marshal(c)
		b.client.PublishRetain(b.discoveryTopic(e), j, true)
	}
}

// onCommand runs a command from Home Assistant. Stored (retained) commands
// are ignored: replaying an old "stop" when Paddy reconnects would be wrong.
func (b *Bridge) onCommand(m mqtt.Message) {
	if m.Retained || b.control == nil {
		return
	}
	action := strings.TrimPrefix(m.Topic, b.base()+"/cmd/")
	p := strings.ToUpper(strings.TrimSpace(string(m.Payload)))
	switch action {
	case "pause", "resume", "stop":
		if p == "PRESS" {
			go b.control(action, 0)
		}
	case "light":
		switch p {
		case "ON":
			go b.control("light", 1)
		case "OFF":
			go b.control("light", 0)
		}
	}
}

// String describes the connection for logs without the password.
func (c Config) String() string {
	return fmt.Sprintf("broker %s (tls=%v) user %q prefix %s device %s", c.Broker, c.TLS, c.Username, c.TopicPrefix, c.DeviceID)
}
