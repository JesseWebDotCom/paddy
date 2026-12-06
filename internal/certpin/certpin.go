// Package certpin remembers the TLS certificate each printer connection showed the first time and refuses a different one later
// (trust on first use). A Bambu printer's certificate is self-signed, so there is nothing to verify it against; without this, any
// device on the network could answer as the printer, receive the access code and feed Paddy false state.
package certpin

import (
	"crypto/sha256"
	"crypto/x509"
	"encoding/hex"
	"encoding/json"
	"errors"
	"log"
	"os"
	"path/filepath"
	"sync"
)

// ErrChanged says a printer showed a different certificate than the one saved. The text is what the owner reads in the log.
var ErrChanged = errors.New("the printer's security certificate is not the one Paddy saved the first time. A factory reset or a printer firmware update can cause this; so can another device on your network answering as the printer. If you changed the printer, delete printer-certs.json in the data folder and restart Paddy")

// Pins is the saved fingerprints, one per address ("192.168.1.20:8883").
type Pins struct {
	path string
	mu   sync.Mutex
	m    map[string]string
}

// Open reads the saved fingerprints from dir. A missing or unreadable file starts empty.
func Open(dir string) *Pins {
	p := &Pins{path: filepath.Join(dir, "printer-certs.json"), m: map[string]string{}}
	if b, err := os.ReadFile(p.path); err == nil {
		json.Unmarshal(b, &p.m)
		if p.m == nil {
			p.m = map[string]string{}
		}
	}
	return p
}

// Verify returns a tls.Config.VerifyPeerCertificate function for the connection to key. The first certificate seen is saved
// (a notice goes to the log); after that only the same certificate passes. It checks the leaf certificate's SHA-256.
func (p *Pins) Verify(key string) func([][]byte, [][]*x509.Certificate) error {
	return func(raw [][]byte, _ [][]*x509.Certificate) error {
		if len(raw) == 0 {
			return errors.New("the printer showed no certificate")
		}
		sum := sha256.Sum256(raw[0])
		fp := hex.EncodeToString(sum[:])
		p.mu.Lock()
		defer p.mu.Unlock()
		if old, ok := p.m[key]; ok {
			if old != fp {
				return ErrChanged
			}
			return nil
		}
		p.m[key] = fp
		log.Printf("Saved the printer's certificate for %s (%s...). A different one will be refused from now on.", key, fp[:12])
		p.save()
		return nil
	}
}

func (p *Pins) save() { // caller holds p.mu
	b, _ := json.MarshalIndent(p.m, "", "  ")
	tmp := p.path + ".tmp"
	if os.WriteFile(tmp, b, 0o600) == nil {
		os.Rename(tmp, p.path)
	}
}
