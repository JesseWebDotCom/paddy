package main

import (
	"net/http"
	"strings"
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

// Home Assistant commands (pause, stop, light) arrive over the broker. Without TLS and without broker rules, anyone who can
// reach the broker can send them, so the start-up log says so.
func TestHomeAssistantWithoutTLSIsWarnedAbout(t *testing.T) {
	if w := haWarning("192.0.2.9:1883", false); !strings.Contains(w, "paddy/") || !strings.Contains(w, "--ha-tls") {
		t.Errorf("no useful warning without TLS: %q", w)
	}
	if w := haWarning("192.0.2.9:8883", true); !strings.Contains(w, "paddy/") || strings.Contains(w, "--ha-tls") {
		t.Errorf("with TLS the warning should still name the rule but not ask for TLS: %q", w)
	}
}
