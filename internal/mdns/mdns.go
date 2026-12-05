// Package mdns advertises Paddy on the local network as _paddy._tcp so the
// Tab5 app can find the server without typing an address. It answers
// multicast DNS queries by hand, using only the standard library.
//
// It answers for one service, one SRV, one TXT and the host's IPv4 address.
// It does not probe for name conflicts or send goodbye packets; a second
// Paddy on the same network should be given another --mdns-name.
package mdns

import (
	"context"
	"encoding/binary"
	"errors"
	"net"
	"os"
	"strings"
	"time"
)

const (
	typeA    = 1
	typePTR  = 12
	typeTXT  = 16
	typeSRV  = 33
	typeANY  = 255
	classIN  = 1
	flushBit = 0x8000
	ttl      = 120
	// Service is the DNS-SD type the Tab5 app browses for.
	Service = "_paddy._tcp.local."
)

// Info describes what to advertise.
type Info struct {
	Instance string                    // shown to people, for example "Paddy"
	Host     string                    // host name without ".local", for example "paddy-server"
	Port     int                       // the web port
	Text     []string                  // TXT strings such as "v=1"
	IPs      func(src net.IP) []net.IP // addresses to give; src is who asked (nil for announcements)
}

func (i *Info) instanceName() string { return i.Instance + "." + Service }
func (i *Info) hostName() string     { return i.Host + ".local." }

// HostName returns a DNS-safe host label made from the machine's name.
func HostName() string {
	h, _ := os.Hostname()
	if k := strings.IndexByte(h, '.'); k > 0 {
		h = h[:k]
	}
	var b strings.Builder
	for _, c := range strings.ToLower(h) {
		switch {
		case c >= 'a' && c <= 'z', c >= '0' && c <= '9', c == '-':
			b.WriteRune(c)
		case c == ' ' || c == '_':
			b.WriteByte('-')
		}
	}
	if b.Len() == 0 {
		return "paddy"
	}
	return b.String()
}

// LocalIPs returns the IPv4 addresses of this machine. When src is set it
// prefers addresses on the same subnet as the asker, so a Docker or VPN
// address is not handed to a screen that cannot reach it.
func LocalIPs(src net.IP) []net.IP {
	ifs, err := net.Interfaces()
	if err != nil {
		return nil
	}
	var all, same []net.IP
	for _, ifc := range ifs {
		if ifc.Flags&net.FlagUp == 0 || ifc.Flags&net.FlagLoopback != 0 {
			continue
		}
		addrs, _ := ifc.Addrs()
		for _, a := range addrs {
			n, ok := a.(*net.IPNet)
			if !ok || n.IP.To4() == nil {
				continue
			}
			all = append(all, n.IP.To4())
			if src != nil && n.Contains(src) {
				same = append(same, n.IP.To4())
			}
		}
	}
	if len(same) > 0 {
		return same
	}
	return all
}

// ---------- DNS wire format ----------

func putName(b []byte, name string) []byte {
	for _, l := range strings.Split(strings.TrimSuffix(name, "."), ".") {
		if l == "" {
			continue
		}
		b = append(b, byte(len(l)))
		b = append(b, l...)
	}
	return append(b, 0)
}

func putRR(b []byte, name string, typ uint16, class uint16, data []byte) []byte {
	b = putName(b, name)
	b = binary.BigEndian.AppendUint16(b, typ)
	b = binary.BigEndian.AppendUint16(b, class)
	b = binary.BigEndian.AppendUint32(b, ttl)
	b = binary.BigEndian.AppendUint16(b, uint16(len(data)))
	return append(b, data...)
}

// readName decodes a possibly compressed name starting at off and returns it
// (lower case, with a trailing dot) and the offset just past it.
func readName(msg []byte, off int) (string, int, error) {
	var parts []string
	next := -1
	for hops := 0; hops < 16; hops++ {
		if off >= len(msg) {
			return "", 0, errors.New("short name")
		}
		l := int(msg[off])
		switch {
		case l == 0:
			if next < 0 {
				next = off + 1
			}
			return strings.ToLower(strings.Join(parts, ".") + "."), next, nil
		case l&0xC0 == 0xC0:
			if off+1 >= len(msg) {
				return "", 0, errors.New("short pointer")
			}
			if next < 0 {
				next = off + 2
			}
			off = int(binary.BigEndian.Uint16(msg[off:]) & 0x3FFF)
		case l&0xC0 != 0:
			return "", 0, errors.New("bad label")
		default:
			if off+1+l > len(msg) {
				return "", 0, errors.New("short label")
			}
			parts = append(parts, string(msg[off+1:off+1+l]))
			off += 1 + l
		}
	}
	return "", 0, errors.New("name loop")
}

type question struct {
	name    string
	typ     uint16
	unicast bool
}

func parseQuestions(msg []byte) ([]question, error) {
	if len(msg) < 12 {
		return nil, errors.New("short packet")
	}
	if msg[2]&0x80 != 0 { // a response, not a query
		return nil, nil
	}
	n := int(binary.BigEndian.Uint16(msg[4:]))
	off := 12
	var qs []question
	for i := 0; i < n; i++ {
		name, o, err := readName(msg, off)
		if err != nil || o+4 > len(msg) {
			return qs, errors.New("bad question")
		}
		qs = append(qs, question{name, binary.BigEndian.Uint16(msg[o:]), binary.BigEndian.Uint16(msg[o+2:])&flushBit != 0})
		off = o + 4
	}
	return qs, nil
}

func (i *Info) txt() []byte {
	var d []byte
	for _, t := range i.Text {
		d = append(d, byte(len(t)))
		d = append(d, t...)
	}
	if len(d) == 0 {
		d = []byte{0}
	}
	return d
}

func (i *Info) srv() []byte {
	d := make([]byte, 6)
	binary.BigEndian.PutUint16(d[4:], uint16(i.Port)) // priority 0, weight 0
	return putName(d, i.hostName())
}

// Response builds the answer to a query packet, or nil when the query is not
// about Paddy. unicast is true when the asker wants a direct reply.
func (i *Info) Response(query []byte, src net.IP) (resp []byte, unicast bool) {
	qs, _ := parseQuestions(query)
	var ptr, srv, txt, a bool
	for _, q := range qs {
		any := q.typ == typeANY
		switch q.name {
		case Service:
			ptr = ptr || q.typ == typePTR || any
		case strings.ToLower(i.instanceName()):
			srv = srv || q.typ == typeSRV || any
			txt = txt || q.typ == typeTXT || any
		case strings.ToLower(i.hostName()):
			a = a || q.typ == typeA || any
		default:
			continue
		}
		unicast = unicast || q.unicast
	}
	if !ptr && !srv && !txt && !a {
		return nil, false
	}
	return i.build(ptr, srv || ptr, txt || ptr, a || ptr, src), unicast
}

// Announcement is the unsolicited packet sent when Paddy starts.
func (i *Info) Announcement() []byte { return i.build(true, true, true, true, nil) }

func (i *Info) build(ptr, srv, txt, a bool, src net.IP) []byte {
	hdr := make([]byte, 12)
	binary.BigEndian.PutUint16(hdr[2:], 0x8400) // response, authoritative
	var body []byte
	n := 0
	add := func(name string, typ, class uint16, data []byte) {
		body = putRR(body, name, typ, class, data)
		n++
	}
	if ptr {
		add(Service, typePTR, classIN, putName(nil, i.instanceName()))
	}
	if srv {
		add(i.instanceName(), typeSRV, classIN|flushBit, i.srv())
	}
	if txt {
		add(i.instanceName(), typeTXT, classIN|flushBit, i.txt())
	}
	if a {
		for _, ip := range i.IPs(src) {
			if v4 := ip.To4(); v4 != nil {
				add(i.hostName(), typeA, classIN|flushBit, v4)
			}
		}
	}
	binary.BigEndian.PutUint16(hdr[6:], uint16(n))
	return append(hdr, body...)
}

// ---------- the responder ----------

var group = &net.UDPAddr{IP: net.IPv4(224, 0, 0, 251), Port: 5353}

// Run answers queries until ctx ends. It joins the multicast group on every
// interface that supports it, and returns an error only if none could be
// joined (for example when another program holds port 5353 exclusively).
func Run(ctx context.Context, info *Info) error {
	ifs, _ := net.Interfaces()
	var conns []*net.UDPConn
	for idx := range ifs {
		ifc := &ifs[idx]
		if ifc.Flags&net.FlagUp == 0 || ifc.Flags&net.FlagMulticast == 0 || ifc.Flags&net.FlagLoopback != 0 {
			continue
		}
		c, err := net.ListenMulticastUDP("udp4", ifc, group)
		if err != nil {
			continue
		}
		conns = append(conns, c)
	}
	if len(conns) == 0 {
		return errors.New("could not join the multicast DNS group on any network interface")
	}
	go func() {
		<-ctx.Done()
		for _, c := range conns {
			c.Close()
		}
	}()
	for _, c := range conns {
		go serve(ctx, c, info)
	}
	// Announce a few times, a second apart, in case the first is lost.
	go func() {
		for k := 0; k < 3; k++ {
			for _, c := range conns {
				c.WriteToUDP(info.Announcement(), group)
			}
			select {
			case <-ctx.Done():
				return
			case <-time.After(time.Second):
			}
		}
	}()
	<-ctx.Done()
	return nil
}

func serve(ctx context.Context, c *net.UDPConn, info *Info) {
	buf := make([]byte, 9000)
	for ctx.Err() == nil {
		n, from, err := c.ReadFromUDP(buf)
		if err != nil {
			return
		}
		resp, uni := info.Response(buf[:n], from.IP)
		if resp == nil {
			continue
		}
		if uni || from.Port != 5353 {
			c.WriteToUDP(resp, from)
		} else {
			c.WriteToUDP(resp, group)
		}
	}
}
