package mdns

import (
	"encoding/binary"
	"net"
	"testing"
)

func testInfo() *Info {
	return &Info{Instance: "Paddy", Host: "paddy-server", Port: 8080, Text: []string{"v=1", "path=/"},
		IPs: func(net.IP) []net.IP { return []net.IP{net.IPv4(192, 0, 2, 7)} }}
}

func query(name string, typ uint16, class uint16) []byte {
	q := make([]byte, 12)
	binary.BigEndian.PutUint16(q[4:], 1)
	q = putName(q, name)
	q = binary.BigEndian.AppendUint16(q, typ)
	return binary.BigEndian.AppendUint16(q, class)
}

type rr struct {
	name string
	typ  uint16
	data []byte
	msg  []byte
	off  int // offset of data in msg
}

func parseResponse(t *testing.T, b []byte) []rr {
	t.Helper()
	if binary.BigEndian.Uint16(b[2:])&0x8400 != 0x8400 {
		t.Fatalf("flags %x are not an authoritative response", binary.BigEndian.Uint16(b[2:]))
	}
	n := int(binary.BigEndian.Uint16(b[6:]))
	off := 12
	var out []rr
	for i := 0; i < n; i++ {
		name, o, err := readName(b, off)
		if err != nil {
			t.Fatal(err)
		}
		typ := binary.BigEndian.Uint16(b[o:])
		l := int(binary.BigEndian.Uint16(b[o+8:]))
		out = append(out, rr{name, typ, b[o+10 : o+10+l], b, o + 10})
		off = o + 10 + l
	}
	if off != len(b) {
		t.Fatalf("%d trailing bytes", len(b)-off)
	}
	return out
}

func find(rs []rr, typ uint16) *rr {
	for i := range rs {
		if rs[i].typ == typ {
			return &rs[i]
		}
	}
	return nil
}

func TestBrowseAnswersWithPointerServiceAndAddress(t *testing.T) {
	resp, uni := testInfo().Response(query(Service, typePTR, classIN), net.IPv4(192, 0, 2, 50))
	if resp == nil || uni {
		t.Fatalf("resp=%v unicast=%v", resp != nil, uni)
	}
	rs := parseResponse(t, resp)
	p := find(rs, typePTR)
	if p == nil || p.name != Service {
		t.Fatalf("no PTR for the service: %+v", rs)
	}
	if inst, _, _ := readName(resp, p.off); inst != "paddy._paddy._tcp.local." {
		t.Errorf("PTR points at %q", inst)
	}
	s := find(rs, typeSRV)
	if s == nil || binary.BigEndian.Uint16(s.data[4:]) != 8080 {
		t.Fatalf("SRV missing or wrong port")
	}
	if host, _, _ := readName(resp, s.off+6); host != "paddy-server.local." {
		t.Errorf("SRV target %q", host)
	}
	a := find(rs, typeA)
	if a == nil || !net.IP(a.data).Equal(net.IPv4(192, 0, 2, 7)) {
		t.Fatalf("A record missing or wrong")
	}
	tx := find(rs, typeTXT)
	if tx == nil || string(tx.data) != "\x03v=1\x06path=/" {
		t.Fatalf("TXT %q", tx.data)
	}
}

func TestOnlyAnswersForPaddy(t *testing.T) {
	i := testInfo()
	for _, q := range [][]byte{
		query("_http._tcp.local.", typePTR, classIN),
		query("printer.local.", typeA, classIN),
		query(Service, typeA, classIN),
		{1, 2, 3},
		{},
	} {
		if r, _ := i.Response(q, nil); r != nil {
			t.Errorf("answered a query that is not for Paddy: %x", q)
		}
	}
	// a response packet is never answered
	resp := testInfo().Announcement()
	if r, _ := i.Response(resp, nil); r != nil {
		t.Error("answered a response")
	}
}

func TestHostAndInstanceQueries(t *testing.T) {
	i := testInfo()
	r, _ := i.Response(query("Paddy-Server.local.", typeA, classIN), nil) // case-insensitive
	if r == nil || find(parseResponse(t, r), typeA) == nil {
		t.Fatal("no A answer for the host name")
	}
	r, _ = i.Response(query("Paddy._paddy._tcp.local.", typeSRV, classIN), nil)
	if r == nil || find(parseResponse(t, r), typeSRV) == nil {
		t.Fatal("no SRV answer for the instance")
	}
}

func TestUnicastBitAndAnnouncement(t *testing.T) {
	_, uni := testInfo().Response(query(Service, typePTR, classIN|flushBit), nil)
	if !uni {
		t.Error("QU bit not honored")
	}
	rs := parseResponse(t, testInfo().Announcement())
	if find(rs, typePTR) == nil || find(rs, typeA) == nil {
		t.Error("announcement is incomplete")
	}
}

func TestCompressedQuestionName(t *testing.T) {
	// Two questions; the second points back at the first's name.
	q := query(Service, typePTR, classIN)
	binary.BigEndian.PutUint16(q[4:], 2)
	q = append(q, 0xC0, 12)
	q = binary.BigEndian.AppendUint16(q, typeANY)
	q = binary.BigEndian.AppendUint16(q, classIN)
	qs, err := parseQuestions(q)
	if err != nil || len(qs) != 2 || qs[1].name != Service {
		t.Fatalf("qs=%+v err=%v", qs, err)
	}
	// A pointer loop must not hang.
	loop := make([]byte, 12)
	binary.BigEndian.PutUint16(loop[4:], 1)
	loop = append(loop, 0xC0, 12, 0, 12, 0, 1)
	if _, err := parseQuestions(loop); err == nil {
		t.Error("pointer loop accepted")
	}
}

func TestHostName(t *testing.T) {
	if h := HostName(); h == "" {
		t.Error("empty host name")
	}
}
