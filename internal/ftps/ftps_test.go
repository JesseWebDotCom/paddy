package ftps

import (
	"errors"

	"bufio"
	"bytes"
	"crypto/tls"
	"fmt"
	"github.com/JesseWebDotCom/paddy/internal/certpin"
	"github.com/JesseWebDotCom/paddy/internal/certpin/certpintest"
	"io"
	"net"
	"strings"
	"sync"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/tlsgen"
)

// fake is a tiny implicit-FTPS server that behaves like the printer's.
type fake struct {
	ln    net.Listener
	cfg   *tls.Config
	mu    sync.Mutex
	files map[string][]byte
	cmds  []string
	pass  string
}

func newFake(t *testing.T, pass string) *fake {
	cert, key, err := tlsgen.Ensure(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	kp, err := tls.LoadX509KeyPair(cert, key)
	if err != nil {
		t.Fatal(err)
	}
	cfg := &tls.Config{Certificates: []tls.Certificate{kp}, MaxVersion: tls.VersionTLS12}
	ln, err := tls.Listen("tcp", "127.0.0.1:0", cfg)
	if err != nil {
		t.Fatal(err)
	}
	f := &fake{ln: ln, cfg: cfg, files: map[string][]byte{"existing.gcode.3mf": []byte("old")}, pass: pass}
	go func() {
		for {
			c, err := ln.Accept()
			if err != nil {
				return
			}
			go f.serve(c)
		}
	}()
	t.Cleanup(func() { ln.Close() })
	return f
}

func (f *fake) serve(c net.Conn) {
	defer c.Close()
	r := bufio.NewReader(c)
	fmt.Fprint(c, "220 fake printer\r\n")
	var dataLn net.Listener
	for {
		line, err := r.ReadString('\n')
		if err != nil {
			return
		}
		line = strings.TrimRight(line, "\r\n")
		f.mu.Lock()
		f.cmds = append(f.cmds, line)
		f.mu.Unlock()
		verb, arg, _ := strings.Cut(line, " ")
		switch verb {
		case "USER":
			fmt.Fprint(c, "331 password please\r\n")
		case "PASS":
			if arg != f.pass {
				fmt.Fprint(c, "530 no\r\n")
				return
			}
			fmt.Fprint(c, "230 ok\r\n")
		case "PBSZ", "PROT", "TYPE":
			fmt.Fprint(c, "200 ok\r\n")
		case "PASV":
			dataLn, _ = tls.Listen("tcp4", "127.0.0.1:0", f.cfg)
			p := dataLn.Addr().(*net.TCPAddr).Port
			fmt.Fprintf(c, "227 Entering Passive Mode (10,9,9,9,%d,%d)\r\n", p/256, p%256) // the address is wrong on purpose
		case "LIST":
			fmt.Fprint(c, "150 here it comes\r\n")
			dc, _ := dataLn.Accept()
			f.mu.Lock()
			for n, b := range f.files {
				fmt.Fprintf(dc, "-rw-r--r-- 1 ftp ftp %d Dec 05 05:11 %s\r\n", len(b), n)
			}
			f.mu.Unlock()
			fmt.Fprint(dc, "drwxr-xr-x 2 ftp ftp 4096 Dec 05 05:11 cache\r\n")
			dc.Close()
			dataLn.Close()
			fmt.Fprint(c, "226 done\r\n")
		case "RETR":
			f.mu.Lock()
			b, ok := f.files[arg]
			f.mu.Unlock()
			if !ok {
				fmt.Fprint(c, "550 no such file\r\n")
				continue
			}
			fmt.Fprint(c, "150 sending\r\n")
			dc, _ := dataLn.Accept()
			dc.Write(b)
			dc.Close()
			dataLn.Close()
			fmt.Fprint(c, "226 sent\r\n")
		case "STOR":
			fmt.Fprint(c, "150 send it\r\n")
			dc, _ := dataLn.Accept()
			b, _ := io.ReadAll(dc)
			dc.Close()
			dataLn.Close()
			f.mu.Lock()
			f.files[arg] = b
			f.mu.Unlock()
			fmt.Fprint(c, "226 stored\r\n")
		case "DELE":
			f.mu.Lock()
			_, ok := f.files[arg]
			delete(f.files, arg)
			f.mu.Unlock()
			if ok {
				fmt.Fprint(c, "250 gone\r\n")
			} else {
				fmt.Fprint(c, "550 no such file\r\n")
			}
		case "QUIT":
			fmt.Fprint(c, "221 bye\r\n")
			return
		default:
			fmt.Fprint(c, "502 no\r\n")
		}
	}
}

func TestListStoreDeleteAgainstAFakePrinter(t *testing.T) {
	f := newFake(t, "12345678")
	c, err := Dial(f.ln.Addr().String(), "bblp", "12345678", nil)
	if err != nil {
		t.Fatal(err)
	}
	defer c.Close()
	es, err := c.List("")
	if err != nil {
		t.Fatal(err)
	}
	var sawFile, sawDir bool
	for _, e := range es {
		if e.Name == "existing.gcode.3mf" && e.Size == 3 && !e.Dir {
			sawFile = true
		}
		if e.Name == "cache" && e.Dir {
			sawDir = true
		}
	}
	if !sawFile || !sawDir {
		t.Fatalf("listing: %+v", es)
	}
	big := bytes.Repeat([]byte("0123456789"), 30000) // 300 KB, several chunks
	if err := c.Store("new.gcode.3mf", bytes.NewReader(big)); err != nil {
		t.Fatal(err)
	}
	f.mu.Lock()
	got := f.files["new.gcode.3mf"]
	f.mu.Unlock()
	if !bytes.Equal(got, big) {
		t.Fatalf("uploaded %d bytes, printer has %d", len(big), len(got))
	}
	if err := c.Delete("new.gcode.3mf"); err != nil {
		t.Fatal(err)
	}
	if err := c.Delete("new.gcode.3mf"); err == nil {
		t.Fatal("deleting a missing file should fail")
	}
}

func TestWrongAccessCodeSaysSo(t *testing.T) {
	f := newFake(t, "12345678")
	_, err := Dial(f.ln.Addr().String(), "bblp", "00000000", nil)
	if err == nil || !strings.Contains(err.Error(), "access code") {
		t.Fatalf("%v", err)
	}
}

func TestParsingHelpers(t *testing.T) {
	if p, err := parsePasv("Entering Passive Mode (192,0,2,40,200,17)"); err != nil || p != "51217" {
		t.Fatalf("%q %v", p, err)
	}
	if _, err := parsePasv("garbage"); err == nil {
		t.Fatal("parsed garbage")
	}
	e, ok := parseLine("-rw-r--r--    1 ftp      ftp       1048576 Dec 05 05:11 my model.gcode.3mf")
	if !ok || e.Name != "my model.gcode.3mf" || e.Size != 1048576 {
		t.Fatalf("%+v %v", e, ok)
	}
	if _, ok := parseLine("drwxr-xr-x 2 ftp ftp 4096 Dec 05 05:11 .."); ok {
		t.Fatal("kept ..")
	}
}

func TestRetrieveReadsAFileAndRespectsTheLimit(t *testing.T) {
	f := newFake(t, "12345678")
	big := bytes.Repeat([]byte("abcdefghij"), 30000)
	f.files["video.mp4"] = big
	c, err := Dial(f.ln.Addr().String(), "bblp", "12345678", nil)
	if err != nil {
		t.Fatal(err)
	}
	defer c.Close()
	var out bytes.Buffer
	if err := c.Retrieve("video.mp4", &out, 0); err != nil || !bytes.Equal(out.Bytes(), big) {
		t.Fatalf("retrieve: %v, %d bytes", err, out.Len())
	}
	if err := c.Retrieve("missing.mp4", &out, 0); err == nil {
		t.Fatal("a missing file should fail")
	}
}

func TestRetrieveStopsAtTheLimit(t *testing.T) {
	f := newFake(t, "12345678")
	f.files["video.mp4"] = bytes.Repeat([]byte("x"), 200000)
	c, err := Dial(f.ln.Addr().String(), "bblp", "12345678", nil)
	if err != nil {
		t.Fatal(err)
	}
	defer c.Close()
	if err := c.Retrieve("video.mp4", io.Discard, 1000); err == nil {
		t.Fatal("expected the limit to stop it")
	}
}

// The printer's certificate is pinned the first time: another device answering on the printer's address is refused before any
// password is sent.
func TestDialRefusesAChangedCertificate(t *testing.T) {
	a1, stop1 := certpintest.Serve(t)
	defer stop1()
	a2, stop2 := certpintest.Serve(t)
	defer stop2()
	v := certpin.Open(t.TempDir()).Verify("printer:990")
	if _, err := DialVerified(a1, "bblp", "code", nil, v); errors.Is(err, certpin.ErrChanged) || err == nil {
		t.Fatalf("first contact: %v (the handshake should pass, the fake server then hangs up)", err)
	}
	if _, err := DialVerified(a2, "bblp", "code", nil, v); !errors.Is(err, certpin.ErrChanged) {
		t.Fatalf("a different certificate got through: %v", err)
	}
}
