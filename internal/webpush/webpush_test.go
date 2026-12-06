package webpush

import (
	"crypto/ecdh"
	"encoding/base64"
	"errors"
	"io"
	"net"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
	"time"
)

func unb64(t *testing.T, s string) []byte {
	t.Helper()
	b, err := base64.RawURLEncoding.DecodeString(strings.Join(strings.Fields(s), ""))
	if err != nil {
		t.Fatal(err)
	}
	return b
}

// The values below are copied from RFC 8291 section 5 and Appendix A.
const (
	rfcPlain    = "When I grow up, I want to be a watermelon"
	rfcAuth     = "BTBZMqHH6r4Tts7J_aSIgg"
	rfcUAPriv   = "q1dXpw3UpT5VOmu_cf_v6ih07Aems3njxI-JWgLcM94"
	rfcUAPub    = "BCVxsr7N_eNgVRqvHtD0zTZsEc6-VV-JvLexhqUzORcxaOzi6-AYWXvTBHm4bjyPjs7Vd8pZGH6SRpkNtoIAiw4"
	rfcASPriv   = "yfWPiYE-n46HLnH0KqZOF1fJJU3MYrct3AELtAQ-oRw"
	rfcSalt     = "DGv6ra1nlYgDCS1FRnbzlw"
	rfcExpected = `DGv6ra1nlYgDCS1FRnbzlwAAEABBBP4z9KsN6nGRTbVYI_c7VJSPQTBtkgcy27ml
   mlMoZIIgDll6e3vCYLocInmYWAmS6TlzAC8wEqKK6PBru3jl7A_yl95bQpu6cVPT
   pK4Mqgkf1CXztLVBSt2Ks3oZwbuwXPXLWyouBWLVWGNWQexSgSxsj_Qulcy4a-fN`
)

func TestEncryptMatchesRFC8291AppendixA(t *testing.T) {
	var sub Subscription
	sub.Endpoint = "https://push.example.net/push/JzLQ3raZJfFBR0aqvOMsLrt54w4rJUsV"
	sub.Keys.P256dh = rfcUAPub
	sub.Keys.Auth = rfcAuth
	eph, err := ecdh.P256().NewPrivateKey(unb64(t, rfcASPriv))
	if err != nil {
		t.Fatal(err)
	}
	got, err := encrypt(sub, []byte(rfcPlain), unb64(t, rfcSalt), eph)
	if err != nil {
		t.Fatal(err)
	}
	want := unb64(t, rfcExpected)
	// The RFC's sample request says Content-Length 145, but its own header
	// (86 bytes) plus 42 bytes of plaintext and a 16-byte tag is 144.
	if len(want) != 144 {
		t.Fatalf("test vector is %d bytes, want 144", len(want))
	}
	if string(got) != string(want) {
		t.Fatalf("body differs from the RFC example\n got %x\nwant %x", got, want)
	}
	// The receiver's side of the RFC example decrypts it back.
	ua, err := ecdh.P256().NewPrivateKey(unb64(t, rfcUAPriv))
	if err != nil {
		t.Fatal(err)
	}
	plain, err := Decrypt(got, ua, unb64(t, rfcAuth))
	if err != nil || string(plain) != rfcPlain {
		t.Fatalf("decrypt: %q %v", plain, err)
	}
}

func TestHKDFIntermediateValuesMatchRFC(t *testing.T) {
	secret := unb64(t, "kyrL1jIIOHEzg3sM2ZWRHDRB62YACZhhSlknJ672kSs")
	prkKey := hkdfExtract(unb64(t, rfcAuth), secret)
	if got, want := b64.EncodeToString(prkKey), "Snr3JMxaHVDXHWJn5wdC52WjpCtd2EIEGBykDcZW32k"; got != want {
		t.Fatalf("PRK_key %s want %s", got, want)
	}
	asPub, _ := ecdh.P256().NewPrivateKey(unb64(t, rfcASPriv))
	keyInfo := append([]byte("WebPush: info\x00"), unb64(t, rfcUAPub)...)
	keyInfo = append(keyInfo, asPub.PublicKey().Bytes()...)
	ikm := hkdfExpand(prkKey, keyInfo, 32)
	if got, want := b64.EncodeToString(ikm), "S4lYMb_L0FxCeq0WhDx813KgSYqU26kOyzWUdsXYyrg"; got != want {
		t.Fatalf("IKM %s want %s", got, want)
	}
	prk := hkdfExtract(unb64(t, rfcSalt), ikm)
	if got, want := b64.EncodeToString(prk), "09_eUZGrsvxChDCGRCdkLiDXrReGOEVeSCdCcPBSJSc"; got != want {
		t.Fatalf("PRK %s want %s", got, want)
	}
	if got, want := b64.EncodeToString(hkdfExpand(prk, []byte("Content-Encoding: aes128gcm\x00"), 16)), "oIhVW04MRdy2XN9CiKLxTg"; got != want {
		t.Fatalf("CEK %s want %s", got, want)
	}
	if got, want := b64.EncodeToString(hkdfExpand(prk, []byte("Content-Encoding: nonce\x00"), 12)), "4h_95klXJ5E_qnoN"; got != want {
		t.Fatalf("nonce %s want %s", got, want)
	}
}

func TestPayloadTooLong(t *testing.T) {
	var sub Subscription
	sub.Endpoint = "https://push.example.net/x"
	sub.Keys.P256dh, sub.Keys.Auth = rfcUAPub, rfcAuth
	eph, _ := ecdh.P256().NewPrivateKey(unb64(t, rfcASPriv))
	if _, err := encrypt(sub, make([]byte, MaxPayload+1), make([]byte, 16), eph); err == nil {
		t.Fatal("expected an error for an oversize payload")
	}
}

func TestKeyCreatedOnceAndPrivate(t *testing.T) {
	dir := t.TempDir()
	a, err := Open(dir)
	if err != nil {
		t.Fatal(err)
	}
	fi, err := os.Stat(filepath.Join(dir, keyFile))
	if err != nil {
		t.Fatal(err)
	}
	if runtime.GOOS != "windows" && fi.Mode().Perm() != 0o600 {
		t.Fatalf("key file mode %v, want 0600", fi.Mode().Perm())
	}
	pk := unb64(t, a.PublicKey())
	if len(pk) != 65 || pk[0] != 4 {
		t.Fatalf("public key is %d bytes starting %d, want a 65-byte uncompressed point", len(pk), pk[0])
	}
	b, err := Open(dir)
	if err != nil {
		t.Fatal(err)
	}
	if a.PublicKey() != b.PublicKey() {
		t.Fatal("the key changed on the second start")
	}
	os.WriteFile(filepath.Join(dir, keyFile), []byte("junk"), 0o600)
	if _, err := Open(dir); err == nil {
		t.Fatal("expected an error for a damaged key file")
	}
}

func subFor(t *testing.T, endpoint string) (Subscription, *ecdh.PrivateKey, []byte) {
	t.Helper()
	ua, _ := ecdh.P256().NewPrivateKey(unb64(t, rfcUAPriv))
	var sub Subscription
	sub.Endpoint = endpoint
	sub.Keys.P256dh = rfcUAPub
	sub.Keys.Auth = rfcAuth
	return sub, ua, unb64(t, rfcAuth)
}

func TestSendPostsEncryptedSignedRequest(t *testing.T) {
	type got struct {
		hdr  http.Header
		body []byte
		path string
	}
	ch := make(chan got, 1)
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		b, _ := io.ReadAll(r.Body)
		ch <- got{r.Header.Clone(), b, r.URL.Path}
		w.WriteHeader(201)
	}))
	defer srv.Close()

	s, err := Open(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	s.Subject = "mailto:owner@example.com"
	sub, ua, auth := subFor(t, srv.URL+"/push/abc")
	if err := s.Send(sub, []byte(`{"title":"Paddy","body":"Done"}`), 90*time.Second); err != nil {
		t.Fatal(err)
	}
	g := <-ch
	if g.path != "/push/abc" {
		t.Fatalf("path %s", g.path)
	}
	if g.hdr.Get("Content-Encoding") != "aes128gcm" || g.hdr.Get("TTL") != "90" {
		t.Fatalf("headers %v", g.hdr)
	}
	plain, err := Decrypt(g.body, ua, auth)
	if err != nil || string(plain) != `{"title":"Paddy","body":"Done"}` {
		t.Fatalf("receiver got %q, %v", plain, err)
	}
	// The VAPID header: "vapid t=<jwt>, k=<key>"; the signature must verify
	// with the public key it carries and the audience must be the endpoint origin.
	a := g.hdr.Get("Authorization")
	if !strings.HasPrefix(a, "vapid t=") {
		t.Fatalf("Authorization %q", a)
	}
	tok, key, ok := strings.Cut(strings.TrimPrefix(a, "vapid t="), ", k=")
	if !ok || key != s.PublicKey() {
		t.Fatalf("Authorization %q", a)
	}
	claims, ok := VerifyJWT(tok, unb64(t, key))
	if !ok {
		t.Fatal("the JWT signature did not verify")
	}
	if claims["aud"] != srv.URL || claims["sub"] != "mailto:owner@example.com" {
		t.Fatalf("claims %v", claims)
	}
	exp, _ := claims["exp"].(float64)
	if d := time.Until(time.Unix(int64(exp), 0)); d < time.Hour || d > 24*time.Hour {
		t.Fatalf("exp is %v away, RFC 8292 wants at most 24 hours", d)
	}
	// A token signed by another key must not verify.
	other, _ := Open(t.TempDir())
	if _, ok := VerifyJWT(tok, unb64(t, other.PublicKey())); ok {
		t.Fatal("the JWT verified against the wrong key")
	}
	// A tampered token must not verify.
	parts := strings.Split(tok, ".")
	if _, ok := VerifyJWT(parts[0]+"."+parts[1]+"x."+parts[2], unb64(t, key)); ok {
		t.Fatal("a tampered JWT verified")
	}
}

func TestSendGoneAndErrors(t *testing.T) {
	code := 410
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.WriteHeader(code)
		w.Write([]byte("expired"))
	}))
	defer srv.Close()
	s, _ := Open(t.TempDir())
	sub, _, _ := subFor(t, srv.URL)
	for _, c := range []int{404, 410} {
		code = c
		if err := s.Send(sub, []byte("x"), time.Minute); !errors.Is(err, ErrGone) {
			t.Fatalf("%d: %v, want ErrGone", c, err)
		}
	}
	code = 500
	err := s.Send(sub, []byte("x"), time.Minute)
	var se *StatusError
	if !errors.As(err, &se) || se.Code != 500 || errors.Is(err, ErrGone) {
		t.Fatalf("500: %v", err)
	}
}

func TestSubscriptionValidation(t *testing.T) {
	good := `{"endpoint":"https://fcm.googleapis.com/fcm/send/abc","keys":{"p256dh":"` + rfcUAPub + `","auth":"` + rfcAuth + `"}}`
	if _, err := ParseSubscription(good); err != nil {
		t.Fatal(err)
	}
	bad := map[string]string{
		"not json":   `nope`,
		"http":       `{"endpoint":"http://push.example.com/x","keys":{"p256dh":"` + rfcUAPub + `","auth":"` + rfcAuth + `"}}`,
		"bad key":    `{"endpoint":"https://a.example.com/x","keys":{"p256dh":"AAAA","auth":"` + rfcAuth + `"}}`,
		"bad auth":   `{"endpoint":"https://a.example.com/x","keys":{"p256dh":"` + rfcUAPub + `","auth":"AAAA"}}`,
		"no endpint": `{"keys":{"p256dh":"` + rfcUAPub + `","auth":"` + rfcAuth + `"}}`,
	}
	for name, s := range bad {
		if _, err := ParseSubscription(s); err == nil {
			t.Errorf("%s: expected an error", name)
		}
	}
	if err := ValidEndpoint("http://127.0.0.1:9/x"); err != nil {
		t.Errorf("loopback http should be allowed: %v", err)
	}
}

// A push service is on the open internet. The sender must not be steerable at the home network or the link-local range
// through a subscription address. Loopback stays allowed because Validate only lets plain http through for loopback (tests).
func TestPushSenderRefusesHomeNetworkAddresses(t *testing.T) {
	for ip, want := range map[string]bool{"10.0.0.1": true, "192.168.1.1": true, "169.254.169.254": true, "172.16.0.9": true,
		"127.0.0.1": false, "8.8.8.8": false, "2606:4700::1111": false} {
		if got := pushBlocked(net.ParseIP(ip)); got != want {
			t.Errorf("pushBlocked(%s) = %v, want %v", ip, got, want)
		}
	}
}
