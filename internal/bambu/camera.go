package bambu

import (
	"crypto/tls"
	"crypto/x509"
	"encoding/binary"
	"errors"
	"io"
	"net"
	"time"
)

// StreamCamera reads JPEG frames from a P1/A1-class printer (TLS port 6000)
// and calls onFrame for each one until stop is closed or the connection fails.
// The printer allows few viewers, so the server runs exactly one of these.
func StreamCamera(addr, code string, stop <-chan struct{}, onFrame func([]byte)) error {
	return StreamCameraVerified(addr, code, nil, stop, onFrame)
}

// StreamCameraVerified is StreamCamera that also checks the printer's certificate with verify (see internal/certpin) before it
// sends the access code. A nil verify checks nothing.
func StreamCameraVerified(addr, code string, verify func([][]byte, [][]*x509.Certificate) error, stop <-chan struct{}, onFrame func([]byte)) error {
	conn, err := tls.DialWithDialer(&net.Dialer{Timeout: 8 * time.Second}, "tcp", addr,
		&tls.Config{InsecureSkipVerify: true, VerifyPeerCertificate: verify}) //nolint:gosec  // the printer's certificate is self-signed; verify pins it
	if err != nil {
		return err
	}
	defer conn.Close()
	done := make(chan struct{})
	defer close(done) // without this, every failed connection left a goroutine waiting on stop for good
	go func() {
		select {
		case <-stop:
			conn.Close()
		case <-done:
		}
	}()

	auth := make([]byte, 80)
	binary.LittleEndian.PutUint32(auth[0:], 0x40)
	binary.LittleEndian.PutUint32(auth[4:], 0x3000)
	copy(auth[16:48], "bblp")
	copy(auth[48:80], code)
	if _, err := conn.Write(auth); err != nil {
		return err
	}
	hdr := make([]byte, 16)
	for {
		conn.SetReadDeadline(time.Now().Add(15 * time.Second))
		if _, err := io.ReadFull(conn, hdr); err != nil {
			return err
		}
		n := binary.LittleEndian.Uint32(hdr[0:4])
		if n == 0 || n > 4<<20 {
			return errors.New("camera: bad frame size")
		}
		buf := make([]byte, n)
		if _, err := io.ReadFull(conn, buf); err != nil {
			return err
		}
		if len(buf) < 4 || buf[0] != 0xff || buf[1] != 0xd8 {
			return errors.New("camera: not a JPEG frame")
		}
		onFrame(buf)
	}
}
