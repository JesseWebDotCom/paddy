package bambu

import (
	"errors"
	"testing"

	"github.com/JesseWebDotCom/paddy/internal/certpin"
	"github.com/JesseWebDotCom/paddy/internal/certpin/certpintest"
)

// The camera connection sends the access code, so it must not go to a device that shows a different certificate.
func TestCameraRefusesAChangedCertificate(t *testing.T) {
	a1, stop1 := certpintest.Serve(t)
	defer stop1()
	a2, stop2 := certpintest.Serve(t)
	defer stop2()
	v := certpin.Open(t.TempDir()).Verify("printer:6000")
	stop := make(chan struct{})
	if err := StreamCameraVerified(a1, "code", v, stop, func([]byte) {}); err == nil || errors.Is(err, certpin.ErrChanged) {
		t.Fatalf("first contact: %v", err)
	}
	if err := StreamCameraVerified(a2, "code", v, stop, func([]byte) {}); !errors.Is(err, certpin.ErrChanged) {
		t.Fatalf("a different certificate got through: %v", err)
	}
}
