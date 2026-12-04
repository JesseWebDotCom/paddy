package mqtt

import (
	"bufio"
	"bytes"
	"context"
	"net"
	"strings"
	"testing"
	"time"
)

func TestRemainingLengthRoundTrip(t *testing.T) {
	for _, n := range []int{0, 1, 127, 128, 16383, 16384, 200000} {
		var buf bytes.Buffer
		body := make([]byte, n)
		if err := writePacket(&buf, 0x30, body); err != nil {
			t.Fatal(err)
		}
		typ, _, got, err := readPacket(bufio.NewReader(&buf))
		if err != nil || typ != 3 || len(got) != n {
			t.Fatalf("n=%d typ=%d len=%d err=%v", n, typ, len(got), err)
		}
	}
}

func TestSessionAgainstFakeBroker(t *testing.T) {
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()

	published := make(chan string, 1)
	connectSeen := make(chan string, 1)
	go func() {
		conn, err := ln.Accept()
		if err != nil {
			return
		}
		defer conn.Close()
		r := bufio.NewReader(conn)
		typ, _, body, _ := readPacket(r) // CONNECT
		if typ == 1 {
			connectSeen <- string(body)
		}
		writePacket(conn, 0x20, []byte{0, 0}) // CONNACK ok
		_, _, sub, _ := readPacket(r)         // SUBSCRIBE
		writePacket(conn, 0x90, []byte{sub[0], sub[1], 0})
		msg := append(putStr(nil, "device/X/report"), []byte(`{"print":{"mc_percent":5}}`)...)
		writePacket(conn, 0x30, msg)
		for {
			typ, _, body, err := readPacket(r)
			if err != nil {
				return
			}
			if typ == 3 {
				tl := int(body[0])<<8 | int(body[1])
				published <- string(body[2:2+tl]) + "|" + string(body[2+tl+2:])
				return
			}
		}
	}()

	got := make(chan string, 1)
	c := &Client{
		ClientID: "t", Username: "bblp", Password: "12345678", KeepAlive: time.Second,
		Subscribe: []string{"device/X/report"},
		Dial:      func() (net.Conn, error) { return net.Dial("tcp", ln.Addr().String()) },
		OnMessage: func(topic string, p []byte) { got <- topic + "|" + string(p) },
	}
	c.OnConnect = func() { go c.Publish("device/X/request", []byte("hi")) }
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go c.Run(ctx)

	select {
	case s := <-connectSeen:
		if !strings.Contains(s, "bblp") || !strings.Contains(s, "12345678") {
			t.Fatalf("CONNECT missing credentials: %q", s)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("no CONNECT")
	}
	select {
	case s := <-got:
		if s != `device/X/report|{"print":{"mc_percent":5}}` {
			t.Fatalf("got %q", s)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("no message received")
	}
	select {
	case s := <-published:
		if s != "device/X/request|hi" {
			t.Fatalf("published %q", s)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("publish not seen by broker")
	}
}

func TestBadCredentialsReportAuthError(t *testing.T) {
	ln, _ := net.Listen("tcp", "127.0.0.1:0")
	defer ln.Close()
	go func() {
		conn, _ := ln.Accept()
		r := bufio.NewReader(conn)
		readPacket(r)
		writePacket(conn, 0x20, []byte{0, 5}) // not authorized
		conn.Close()
	}()
	errs := make(chan error, 1)
	c := &Client{Dial: func() (net.Conn, error) { return net.Dial("tcp", ln.Addr().String()) },
		OnState: func(up bool, err error) {
			select {
			case errs <- err:
			default:
			}
		}}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go c.Run(ctx)
	select {
	case err := <-errs:
		if err != ErrAuth {
			t.Fatalf("want ErrAuth, got %v", err)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("no state callback")
	}
}
