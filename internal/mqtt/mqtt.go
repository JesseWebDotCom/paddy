// Package mqtt is a tiny MQTT 3.1.1 client: just enough to talk to a Bambu Lab
// printer (TLS, username and password, subscribe, publish at QoS 1).
// It has no dependencies on purpose.
package mqtt

import (
	"bufio"
	"context"
	"crypto/tls"
	"encoding/binary"
	"errors"
	"fmt"
	"io"
	"net"
	"sync"
	"time"
)

// ErrAuth means the broker refused the username or password.
var ErrAuth = errors.New("mqtt: connection refused (bad access code)")

// Client keeps one connection alive and reconnects with backoff.
type Client struct {
	Addr      string
	ClientID  string
	Username  string
	Password  string
	KeepAlive time.Duration
	Subscribe []string

	// Dial overrides the default TLS dial (used by tests).
	Dial func() (net.Conn, error)
	// Plain connects without TLS (a home broker on port 1883).
	Plain bool
	// TLSConfig is used for the TLS dial when set. The default skips
	// verification, which suits a printer's self-signed certificate.
	TLSConfig *tls.Config
	// Will is sent by the broker if this client drops without saying goodbye.
	Will *Will

	OnMessage func(topic string, payload []byte)
	OnConnect func()
	OnState   func(up bool, err error)

	mu       sync.Mutex // guards conn, up, pid and handlers
	wmu      sync.Mutex // serializes writes
	conn     net.Conn
	up       bool // the broker accepted the connection
	pid      uint16
	handlers []handler
}

// Will is the last-will message of a connection.
type Will struct {
	Topic   string
	Payload []byte
	Retain  bool
}

// Message is a received message. Retained is true when the broker is handing
// over a stored message rather than relaying a live one.
type Message struct {
	Topic    string
	Payload  []byte
	Retained bool
}

type handler struct {
	filter string
	fn     func(Message)
}

func (c *Client) dial() (net.Conn, error) {
	if c.Dial != nil {
		return c.Dial()
	}
	// Printers present a self-signed certificate and sit on your own network,
	// so there is nothing to verify against.
	if c.Plain {
		return net.DialTimeout("tcp", c.Addr, 10*time.Second)
	}
	cfg := c.TLSConfig
	if cfg == nil {
		cfg = &tls.Config{InsecureSkipVerify: true} //nolint:gosec
	}
	return tls.DialWithDialer(&net.Dialer{Timeout: 10 * time.Second}, "tcp", c.Addr, cfg)
}

// Run connects, serves and reconnects until ctx is done.
func (c *Client) Run(ctx context.Context) {
	delay := time.Second
	for ctx.Err() == nil {
		start := time.Now()
		err := c.session(ctx)
		if c.OnState != nil {
			c.OnState(false, err)
		}
		if time.Since(start) > time.Minute {
			delay = time.Second
		}
		select {
		case <-ctx.Done():
			return
		case <-time.After(delay):
		}
		if delay < 30*time.Second {
			delay *= 2
		}
	}
}

// Drop closes the current connection so Run reconnects.
func (c *Client) Drop() {
	c.mu.Lock()
	conn := c.conn
	c.mu.Unlock()
	if conn != nil {
		conn.Close()
	}
}

// Publish sends a message at QoS 1 without waiting for the acknowledgement.
func (c *Client) Publish(topic string, payload []byte) error {
	return c.PublishRetain(topic, payload, false)
}

// PublishRetain is Publish with the retain flag, so the broker keeps the
// message and hands it to anyone who subscribes later.
func (c *Client) PublishRetain(topic string, payload []byte, retain bool) error {
	c.mu.Lock()
	conn := c.conn
	if !c.up {
		conn = nil
	}
	c.pid++
	if c.pid == 0 {
		c.pid = 1
	}
	id := c.pid
	c.mu.Unlock()
	if conn == nil {
		return errors.New("mqtt: not connected")
	}
	body := putStr(nil, topic)
	body = append(body, byte(id>>8), byte(id))
	body = append(body, payload...)
	first := byte(0x32)
	if retain {
		first |= 1
	}
	return c.write(conn, first, body)
}

// Handle calls fn for every message whose topic matches filter (+ and # work
// as MQTT defines them), and subscribes to it now if connected and again after
// every reconnect. It may be called before Run.
func (c *Client) Handle(filter string, fn func(topic string, payload []byte)) {
	c.HandleMessage(filter, func(m Message) { fn(m.Topic, m.Payload) })
}

// HandleMessage is Handle for a function that also wants to know whether the
// message was retained, which matters for commands: a stored "stop" must not
// run again every time the client reconnects.
func (c *Client) HandleMessage(filter string, fn func(Message)) {
	c.mu.Lock()
	c.handlers = append(c.handlers, handler{filter, fn})
	conn, up := c.conn, c.up
	c.mu.Unlock()
	if conn != nil && up {
		c.sendSubscribe(conn, filter)
	}
}

func (c *Client) sendSubscribe(conn net.Conn, filter string) error {
	id := c.nextPID()
	sub := []byte{byte(id >> 8), byte(id)}
	sub = putStr(sub, filter)
	sub = append(sub, 0) // QoS 0
	return c.write(conn, 0x82, sub)
}

// TopicMatch reports whether an MQTT topic filter matches a topic name.
func TopicMatch(filter, topic string) bool {
	f, t := splitTopic(filter), splitTopic(topic)
	for i, part := range f {
		if part == "#" {
			return true
		}
		if i >= len(t) {
			return false
		}
		if part != "+" && part != t[i] {
			return false
		}
	}
	return len(f) == len(t)
}

func splitTopic(s string) []string {
	var out []string
	start := 0
	for i := 0; i <= len(s); i++ {
		if i == len(s) || s[i] == '/' {
			out = append(out, s[start:i])
			start = i + 1
		}
	}
	return out
}

func (c *Client) nextPID() uint16 {
	c.mu.Lock()
	defer c.mu.Unlock()
	c.pid++
	if c.pid == 0 {
		c.pid = 1
	}
	return c.pid
}

func (c *Client) write(conn net.Conn, first byte, body []byte) error {
	c.wmu.Lock()
	defer c.wmu.Unlock()
	conn.SetWriteDeadline(time.Now().Add(10 * time.Second))
	return writePacket(conn, first, body)
}

func (c *Client) session(ctx context.Context) error {
	conn, err := c.dial()
	if err != nil {
		return err
	}
	defer conn.Close()
	c.mu.Lock()
	c.conn = conn
	c.up = false
	c.mu.Unlock()
	defer func() {
		c.mu.Lock()
		c.conn = nil
		c.up = false
		c.mu.Unlock()
	}()

	ka := c.KeepAlive
	if ka == 0 {
		ka = 30 * time.Second
	}
	r := bufio.NewReader(conn)
	if err := c.write(conn, 0x10, c.connectBody(ka)); err != nil {
		return err
	}
	conn.SetReadDeadline(time.Now().Add(10 * time.Second))
	typ, _, body, err := readPacket(r)
	if err != nil {
		return err
	}
	if typ != 2 || len(body) < 2 {
		return fmt.Errorf("mqtt: expected CONNACK, got packet type %d", typ)
	}
	switch body[1] {
	case 0:
	case 4, 5:
		return ErrAuth
	default:
		return fmt.Errorf("mqtt: connection refused (code %d)", body[1])
	}
	filters := append([]string(nil), c.Subscribe...)
	c.mu.Lock()
	for _, h := range c.handlers {
		filters = append(filters, h.filter)
	}
	c.up = true
	c.mu.Unlock()
	for _, t := range filters {
		if err := c.sendSubscribe(conn, t); err != nil {
			return err
		}
	}
	if c.OnState != nil {
		c.OnState(true, nil)
	}
	if c.OnConnect != nil {
		c.OnConnect()
	}

	errc := make(chan error, 1)
	go func() {
		for {
			conn.SetReadDeadline(time.Now().Add(2*ka + 5*time.Second))
			typ, flags, body, err := readPacket(r)
			if err != nil {
				errc <- err
				return
			}
			if typ == 3 {
				c.handlePublish(conn, flags, body)
			}
		}
	}()
	tick := time.NewTicker(ka / 2)
	defer tick.Stop()
	for {
		select {
		case <-ctx.Done():
			c.write(conn, 0xE0, nil)
			return nil
		case err := <-errc:
			return err
		case <-tick.C:
			if err := c.write(conn, 0xC0, nil); err != nil {
				return err
			}
		}
	}
}

func (c *Client) connectBody(ka time.Duration) []byte {
	b := putStr(nil, "MQTT")
	flags := byte(0x02) // clean session
	if c.Will != nil {
		flags |= 0x04 // will flag, QoS 0
		if c.Will.Retain {
			flags |= 0x20
		}
	}
	if c.Username != "" {
		flags |= 0x80
	}
	if c.Password != "" {
		flags |= 0x40
	}
	b = append(b, 4, flags, byte(int(ka.Seconds())>>8), byte(int(ka.Seconds())))
	b = putStr(b, c.ClientID)
	if w := c.Will; w != nil {
		b = putStr(b, w.Topic)
		b = append(b, byte(len(w.Payload)>>8), byte(len(w.Payload)))
		b = append(b, w.Payload...)
	}
	if c.Username != "" {
		b = putStr(b, c.Username)
	}
	if c.Password != "" {
		b = putStr(b, c.Password)
	}
	return b
}

func (c *Client) handlePublish(conn net.Conn, flags byte, body []byte) {
	if len(body) < 2 {
		return
	}
	tl := int(binary.BigEndian.Uint16(body))
	if len(body) < 2+tl {
		return
	}
	topic := string(body[2 : 2+tl])
	rest := body[2+tl:]
	if qos := (flags >> 1) & 3; qos > 0 {
		if len(rest) < 2 {
			return
		}
		c.write(conn, 0x40, rest[:2]) // PUBACK
		rest = rest[2:]
	}
	if c.OnMessage != nil {
		c.OnMessage(topic, rest)
	}
	msg := Message{Topic: topic, Payload: rest, Retained: flags&1 == 1}
	c.mu.Lock()
	hs := append([]handler(nil), c.handlers...)
	c.mu.Unlock()
	for _, h := range hs {
		if TopicMatch(h.filter, topic) {
			h.fn(msg)
		}
	}
}

func putStr(b []byte, s string) []byte {
	b = append(b, byte(len(s)>>8), byte(len(s)))
	return append(b, s...)
}

func writePacket(w io.Writer, first byte, body []byte) error {
	hdr := []byte{first}
	n := len(body)
	for {
		d := byte(n % 128)
		n /= 128
		if n > 0 {
			d |= 0x80
		}
		hdr = append(hdr, d)
		if n == 0 {
			break
		}
	}
	_, err := w.Write(append(hdr, body...))
	return err
}

func readPacket(r *bufio.Reader) (typ, flags byte, body []byte, err error) {
	b, err := r.ReadByte()
	if err != nil {
		return 0, 0, nil, err
	}
	n, mult := 0, 1
	for i := 0; i < 4; i++ {
		d, err := r.ReadByte()
		if err != nil {
			return 0, 0, nil, err
		}
		n += int(d&0x7f) * mult
		if d&0x80 == 0 {
			break
		}
		mult *= 128
	}
	if n > 4<<20 {
		return 0, 0, nil, errors.New("mqtt: packet too large")
	}
	body = make([]byte, n)
	if _, err := io.ReadFull(r, body); err != nil {
		return 0, 0, nil, err
	}
	return b >> 4, b & 0x0f, body, nil
}
