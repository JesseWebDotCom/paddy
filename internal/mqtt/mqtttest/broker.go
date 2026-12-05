// Package mqtttest is a small in-process MQTT 3.1.1 broker for tests. It
// understands CONNECT (with a will, a username and a password), SUBSCRIBE with
// + and # filters, PUBLISH at QoS 0 and 1, retained messages and PINGREQ. It
// parses packets on its own, so it checks the client against the protocol
// rather than against the client's own code. Nothing outside tests imports it.
package mqtttest

import (
	"bufio"
	"crypto/tls"
	"errors"
	"io"
	"net"
	"sync"
	"time"
)

// Message is one published message.
type Message struct {
	Topic   string
	Payload []byte
	Retain  bool
	QoS     byte
}

// Connect is what a client said in its CONNECT packet.
type Connect struct {
	ClientID, Username, Password string
	KeepAlive                    int
	Will                         *Message // nil when no will was set
}

// Broker is the fake. Use New or NewTLS, then Addr.
type Broker struct {
	// User and Pass, when User is not empty, are the only accepted credentials.
	User, Pass string

	ln net.Listener
	mu sync.Mutex
	// guarded by mu
	conns     []*peer
	connects  []Connect
	published []Message
	retained  map[string]Message
}

type peer struct {
	conn    net.Conn
	wmu     sync.Mutex
	filters []string
	will    *Message
}

// New starts a plain TCP broker on a free local port.
func New() (*Broker, error) {
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		return nil, err
	}
	return start(ln), nil
}

// NewTLS starts a broker that speaks TLS with the given certificate.
func NewTLS(cert tls.Certificate) (*Broker, error) {
	ln, err := tls.Listen("tcp", "127.0.0.1:0", &tls.Config{Certificates: []tls.Certificate{cert}})
	if err != nil {
		return nil, err
	}
	return start(ln), nil
}

func start(ln net.Listener) *Broker {
	b := &Broker{ln: ln, retained: map[string]Message{}}
	go b.accept()
	return b
}

// Addr is the host:port to connect to.
func (b *Broker) Addr() string { return b.ln.Addr().String() }

// Close stops the broker and drops every connection.
func (b *Broker) Close() {
	b.ln.Close()
	b.mu.Lock()
	for _, p := range b.conns {
		p.conn.Close()
	}
	b.mu.Unlock()
}

// Connects lists every CONNECT seen so far.
func (b *Broker) Connects() []Connect {
	b.mu.Lock()
	defer b.mu.Unlock()
	return append([]Connect(nil), b.connects...)
}

// Published lists every message clients published, in order.
func (b *Broker) Published() []Message {
	b.mu.Lock()
	defer b.mu.Unlock()
	return append([]Message(nil), b.published...)
}

// Retained returns the retained message for a topic.
func (b *Broker) Retained(topic string) (Message, bool) {
	b.mu.Lock()
	defer b.mu.Unlock()
	m, ok := b.retained[topic]
	return m, ok
}

// RetainedTopics lists every topic holding a retained message.
func (b *Broker) RetainedTopics() []string {
	b.mu.Lock()
	defer b.mu.Unlock()
	var out []string
	for t := range b.retained {
		out = append(out, t)
	}
	return out
}

// Subscribers counts live connections that subscribed to at least one filter.
func (b *Broker) Subscribers() int {
	b.mu.Lock()
	defer b.mu.Unlock()
	n := 0
	for _, p := range b.conns {
		if len(p.filters) > 0 {
			n++
		}
	}
	return n
}

// Wait polls until cond is true or the timeout passes.
func (b *Broker) Wait(timeout time.Duration, cond func() bool) bool {
	end := time.Now().Add(timeout)
	for time.Now().Before(end) {
		if cond() {
			return true
		}
		time.Sleep(5 * time.Millisecond)
	}
	return cond()
}

// Inject delivers a message to every matching subscriber, as if another
// client had published it.
func (b *Broker) Inject(topic string, payload []byte, retain bool) {
	b.route(Message{Topic: topic, Payload: payload, Retain: retain}, nil)
}

// DropAll closes every client connection without a DISCONNECT, which makes the
// broker publish each client's will.
func (b *Broker) DropAll() {
	b.mu.Lock()
	cs := append([]*peer(nil), b.conns...)
	b.mu.Unlock()
	for _, p := range cs {
		p.conn.Close()
	}
}

func (b *Broker) accept() {
	for {
		c, err := b.ln.Accept()
		if err != nil {
			return
		}
		go b.serve(c)
	}
}

func (b *Broker) serve(c net.Conn) {
	p := &peer{conn: c}
	defer c.Close()
	r := bufio.NewReader(c)
	clean := false
	defer func() {
		b.mu.Lock()
		for i, q := range b.conns {
			if q == p {
				b.conns = append(b.conns[:i], b.conns[i+1:]...)
				break
			}
		}
		b.mu.Unlock()
		if !clean && p.will != nil {
			b.route(*p.will, nil)
		}
	}()
	typ, _, body, err := readPacket(r)
	if err != nil || typ != 1 {
		return
	}
	ci, ok := parseConnect(body)
	if !ok {
		return
	}
	b.mu.Lock()
	b.connects = append(b.connects, ci)
	b.mu.Unlock()
	if b.User != "" && (ci.Username != b.User || ci.Password != b.Pass) {
		p.send(0x20, []byte{0, 5})
		return
	}
	p.will = ci.Will
	b.mu.Lock()
	b.conns = append(b.conns, p)
	b.mu.Unlock()
	p.send(0x20, []byte{0, 0})
	for {
		typ, flags, body, err := readPacket(r)
		if err != nil {
			return
		}
		switch typ {
		case 8: // SUBSCRIBE
			if len(body) < 2 {
				return
			}
			ack := []byte{body[0], body[1]}
			rest := body[2:]
			var fresh []string
			for len(rest) >= 3 {
				n := int(rest[0])<<8 | int(rest[1])
				if len(rest) < 2+n+1 {
					return
				}
				fresh = append(fresh, string(rest[2:2+n]))
				ack = append(ack, 0)
				rest = rest[2+n+1:]
			}
			b.mu.Lock()
			p.filters = append(p.filters, fresh...)
			var send []Message
			for _, m := range b.retained {
				for _, f := range fresh {
					if match(f, m.Topic) {
						send = append(send, m)
						break
					}
				}
			}
			b.mu.Unlock()
			p.send(0x90, ack)
			for _, m := range send {
				m.Retain = true
				p.deliver(m)
			}
		case 3: // PUBLISH
			if len(body) < 2 {
				return
			}
			n := int(body[0])<<8 | int(body[1])
			if len(body) < 2+n {
				return
			}
			m := Message{Topic: string(body[2 : 2+n]), Retain: flags&1 == 1, QoS: (flags >> 1) & 3}
			rest := body[2+n:]
			if m.QoS > 0 {
				if len(rest) < 2 {
					return
				}
				p.send(0x40, rest[:2])
				rest = rest[2:]
			}
			m.Payload = append([]byte(nil), rest...)
			b.mu.Lock()
			b.published = append(b.published, m)
			if m.Retain {
				if len(m.Payload) == 0 {
					delete(b.retained, m.Topic)
				} else {
					b.retained[m.Topic] = m
				}
			}
			b.mu.Unlock()
			b.route(m, p)
		case 12: // PINGREQ
			p.send(0xD0, nil)
		case 14: // DISCONNECT
			clean = true
			return
		}
	}
}

// route sends m to every subscriber whose filter matches, except from. A
// retained injected message is also stored.
func (b *Broker) route(m Message, from *peer) {
	b.mu.Lock()
	if from == nil && m.Retain {
		if len(m.Payload) == 0 {
			delete(b.retained, m.Topic)
		} else {
			b.retained[m.Topic] = m
		}
	}
	var targets []*peer
	for _, q := range b.conns {
		if q == from {
			continue
		}
		for _, f := range q.filters {
			if match(f, m.Topic) {
				targets = append(targets, q)
				break
			}
		}
	}
	b.mu.Unlock()
	m.Retain = false // a live delivery never carries the retain flag
	for _, q := range targets {
		q.deliver(m)
	}
}

func (p *peer) deliver(m Message) {
	first := byte(0x30)
	if m.Retain {
		first |= 1
	}
	body := []byte{byte(len(m.Topic) >> 8), byte(len(m.Topic))}
	body = append(body, m.Topic...)
	body = append(body, m.Payload...)
	p.send(first, body)
}

func (p *peer) send(first byte, body []byte) {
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
	p.wmu.Lock()
	defer p.wmu.Unlock()
	p.conn.SetWriteDeadline(time.Now().Add(5 * time.Second))
	p.conn.Write(append(hdr, body...))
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
	body = make([]byte, n)
	if _, err := io.ReadFull(r, body); err != nil {
		return 0, 0, nil, err
	}
	return b >> 4, b & 0x0f, body, nil
}

func str(b []byte) (s string, rest []byte, err error) {
	if len(b) < 2 {
		return "", nil, errors.New("short")
	}
	n := int(b[0])<<8 | int(b[1])
	if len(b) < 2+n {
		return "", nil, errors.New("short")
	}
	return string(b[2 : 2+n]), b[2+n:], nil
}

func parseConnect(b []byte) (Connect, bool) {
	var c Connect
	proto, b, err := str(b)
	if err != nil || proto != "MQTT" || len(b) < 4 || b[0] != 4 {
		return c, false
	}
	flags := b[1]
	c.KeepAlive = int(b[2])<<8 | int(b[3])
	b = b[4:]
	if c.ClientID, b, err = str(b); err != nil {
		return c, false
	}
	if flags&0x04 != 0 {
		w := &Message{Retain: flags&0x20 != 0, QoS: (flags >> 3) & 3}
		if w.Topic, b, err = str(b); err != nil {
			return c, false
		}
		var pl string
		if pl, b, err = str(b); err != nil {
			return c, false
		}
		w.Payload = []byte(pl)
		c.Will = w
	}
	if flags&0x80 != 0 {
		if c.Username, b, err = str(b); err != nil {
			return c, false
		}
	}
	if flags&0x40 != 0 {
		if c.Password, _, err = str(b); err != nil {
			return c, false
		}
	}
	return c, true
}

// match implements MQTT topic filters: + is one level, # is the rest.
func match(filter, topic string) bool {
	f, t := split(filter), split(topic)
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

func split(s string) []string {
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
