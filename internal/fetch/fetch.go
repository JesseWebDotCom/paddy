// Package fetch downloads one model file from the internet into a temporary file, safely.
//
// It is the only place Paddy reaches out to the internet on a person's request, so it is strict:
//
//   - https only, on the standard port, with no user name in the link;
//   - only hosts the owner allows (the sites list and the hosts they use);
//   - never a private, loopback, link-local or other non-public address. The check is made on the
//     address Paddy is about to connect to, after the name is resolved, and the connection goes to
//     exactly that address, so a name that changes its answer cannot send Paddy somewhere else;
//   - every redirect is checked again, at most 5 of them;
//   - a size cap, a time limit, and the content has to look like what the file name says
//     (a real zip for .3mf, a real STL, text for .gcode), and a zip may not be a bomb.
//
// It never prints anything. The caller decides what to do with the file.
package fetch

import (
	"archive/zip"
	"bytes"
	"context"
	"crypto/tls"
	"crypto/x509"
	"errors"
	"fmt"
	"io"
	"mime"
	"net"
	"net/http"
	"net/url"
	"os"
	"path"
	"path/filepath"
	"strings"
	"time"
)

const (
	MaxBytes     = 200 << 20
	maxRedirects = 5
	maxEntries   = 5000
	maxUnpacked  = 2 << 30 // all parts of a zip added together
	maxRatio     = 400     // one big part may not claim to shrink more than this
)

// Kind is what a downloaded file turned out to be.
type Kind string

const (
	Sliced3MF Kind = "3mf"   // a .3mf (the caller still checks that it is sliced)
	STL       Kind = "stl"   // a model that has to be sliced first
	GCode     Kind = "gcode" // plain G-code, which has no printer details
)

// File is a downloaded, checked file. Call Close when done: it removes the temporary file.
type File struct {
	Name string // a clean file name with the right extension
	Kind Kind
	Size int64
	Path string
}

func (f *File) Open() (*os.File, error) { return os.Open(f.Path) }
func (f *File) Close() error            { return os.Remove(f.Path) }

// Error is a message that is safe and clear enough to show a person.
type Error struct{ Msg string }

func (e *Error) Error() string { return e.Msg }

func bad(format string, a ...any) error { return &Error{fmt.Sprintf(format, a...)} }

// Fetcher downloads files. The zero value is not usable: use New.
type Fetcher struct {
	// Hosts returns the allowed host names. A name allows itself and its subdomains.
	Hosts    func() []string
	MaxBytes int64
	Timeout  time.Duration
	TempDir  string

	// These are for tests. Leave them nil in real use.
	LookupIP func(ctx context.Context, host string) ([]net.IP, error)
	IsPublic func(ip net.IP) bool
	RootCAs  *x509.CertPool
	Port     string // default "443"
	// Transport replaces the network entirely (the demo uses it to answer with made-up files). nil in real use.
	Transport http.RoundTripper
}

func New(hosts func() []string) *Fetcher {
	return &Fetcher{Hosts: hosts, MaxBytes: MaxBytes, Timeout: 60 * time.Second}
}

// Public reports whether an address is one on the open internet.
func Public(ip net.IP) bool {
	if ip == nil || ip.IsUnspecified() || ip.IsLoopback() || ip.IsPrivate() || ip.IsLinkLocalUnicast() ||
		ip.IsLinkLocalMulticast() || ip.IsInterfaceLocalMulticast() || ip.IsMulticast() {
		return false
	}
	if v4 := ip.To4(); v4 != nil {
		switch {
		case v4[0] == 0, v4[0] >= 240: // this network, reserved, broadcast
			return false
		case v4[0] == 100 && v4[1]&0xC0 == 64: // carrier-grade NAT 100.64.0.0/10
			return false
		case v4[0] == 192 && v4[1] == 0 && v4[2] == 0: // IETF protocol assignments
			return false
		case v4[0] == 198 && (v4[1] == 18 || v4[1] == 19): // benchmarking
			return false
		case v4[0] == 192 && v4[1] == 0 && v4[2] == 2, v4[0] == 198 && v4[1] == 51 && v4[2] == 100, v4[0] == 203 && v4[1] == 0 && v4[2] == 113: // documentation
			return false
		}
		return true
	}
	// IPv6: unique local fc00::/7 is covered by IsPrivate; also refuse the documentation and
	// translation prefixes that can wrap an IPv4 address.
	if ip[0] == 0x20 && ip[1] == 0x01 && ip[2] == 0x0d && ip[3] == 0xb8 { // 2001:db8::/32
		return false
	}
	if ip[0] == 0 && ip[1] == 0 && ip[2] == 0 && ip[3] == 0 && ip[4] == 0 && ip[5] == 0 && ip[6] == 0 && ip[7] == 0 && ip[8] == 0 && ip[9] == 0 && ip[10] == 0xff && ip[11] == 0xff {
		return Public(net.IP(ip[12:])) // ::ffff:a.b.c.d
	}
	if ip[0] == 0x00 && ip[1] == 0x64 && ip[2] == 0xff && ip[3] == 0x9b { // 64:ff9b::/96 NAT64
		return false
	}
	return true
}

func (f *Fetcher) hostAllowed(host string) bool {
	host = strings.ToLower(strings.TrimSuffix(host, "."))
	for _, h := range f.Hosts() {
		h = strings.ToLower(strings.TrimSpace(h))
		if h != "" && (host == h || strings.HasSuffix(host, "."+h)) {
			return true
		}
	}
	return false
}

// CheckURL says whether a link may be fetched at all, before any connection is made.
func (f *Fetcher) CheckURL(raw string) (*url.URL, error) {
	raw = strings.TrimSpace(raw)
	if raw == "" || len(raw) > 2000 {
		return nil, bad("Paste a link to a model file.")
	}
	u, err := url.Parse(raw)
	if err != nil || u.Host == "" {
		return nil, bad("That does not look like a link.")
	}
	if u.Scheme != "https" {
		return nil, bad("Paddy only fetches links that start with https.")
	}
	if u.User != nil {
		return nil, bad("Links with a name or password in them are not allowed.")
	}
	host := u.Hostname()
	if net.ParseIP(host) != nil {
		return nil, bad("Use the name of the site, not a number address.")
	}
	port := u.Port()
	want := f.Port
	if want == "" {
		want = "443"
	}
	if port != "" && port != want {
		return nil, bad("Only the standard https port is allowed.")
	}
	if !f.hostAllowed(host) {
		return nil, bad("%s is not on your list of sites. The owner can add it in Settings.", host)
	}
	return u, nil
}

func (f *Fetcher) lookup(ctx context.Context, host string) ([]net.IP, error) {
	if f.LookupIP != nil {
		return f.LookupIP(ctx, host)
	}
	return net.DefaultResolver.LookupIP(ctx, "ip", host)
}

func (f *Fetcher) public(ip net.IP) bool {
	if f.IsPublic != nil {
		return f.IsPublic(ip)
	}
	return Public(ip)
}

func (f *Fetcher) client() *http.Client {
	port := f.Port
	if port == "" {
		port = "443"
	}
	dialer := &net.Dialer{Timeout: 15 * time.Second}
	tr := &http.Transport{
		Proxy:               nil, // never through a proxy that could reach the LAN
		TLSClientConfig:     &tls.Config{MinVersion: tls.VersionTLS12, RootCAs: f.RootCAs},
		TLSHandshakeTimeout: 15 * time.Second,
		DisableKeepAlives:   true,
		DialContext: func(ctx context.Context, network, addr string) (net.Conn, error) {
			host, p, err := net.SplitHostPort(addr)
			if err != nil {
				return nil, err
			}
			if p != port {
				return nil, bad("Only the standard https port is allowed.")
			}
			ips, err := f.lookup(ctx, host)
			if err != nil || len(ips) == 0 {
				return nil, bad("Paddy could not find %s.", host)
			}
			// Every answer must be public: one private address in the set is enough to refuse.
			for _, ip := range ips {
				if !f.public(ip) {
					return nil, bad("%s points to an address inside a network, so Paddy will not connect to it.", host)
				}
			}
			// Connect to the address that was checked, not to the name again.
			return dialer.DialContext(ctx, network, net.JoinHostPort(ips[0].String(), p))
		},
	}
	var rt http.RoundTripper = tr
	if f.Transport != nil {
		rt = f.Transport
	}
	return &http.Client{
		Transport: rt,
		Timeout:   f.Timeout,
		CheckRedirect: func(req *http.Request, via []*http.Request) error {
			if len(via) > maxRedirects {
				return bad("That link sends Paddy around too many times.")
			}
			if _, err := f.CheckURL(req.URL.String()); err != nil {
				return bad("That link sends Paddy to a place it may not go: %s", err.Error())
			}
			return nil
		},
	}
}

var okTypes = []string{"application/octet-stream", "binary/octet-stream", "application/zip", "application/x-zip-compressed", "application/x-zip",
	"application/vnd.ms-package.3dmanufacturing-3dmodel+xml", "model/3mf", "model/stl", "application/sla", "application/vnd.ms-pki.stl",
	"application/x-stl", "application/x-navistyle", "text/plain", "text/x-gcode", "application/x-gcode", "application/gcode", "application/force-download", "application/download"}

func typeOK(ct string) bool {
	if ct == "" {
		return true
	}
	mt, _, err := mime.ParseMediaType(ct)
	if err != nil {
		return false
	}
	for _, t := range okTypes {
		if mt == t {
			return true
		}
	}
	return strings.HasPrefix(mt, "model/")
}

// Download fetches a file. A page, a login form or an error page is refused with a clear message.
func (f *Fetcher) Download(ctx context.Context, raw string) (*File, error) {
	u, err := f.CheckURL(raw)
	if err != nil {
		return nil, err
	}
	ctx, cancel := context.WithTimeout(ctx, f.Timeout)
	defer cancel()
	req, err := http.NewRequestWithContext(ctx, http.MethodGet, u.String(), nil)
	if err != nil {
		return nil, bad("That does not look like a link.")
	}
	req.Header.Set("User-Agent", "Paddy (a touch screen for Bambu Lab printers)")
	req.Header.Set("Accept", "application/octet-stream, model/3mf, */*;q=0.5")
	resp, err := f.client().Do(req)
	if err != nil {
		var pe *Error
		if errors.As(err, &pe) {
			return nil, pe
		}
		if ue := (*url.Error)(nil); errors.As(err, &ue) {
			var inner *Error
			if errors.As(ue.Err, &inner) {
				return nil, inner
			}
		}
		if errors.Is(err, context.DeadlineExceeded) {
			return nil, bad("That site took too long to answer.")
		}
		return nil, bad("Paddy could not reach that link.")
	}
	defer resp.Body.Close()
	if resp.StatusCode == http.StatusUnauthorized || resp.StatusCode == http.StatusForbidden {
		return nil, bad("That site wants a login or blocks scripts. Download the file in your browser, then choose it here.")
	}
	if resp.StatusCode != http.StatusOK {
		return nil, bad("That link did not give a file (the site answered %d).", resp.StatusCode)
	}
	if ct := resp.Header.Get("Content-Type"); !typeOK(ct) {
		mt, _, _ := mime.ParseMediaType(ct)
		if mt == "text/html" || mt == "application/xhtml+xml" {
			return nil, bad("That link is a web page, not a file. Open it in your browser, download the file, then choose it here.")
		}
		return nil, bad("That link gave a %q, not a model file.", mt)
	}
	max := f.MaxBytes
	if max <= 0 {
		max = MaxBytes
	}
	if resp.ContentLength > max {
		return nil, bad("That file is larger than %d MB.", max>>20)
	}
	name := fileName(resp, u)
	tmp, err := os.CreateTemp(f.TempDir, ".fetch-*")
	if err != nil {
		return nil, bad("Paddy could not save the file.")
	}
	ok := false
	defer func() {
		if !ok {
			tmp.Close()
			os.Remove(tmp.Name())
		}
	}()
	n, err := io.Copy(tmp, io.LimitReader(resp.Body, max+1))
	if err != nil {
		if errors.Is(err, context.DeadlineExceeded) {
			return nil, bad("That site took too long to send the file.")
		}
		return nil, bad("The download stopped early. Try again.")
	}
	if n > max {
		return nil, bad("That file is larger than %d MB.", max>>20)
	}
	if err := tmp.Close(); err != nil {
		return nil, bad("Paddy could not save the file.")
	}
	kind, name, err := Sniff(tmp.Name(), n, name)
	if err != nil {
		return nil, err
	}
	ok = true
	return &File{Name: name, Kind: kind, Size: n, Path: tmp.Name()}, nil
}

func fileName(resp *http.Response, u *url.URL) string {
	if cd := resp.Header.Get("Content-Disposition"); cd != "" {
		if _, p, err := mime.ParseMediaType(cd); err == nil && p["filename"] != "" {
			return path.Base(strings.ReplaceAll(p["filename"], "\\", "/"))
		}
	}
	b := path.Base(resp.Request.URL.Path)
	if b == "." || b == "/" || b == "" {
		b = path.Base(u.Path)
	}
	if un, err := url.PathUnescape(b); err == nil {
		b = un
	}
	return b
}

// Sniff decides what the file at p is from its first bytes, and checks it is sound. name is only a hint.
func Sniff(p string, size int64, name string) (Kind, string, error) {
	fh, err := os.Open(p)
	if err != nil {
		return "", "", bad("Paddy could not read the file.")
	}
	defer fh.Close()
	head := make([]byte, 4096)
	hn, _ := io.ReadFull(fh, head)
	head = head[:hn]
	lower := strings.ToLower(name)
	switch {
	case bytes.HasPrefix(head, []byte("PK\x03\x04")):
		if err := checkZip(fh, size); err != nil {
			return "", "", err
		}
		base := strings.TrimSuffix(strings.TrimSuffix(name, filepath.Ext(name)), ".gcode")
		if !strings.HasSuffix(lower, ".3mf") {
			return "", "", bad("That is a zip file, but not a .3mf model. Choose a .gcode.3mf file.")
		}
		_ = base
		return Sliced3MF, name, nil
	case strings.HasSuffix(lower, ".stl") || looksSTL(head, size):
		if !validSTL(fh, head, size) {
			return "", "", bad("That file says it is an STL model but is not a sound one.")
		}
		if !strings.HasSuffix(lower, ".stl") {
			name += ".stl"
		}
		return STL, name, nil
	case strings.HasSuffix(lower, ".gcode"):
		if !validGCode(head) {
			return "", "", bad("That file says it is G-code but it does not look like it.")
		}
		return GCode, name, nil
	}
	return "", "", bad("Paddy can use .gcode.3mf files. This is not one (it also checks .stl and .gcode so it can tell you what to do).")
}

func looksSTL(head []byte, size int64) bool {
	return bytes.HasPrefix(bytes.TrimLeft(head, " \t\r\n"), []byte("solid")) || (size >= 84 && len(head) >= 84 && binarySTLSize(head) == size)
}

func binarySTLSize(head []byte) int64 {
	if len(head) < 84 {
		return -1
	}
	n := int64(head[80]) | int64(head[81])<<8 | int64(head[82])<<16 | int64(head[83])<<24
	return 84 + 50*n
}

func validSTL(fh *os.File, head []byte, size int64) bool {
	if size >= 84 && binarySTLSize(head) == size {
		return true
	}
	t := bytes.TrimLeft(head, " \t\r\n")
	if !bytes.HasPrefix(t, []byte("solid")) || !bytes.Contains(head, []byte("facet")) {
		return false
	}
	for _, b := range head {
		if b == 0 || (b < 9) { // binary bytes in a text file
			return false
		}
	}
	return size < 100<<20 // an ASCII STL that large is almost never real
}

func validGCode(head []byte) bool {
	if len(head) == 0 {
		return false
	}
	printable, lines, cmds := 0, 0, 0
	for _, line := range bytes.Split(head, []byte("\n")) {
		line = bytes.TrimSpace(line)
		if len(line) == 0 {
			continue
		}
		lines++
		if line[0] == ';' || ((line[0] == 'G' || line[0] == 'M' || line[0] == 'T') && len(line) > 1 && line[1] >= '0' && line[1] <= '9') {
			cmds++
		}
	}
	for _, b := range head {
		if b == '\n' || b == '\r' || b == '\t' || (b >= 32 && b < 127) {
			printable++
		}
	}
	return printable*100/len(head) >= 97 && lines > 0 && cmds*2 >= lines
}

// checkZip refuses a zip that is a bomb or that lies about what is in it.
func checkZip(r io.ReaderAt, size int64) error {
	zr, err := zip.NewReader(r, size)
	if err != nil {
		return bad("That file is damaged. Download it again.")
	}
	if len(zr.File) > maxEntries {
		return bad("That .3mf holds far too many parts.")
	}
	var total uint64
	for _, f := range zr.File {
		total += f.UncompressedSize64
		if total > maxUnpacked {
			return bad("That .3mf would unpack to more than 2 GB, so Paddy will not keep it.")
		}
		if f.UncompressedSize64 > 1<<20 && f.CompressedSize64 > 0 && f.UncompressedSize64/f.CompressedSize64 > maxRatio {
			return bad("That .3mf has a part that shrinks far more than a real one does. Paddy will not keep it.")
		}
		if strings.Contains(f.Name, "..") || strings.HasPrefix(f.Name, "/") {
			return bad("That .3mf has a part with a bad name.")
		}
	}
	return nil
}
