package mqtt

import (
	"bufio"
	"bytes"
	"testing"
)

func TestDamagedPacketsAreErrorsNotPanics(t *testing.T) {
	cases := map[string][]byte{
		"empty":            {},
		"header only":      {0x30},
		"length runs on":   {0x30, 0xff, 0xff, 0xff, 0xff, 0x7f},
		"too large":        {0x30, 0xff, 0xff, 0xff, 0x7f},
		"short body":       {0x30, 0x05, 'a'},
		"zero length":      {0xc0, 0x00},
		"publish no topic": {0x30, 0x01, 0x00},
	}
	for name, b := range cases {
		func() {
			defer func() {
				if r := recover(); r != nil {
					t.Errorf("%s: panic %v", name, r)
				}
			}()
			readPacket(bufio.NewReader(bytes.NewReader(b)))
		}()
	}
}

func TestTopicMatchOddInput(t *testing.T) {
	for _, f := range []string{"", "#", "+", "a/+/#", "a//b", "/", "a/#/b", "\x00"} {
		for _, topic := range []string{"", "a", "a/b", "/", "a//b", "device/x/report"} {
			TopicMatch(f, topic) // must not panic
		}
	}
}

func FuzzReadPacket(f *testing.F) {
	f.Add([]byte{0x30, 0x03, 0x00, 0x01, 'a'})
	f.Add([]byte{0x20, 0x02, 0x00, 0x00})
	f.Add([]byte{0x30, 0xff, 0xff, 0xff, 0xff})
	f.Fuzz(func(t *testing.T, b []byte) {
		readPacket(bufio.NewReader(bytes.NewReader(b)))
	})
}

func FuzzTopicMatch(f *testing.F) {
	f.Add("device/+/report", "device/abc/report")
	f.Add("#", "")
	f.Fuzz(func(t *testing.T, filter, topic string) { TopicMatch(filter, topic) })
}
