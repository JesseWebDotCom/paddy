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
)

//go:embed errors.json.gz
var raw []byte

var (
	once  sync.Once
	table map[string]string
)

func load() {
	table = map[string]string{}
	if zr, err := gzip.NewReader(bytes.NewReader(raw)); err == nil {
		if b, err := io.ReadAll(zr); err == nil {
			json.Unmarshal(b, &table)
		}
	}
}

// Lookup finds the message for an 8 digit error code or a 16 digit HMS code
// (upper or lower case hex, no spaces).
func Lookup(code string) (string, bool) {
	once.Do(load)
	t, ok := table[upper(code)]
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

// RefusedText replaces the printer's "MQTT Command verification failed" wording, which tells people to
// update Studio, with what Paddy's owner can actually do.
const RefusedText = "The printer refused a command from Paddy. On the printer, turn on LAN Only Mode and Developer Mode (Settings, WLAN), then check the access code in Settings, Printer."

// CommandRefused reports whether a 16 digit hms code is the printer rejecting a command (0500 0500 0001 xxxx).
func CommandRefused(code string) bool {
	c := upper(code)
	return len(c) == 16 && c[:12] == "050005000001"
}
