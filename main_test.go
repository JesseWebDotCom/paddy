package main

import (
	"net/http"
	"syscall"
	"testing"
	"time"
)

// A client that opens a connection and never finishes its headers must not hold a goroutine forever.
func TestHTTPServerHasTimeouts(t *testing.T) {
	hs := newHTTPServer(":0", http.NotFoundHandler())
	if hs.ReadHeaderTimeout <= 0 || hs.ReadHeaderTimeout > 30*time.Second {
		t.Errorf("ReadHeaderTimeout = %v, want 1 to 30 seconds", hs.ReadHeaderTimeout)
	}
	if hs.IdleTimeout <= 0 {
		t.Errorf("IdleTimeout = %v, want a limit", hs.IdleTimeout)
	}
	// The camera and event streams stay open for hours, so the server must not cut writes off.
	if hs.WriteTimeout != 0 {
		t.Errorf("WriteTimeout = %v, want 0 (streams need it open)", hs.WriteTimeout)
	}
}

// docker stop and systemd send SIGTERM; both must end the program the clean way.
func TestStopsOnTermSignal(t *testing.T) {
	found := false
	for _, s := range stopSignals {
		if s == syscall.SIGTERM {
			found = true
		}
	}
	if !found {
		t.Error("SIGTERM is not in stopSignals")
	}
}
