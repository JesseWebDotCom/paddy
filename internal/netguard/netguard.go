// Package netguard stops the server from being used to reach addresses it should not: the machine itself, the link-local range
// where cloud services keep their secrets, and (for push services) the home network. The check runs when the connection is made,
// on the address that was actually resolved, so a name that points somewhere else a moment later is caught too.
package netguard

import (
	"errors"
	"net"
	"net/http"
	"strings"
	"syscall"
	"time"
)

// Local reports addresses that are never a place to send an alert: this machine, link-local (including 169.254.169.254), the
// unspecified address and multicast. Ordinary home addresses (192.168.x.x, 10.x.x.x) are allowed, because a self-hosted ntfy
// or Home Assistant lives there.
func Local(ip net.IP) bool {
	return ip == nil || ip.IsLoopback() || ip.IsUnspecified() || ip.IsLinkLocalUnicast() || ip.IsLinkLocalMulticast() ||
		ip.IsInterfaceLocalMulticast() || ip.IsMulticast()
}

// ErrBlocked is what a refused connection returns. Callers show their own fixed sentence, never this text.
var ErrBlocked = errors.New("address not allowed")

// Client returns an HTTP client whose connections are refused when blocked(ip) is true for the address being dialed.
// It does not use a proxy from the environment.
func Client(blocked func(net.IP) bool, timeout time.Duration) *http.Client {
	d := &net.Dialer{Timeout: 10 * time.Second, Control: func(network, address string, _ syscall.RawConn) error {
		host, _, err := net.SplitHostPort(address)
		if err != nil {
			return ErrBlocked
		}
		if blocked(net.ParseIP(host)) {
			return ErrBlocked
		}
		return nil
	}}
	tr := &http.Transport{DialContext: d.DialContext, TLSHandshakeTimeout: 10 * time.Second, MaxIdleConns: 4, IdleConnTimeout: 30 * time.Second}
	return &http.Client{Transport: tr, Timeout: timeout}
}

// BlockedHost is the same rule for a host typed into a form, so a person gets a clear message at once instead of a failed
// test later. A name that is not an address is let through here; the dial-time check handles what it resolves to.
func BlockedHost(host string, blocked func(net.IP) bool) bool {
	host = strings.ToLower(strings.Trim(strings.TrimSuffix(host, "."), "[]"))
	if host == "localhost" || strings.HasSuffix(host, ".localhost") {
		return true
	}
	if ip := net.ParseIP(host); ip != nil {
		return blocked(ip)
	}
	return false
}
