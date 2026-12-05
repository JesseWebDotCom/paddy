package tlsgen

import (
	"crypto/tls"
	"testing"
)

func TestEnsureMakesUsableCertOnce(t *testing.T) {
	dir := t.TempDir()
	c, k, err := Ensure(dir)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := tls.LoadX509KeyPair(c, k); err != nil {
		t.Fatalf("not loadable: %v", err)
	}
	c2, _, _ := Ensure(dir) // second call reuses
	if c2 != c {
		t.Fatal("path changed")
	}
}
