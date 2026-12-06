package bambu

import (
	"errors"
	"runtime"
	"testing"
	"time"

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

// Every failed camera connection used to leave one goroutine waiting on stop for as long as the server ran.
func TestCameraReconnectsDoNotLeakGoroutines(t *testing.T) {
	addr, closeSrv := certpintest.Serve(t)
	defer closeSrv()
	stop := make(chan struct{}) // never closed, as in the real server between reconnects
	before := runtime.NumGoroutine()
	for i := 0; i < 40; i++ {
		StreamCameraVerified(addr, "code", nil, stop, func([]byte) {})
	}
	time.Sleep(100 * time.Millisecond)
	if after := runtime.NumGoroutine(); after > before+8 {
		t.Fatalf("goroutines grew from %d to %d over 40 failed connections", before, after)
	}
}
