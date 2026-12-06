// Package certpintest starts throwaway TLS servers, each with its own certificate, for tests of the printer connections.
package certpintest

import (
	"crypto/tls"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/tlsgen"
)

// Serve listens on a free local port with a certificate made just now and closes every connection after the handshake.
func Serve(t *testing.T) (addr string, stop func()) {
	t.Helper()
	cf, kf, err := tlsgen.Ensure(t.TempDir())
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
