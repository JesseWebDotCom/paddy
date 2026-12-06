package netguard

import (
	"net"
	"net/http"
	"net/http/httptest"
	"testing"
)

func TestLocal(t *testing.T) {
	for ip, want := range map[string]bool{
		"127.0.0.1": true, "::1": true, "169.254.169.254": true, "fe80::1": true, "0.0.0.0": true, "224.0.0.1": true,
		"192.168.1.20": false, "10.0.0.5": false, "8.8.8.8": false, "::ffff:127.0.0.1": true,
	} {
		if got := Local(net.ParseIP(ip)); got != want {
			t.Errorf("Local(%s) = %v, want %v", ip, got, want)
		}
	}
}

func TestClientRefusesWhatTheRuleBlocks(t *testing.T) {
	hit := false
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { hit = true }))
	defer srv.Close()
	c := Client(Local, 0)
	if _, err := c.Get(srv.URL); err == nil || hit {
		t.Fatalf("a loopback address was reached (err=%v hit=%v)", err, hit)
	}
	// A rule that allows loopback lets it through.
	c = Client(func(net.IP) bool { return false }, 0)
	resp, err := c.Get(srv.URL)
	if err != nil || !hit {
		t.Fatalf("an allowed address was refused: %v", err)
	}
	resp.Body.Close()
}

func TestBlockedHostNames(t *testing.T) {
	for host, want := range map[string]bool{"localhost": true, "LOCALHOST.": true, "127.0.0.1": true, "169.254.169.254": true,
		"[::1]": true, "192.168.1.5": false, "homeassistant.local": false, "example.com": false} {
		if got := BlockedHost(host, Local); got != want {
			t.Errorf("BlockedHost(%q) = %v, want %v", host, got, want)
		}
	}
}
