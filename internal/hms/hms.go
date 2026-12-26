// Package hms turns the printer's error numbers into plain sentences. The
// messages are Bambu Lab's own English text from their public error list,
// built into the program (see tools/mkhms.py). Nothing is downloaded at run time.
package hms

import (
	"bytes"
	"compress/gzip"
	_ "embed"
	"encoding/json"
	"fmt"
	"io"
	"sync"
	"sync/atomic"
)

//go:embed errors.json.gz
var raw []byte

var (
	once   sync.Once
	tables map[string]map[string]string // "" is the general list, then only the differences per serial number prefix
	model  atomic.Value                 // the connected printer's serial number prefix
)

// SetSerial tells Lookup which printer is connected, so it says what that printer says.
func SetSerial(serial string) {
	p := ""
	if len(serial) >= 3 {
		p = upper(serial[:3])
	}
	model.Store(p)
}

func load() {
	tables = map[string]map[string]string{}
	if zr, err := gzip.NewReader(bytes.NewReader(raw)); err == nil {
		if b, err := io.ReadAll(zr); err == nil {
			json.Unmarshal(b, &tables)
		}
	}
}

// Lookup finds the message for an 8 digit error code or a 16 digit HMS code
// (upper or lower case hex, no spaces).
func Lookup(code string) (string, bool) {
	once.Do(load)
	c := upper(code)
	if p, _ := model.Load().(string); p != "" {
		if t, ok := tables[p][c]; ok {
			return t, true
		}
	}
	t, ok := tables[""][c]
	return t, ok
}

func upper(s string) string {
	b := []byte(s)
	for i, c := range b {
		if c >= 'a' && c <= 'z' {
			b[i] = c - 32
		}
	}
	return string(b)
}

// Spaced writes a code as groups of four, the way people search for it.
func Spaced(code string) string {
	out := ""
	for i := 0; i < len(code); i += 4 {
		if i > 0 {
			out += " "
		}
		j := i + 4
		if j > len(code) {
			j = len(code)
		}
		out += code[i:j]
	}
	return out
}

// ErrorCode is the 8 digit code for a print_error number.
func ErrorCode(n int) string { return fmt.Sprintf("%08X", uint32(n)) }

// HMSCode is the 16 digit code for an hms entry.
func HMSCode(attr, code uint32) string { return fmt.Sprintf("%08X%08X", attr, code) }

// Text is the sentence for a code, or a plain fallback that still shows the code.
func Text(code string) string {
	if t, ok := Lookup(code); ok {
		return t
	}
	return "The printer reported a problem (code " + Spaced(upper(code)) + "). Check the printer's screen."
}

// The printer rejecting a command (0500 0500 0001 xxxx) has two very different causes, and Paddy says which one it is.
// RefusedBusyText: the printer was starting a print and holds its temperatures until the job runs.
const RefusedBusyText = "The printer is busy starting a print and ignored that change. Try again once the print has started."

// RefusedAuthText: no job was starting, so this is the printer's own authorization check (Bambu firmware since 2025 refuses control commands that do
// not carry Bambu's signature). It is not a wrong access code. The docs say what the owner can choose; Paddy never asks for a printer setting to change.
const RefusedAuthText = "The printer's authorization check blocked a command from Paddy (a Bambu security feature, not a wrong access code). Temperature and fan changes may not work. See \"The printer did not accept\" in the Paddy troubleshooting page."

// CommandRefused reports whether a 16 digit hms code is the printer rejecting a command (0500 0500 0001 xxxx).
func CommandRefused(code string) bool {
	c := upper(code)
	return len(c) == 16 && c[:12] == "050005000001"
}
