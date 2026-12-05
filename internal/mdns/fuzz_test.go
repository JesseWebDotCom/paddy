package mdns

import (
	"net"
	"testing"
)

func TestDamagedDNSPacketsNeverPanic(t *testing.T) {
	info := &Info{Instance: "Paddy", Host: "paddy", Port: 8080, IPs: func(net.IP) []net.IP { return []net.IP{net.ParseIP("192.0.2.1")} }}
	pk := []byte{0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}
	cases := [][]byte{
		nil, {}, make([]byte, 11), pk, append(append([]byte{}, pk...), 0xC0, 0x0C), // a name pointing at itself
		append(append([]byte{}, pk...), 63, 'a'),      // label longer than the packet
		append(append([]byte{}, pk...), 0x80, 0),      // reserved label type
		append(append([]byte{}, pk...), 0),            // question with no type
		{0, 0, 0x80, 0, 0xff, 0xff, 0, 0, 0, 0, 0, 0}, // a response claiming 65535 questions
	}
	for i, c := range cases {
		func() {
			defer func() {
				if r := recover(); r != nil {
					t.Errorf("case %d: panic %v", i, r)
				}
			}()
			parseQuestions(c)
			info.Response(c, net.ParseIP("192.0.2.9"))
		}()
	}
}

func FuzzParseQuestions(f *testing.F) {
	info := &Info{Instance: "Paddy", Host: "paddy", Port: 8080, IPs: func(net.IP) []net.IP { return []net.IP{net.ParseIP("192.0.2.1")} }}
	f.Add(append([]byte{0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}, 5, 'p', 'a', 'd', 'd', 'y', 5, 'l', 'o', 'c', 'a', 'l', 0, 0, 12, 0, 1))
	f.Add([]byte{})
	f.Fuzz(func(t *testing.T, b []byte) {
		parseQuestions(b)
		info.Response(b, net.ParseIP("192.0.2.9"))
	})
}
