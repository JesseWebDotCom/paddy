package certpin

import (
	"crypto/tls"
	"errors"
	"net"
	"os"
	"path/filepath"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/tlsgen"
)

// serve starts a TLS listener with the certificate of a throwaway httptest server (each one has its own key).
func serve(t *testing.T) (addr string, stop func()) {
	t.Helper()
	cf, kf, err := tlsgen.Ensure(t.TempDir()) // each call makes its own key
	if err != nil {
		t.Fatal(err)
	}
	cert, err := tls.LoadX509KeyPair(cf, kf)
	if err != nil {
		t.Fatal(err)
	}
	l, err := tls.Listen("tcp", "127.0.0.1:0", &tls.Config{Certificates: []tls.Certificate{cert}})
	if err != nil {
		t.Fatal(err)
	}
	go func() {
		for {
			c, err := l.Accept()
			if err != nil {
				return
			}
			go func() { c.(*tls.Conn).Handshake(); c.Close() }()
		}
	}()
	return l.Addr().String(), func() { l.Close() }
}

func connect(p *Pins, addr string) error {
	c, err := tls.Dial("tcp", addr, &tls.Config{InsecureSkipVerify: true, VerifyPeerCertificate: p.Verify(addr)})
	if err == nil {
		c.Close()
	}
	return err
}

func TestFirstCertIsRememberedAndAnotherIsRefused(t *testing.T) {
	dir := t.TempDir()
	p := Open(dir)
	a1, stop1 := serve(t)
	defer stop1()
	if err := connect(p, a1); err != nil {
		t.Fatalf("first connect: %v", err)
	}
	if err := connect(p, a1); err != nil {
		t.Fatalf("same certificate again: %v", err)
	}
	// A different device answers on the same address.
	a2, stop2 := serve(t)
	defer stop2()
	p.m[a2] = p.m[a1] // pretend a2 is the printer we paired with a1's certificate
	err := connect(p, a2)
	if !errors.Is(err, ErrChanged) {
		t.Fatalf("a different certificate was accepted or failed another way: %v", err)
	}
}

func TestPinSurvivesARestartAndCanBeForgotten(t *testing.T) {
	dir := t.TempDir()
	a1, stop1 := serve(t)
	defer stop1()
	if err := connect(Open(dir), a1); err != nil {
		t.Fatal(err)
	}
	if fi, err := os.Stat(filepath.Join(dir, "printer-certs.json")); err != nil || fi.Mode().Perm() != 0o600 {
		t.Fatalf("pin file: %v %v", fi, err)
	}
	a2, stop2 := serve(t)
	defer stop2()
	p := Open(dir) // a new run of the program
	p.m[a2] = p.m[a1]
	if err := connect(p, a2); !errors.Is(err, ErrChanged) {
		t.Fatalf("pin was not kept across a restart: %v", err)
	}
	os.Remove(filepath.Join(dir, "printer-certs.json")) // what the message tells the owner to do
	if err := connect(Open(dir), a2); err != nil {
		t.Fatalf("after forgetting the pin the printer is trusted again: %v", err)
	}
}

func TestNoCertificateIsRefused(t *testing.T) {
	if err := Open(t.TempDir()).Verify("x:1")(nil, nil); err == nil {
		t.Fatal("an empty certificate list was accepted")
	}
}

func TestAnUnwritableFolderStillWorksForTheRun(t *testing.T) {
	a1, stop := serve(t)
	defer stop()
	p := Open(filepath.Join(t.TempDir(), "missing", "dir"))
	if err := connect(p, a1); err != nil {
		t.Fatal(err)
	}
	if err := connect(p, a1); err != nil {
		t.Fatal(err)
	}
	_ = net.IP{}
}
