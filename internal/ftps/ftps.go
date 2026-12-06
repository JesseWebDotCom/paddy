// Package ftps is a small FTP client for a Bambu Lab printer's file storage.
// The printer speaks implicit FTPS on port 990: the connection is encrypted
// from the first byte, the user is "bblp" and the password is the LAN access
// code. Only what Paddy needs: list, upload, delete.
package ftps

import (
	"bufio"
	"crypto/tls"
	"crypto/x509"
	"errors"
	"fmt"
	"io"
	"net"
	"net/textproto"
	"strconv"
	"strings"
	"time"
)

type Entry struct {
	Name string
	Size int64
	Dir  bool
}

type Conn struct {
	c    *textproto.Conn
	raw  net.Conn
	host string
	cfg  *tls.Config
	// Timeout bounds each command and each data transfer step.
	Timeout time.Duration
}

// Dial connects with implicit TLS and signs in. dial may be nil.
func Dial(addr, user, pass string, dial func(network, addr string) (net.Conn, error)) (*Conn, error) {
	return DialVerified(addr, user, pass, dial, nil)
}

// DialVerified is Dial that also checks the printer's certificate with verify (see internal/certpin) before the password is sent.
// A nil verify checks nothing.
func DialVerified(addr, user, pass string, dial func(network, addr string) (net.Conn, error), verify func([][]byte, [][]*x509.Certificate) error) (*Conn, error) {
	host, _, err := net.SplitHostPort(addr)
	if err != nil {
		return nil, err
	}
	// Printers present a self-signed certificate and sit on your own network.
	// One shared session cache lets the data connection resume the control
	// connection's TLS session, which the printer's FTP server insists on.
	cfg := &tls.Config{InsecureSkipVerify: true, VerifyPeerCertificate: verify, ServerName: "bambu", ClientSessionCache: tls.NewLRUClientSessionCache(8), MaxVersion: tls.VersionTLS12} //nolint:gosec
	if dial == nil {
		d := &net.Dialer{Timeout: 10 * time.Second}
		dial = d.Dial
	}
	raw, err := dial("tcp", addr)
	if err != nil {
		return nil, err
	}
	tc := tls.Client(raw, cfg)
	tc.SetDeadline(time.Now().Add(10 * time.Second))
	if err := tc.Handshake(); err != nil {
		raw.Close()
		return nil, err
	}
	c := &Conn{c: textproto.NewConn(tc), raw: tc, host: host, cfg: cfg, Timeout: 30 * time.Second}
	if _, _, err := c.c.ReadResponse(220); err != nil {
		c.Close()
		return nil, err
	}
	if _, _, err := c.cmd(331, "USER %s", user); err != nil {
		c.Close()
		return nil, err
	}
	if _, _, err := c.cmd(230, "PASS %s", pass); err != nil {
		c.Close()
		return nil, errors.New("The printer refused the access code.")
	}
	c.cmd(200, "PBSZ 0")
	c.cmd(200, "PROT P")
	c.cmd(200, "TYPE I")
	return c, nil
}

func (c *Conn) cmd(code int, format string, a ...any) (int, string, error) {
	c.raw.SetDeadline(time.Now().Add(c.Timeout))
	if err := c.c.PrintfLine(format, a...); err != nil {
		return 0, "", err
	}
	return c.c.ReadResponse(code)
}

func (c *Conn) Close() {
	if c.c != nil {
		c.raw.SetDeadline(time.Now().Add(2 * time.Second))
		c.c.PrintfLine("QUIT")
		c.c.Close()
	}
}

func parsePasv(msg string) (string, error) {
	i, j := strings.Index(msg, "("), strings.Index(msg, ")")
	if i < 0 || j < i {
		return "", errors.New("unexpected passive reply")
	}
	p := strings.Split(msg[i+1:j], ",")
	if len(p) != 6 {
		return "", errors.New("unexpected passive reply")
	}
	hi, e1 := strconv.Atoi(strings.TrimSpace(p[4]))
	lo, e2 := strconv.Atoi(strings.TrimSpace(p[5]))
	if e1 != nil || e2 != nil {
		return "", errors.New("unexpected passive reply")
	}
	return strconv.Itoa(hi*256 + lo), nil
}

// data opens a passive data connection. The address in the reply is ignored
// on purpose: we always connect back to the host we dialed. The connection is
// secured by secure() once the printer has accepted the command, because the
// server only starts the TLS handshake then.
func (c *Conn) data() (net.Conn, error) {
	_, msg, err := c.cmd(227, "PASV")
	if err != nil {
		return nil, err
	}
	port, err := parsePasv(msg)
	if err != nil {
		return nil, err
	}
	return net.DialTimeout("tcp", net.JoinHostPort(c.host, port), 10*time.Second)
}

func (c *Conn) secure(raw net.Conn) (net.Conn, error) {
	tc := tls.Client(raw, c.cfg)
	tc.SetDeadline(time.Now().Add(10 * time.Second))
	if err := tc.Handshake(); err != nil {
		raw.Close()
		return nil, err
	}
	return tc, nil
}

// List returns the entries of a directory.
func (c *Conn) List(dir string) ([]Entry, error) {
	raw, err := c.data()
	if err != nil {
		return nil, err
	}
	line := "LIST"
	if dir != "" {
		line += " " + dir
	}
	if _, _, err := c.cmd(150, "%s", line); err != nil {
		raw.Close()
		return nil, err
	}
	dc, err := c.secure(raw)
	if err != nil {
		return nil, err
	}
	defer dc.Close()
	dc.SetDeadline(time.Now().Add(c.Timeout))
	var out []Entry
	sc := bufio.NewScanner(dc)
	for sc.Scan() {
		if e, ok := parseLine(sc.Text()); ok {
			out = append(out, e)
		}
	}
	dc.Close()
	c.raw.SetDeadline(time.Now().Add(c.Timeout))
	c.c.ReadResponse(226)
	return out, nil
}

// parseLine reads a Unix "ls -l" line: perms links owner group size mon day time name.
func parseLine(s string) (Entry, bool) {
	f := strings.Fields(s)
	if len(f) < 9 || len(f[0]) < 1 {
		return Entry{}, false
	}
	size, _ := strconv.ParseInt(f[4], 10, 64)
	name := strings.Join(f[8:], " ")
	if name == "." || name == ".." {
		return Entry{}, false
	}
	return Entry{Name: name, Size: size, Dir: f[0][0] == 'd'}, true
}

// Store uploads a file. size lets the printer show progress; it may be -1.
func (c *Conn) Store(name string, r io.Reader) error {
	if strings.ContainsAny(name, "\r\n") {
		return errors.New("bad file name")
	}
	raw, err := c.data()
	if err != nil {
		return err
	}
	if _, _, err := c.cmd(150, "STOR %s", name); err != nil {
		raw.Close()
		return err
	}
	dc, err := c.secure(raw)
	if err != nil {
		return err
	}
	buf := make([]byte, 64<<10)
	for {
		dc.SetDeadline(time.Now().Add(c.Timeout))
		n, rerr := r.Read(buf)
		if n > 0 {
			if _, werr := dc.Write(buf[:n]); werr != nil {
				dc.Close()
				return fmt.Errorf("upload stopped: %w", werr)
			}
		}
		if rerr == io.EOF {
			break
		}
		if rerr != nil {
			dc.Close()
			return rerr
		}
	}
	if tc, ok := dc.(*tls.Conn); ok {
		tc.CloseWrite()
	}
	dc.Close()
	c.raw.SetDeadline(time.Now().Add(c.Timeout))
	if _, _, err := c.c.ReadResponse(226); err != nil {
		return fmt.Errorf("the printer did not confirm the upload: %w", err)
	}
	return nil
}

// Delete removes a file.
func (c *Conn) Delete(name string) error {
	_, _, err := c.cmd(250, "DELE %s", name)
	return err
}

// Retrieve downloads a file into w, at most max bytes (0 for no limit). It only reads from the printer.
func (c *Conn) Retrieve(name string, w io.Writer, max int64) error {
	if strings.ContainsAny(name, "\r\n") {
		return errors.New("bad file name")
	}
	raw, err := c.data()
	if err != nil {
		return err
	}
	if _, _, err := c.cmd(150, "RETR %s", name); err != nil {
		raw.Close()
		return err
	}
	dc, err := c.secure(raw)
	if err != nil {
		return err
	}
	defer dc.Close()
	buf := make([]byte, 64<<10)
	var total int64
	for {
		dc.SetDeadline(time.Now().Add(c.Timeout))
		n, rerr := dc.Read(buf)
		if n > 0 {
			total += int64(n)
			if max > 0 && total > max {
				return errors.New("the file is larger than the limit")
			}
			if _, werr := w.Write(buf[:n]); werr != nil {
				return werr
			}
		}
		if rerr == io.EOF {
			break
		}
		if rerr != nil {
			return fmt.Errorf("download stopped: %w", rerr)
		}
	}
	dc.Close()
	c.raw.SetDeadline(time.Now().Add(c.Timeout))
	if _, _, err := c.c.ReadResponse(226); err != nil {
		return fmt.Errorf("the printer did not confirm the download: %w", err)
	}
	return nil
}
