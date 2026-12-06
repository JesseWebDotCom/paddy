// Package webpush sends Web Push messages (RFC 8030) to phones and browsers
// that subscribed through the app. The payload is encrypted as RFC 8291
// describes (aes128gcm) and the request is signed with a VAPID key (RFC 8292),
// so no account with Google, Apple or Mozilla is needed. It uses only the
// standard library.
//
// Delivery needs a page served over https, a real browser and the browser
// maker's push service; this package cannot prove that part.
package webpush

import (
	"bytes"
	"crypto/aes"
	"crypto/cipher"
	"crypto/ecdh"
	"crypto/ecdsa"
	"crypto/elliptic"
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"crypto/x509"
	"encoding/base64"
	"encoding/binary"
	"encoding/json"
	"encoding/pem"
	"errors"
	"fmt"
	"io"
	"math/big"
	"net"
	"net/http"
	"net/url"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/fetch"
	"github.com/JesseWebDotCom/paddy/internal/netguard"
)

// MaxPayload is the largest message a push service must accept (RFC 8291).
const MaxPayload = 3993

// Subscription is what the browser gives the page: PushSubscription.toJSON().
type Subscription struct {
	Endpoint string `json:"endpoint"`
	Keys     struct {
		P256dh string `json:"p256dh"`
		Auth   string `json:"auth"`
	} `json:"keys"`
}

// ErrGone means the push service no longer knows this subscription (HTTP 404
// or 410), so it should be forgotten.
var ErrGone = errors.New("webpush: subscription is gone")

// StatusError is a push service answer that was not a success.
type StatusError struct {
	Code int
	Body string
}

func (e *StatusError) Error() string {
	return fmt.Sprintf("the push service answered %d %s", e.Code, strings.TrimSpace(e.Body))
}

// Is lets errors.Is(err, ErrGone) match a 404 or 410.
func (e *StatusError) Is(target error) bool {
	return target == ErrGone && (e.Code == 404 || e.Code == 410)
}

var b64 = base64.RawURLEncoding

func decode(s string) ([]byte, error) {
	return b64.DecodeString(strings.TrimRight(s, "="))
}

// ValidEndpoint accepts https addresses. Plain http is accepted only for a
// loopback host, so tests and local experiments work.
func ValidEndpoint(endpoint string) error {
	u, err := url.Parse(endpoint)
	if err != nil || u.Host == "" {
		return errors.New("That push address is not a web address.")
	}
	if u.Scheme == "https" {
		return nil
	}
	if u.Scheme == "http" {
		h := u.Hostname()
		if h == "localhost" {
			return nil
		}
		if ip := net.ParseIP(h); ip != nil && ip.IsLoopback() {
			return nil
		}
	}
	return errors.New("The push address must start with https://")
}

// ParseSubscription reads and checks the JSON a browser produced.
func ParseSubscription(s string) (Subscription, error) {
	var sub Subscription
	if err := json.Unmarshal([]byte(s), &sub); err != nil {
		return sub, errors.New("That subscription could not be read.")
	}
	if err := sub.Validate(); err != nil {
		return sub, err
	}
	return sub, nil
}

// Validate checks the endpoint and that both keys are well formed.
func (sub Subscription) Validate() error {
	if err := ValidEndpoint(sub.Endpoint); err != nil {
		return err
	}
	pub, err := decode(sub.Keys.P256dh)
	if err != nil {
		return errors.New("The subscription key is not valid.")
	}
	if _, err := ecdh.P256().NewPublicKey(pub); err != nil { // also checks the point is on the curve
		return errors.New("The subscription key is not valid.")
	}
	if a, err := decode(sub.Keys.Auth); err != nil || len(a) != 16 {
		return errors.New("The subscription secret is not valid.")
	}
	return nil
}

// Compact is the stored form of a subscription: just endpoint and keys.
func (sub Subscription) Compact() string {
	b, _ := json.Marshal(sub)
	return string(b)
}

// Sender signs and sends push messages.
type Sender struct {
	// Subject is the contact the push service may use, a mailto: or https:
	// address (RFC 8292). Some services refuse messages without one.
	Subject string
	Client  *http.Client
	Now     func() time.Time

	priv *ecdsa.PrivateKey
}

const keyFile = "vapid.pem"

// Open loads the VAPID key from dir, creating it on first use. The file is
// private to the owner (mode 0600).
func Open(dir string) (*Sender, error) {
	path := filepath.Join(dir, keyFile)
	var priv *ecdsa.PrivateKey
	if b, err := os.ReadFile(path); err == nil {
		blk, _ := pem.Decode(b)
		if blk == nil {
			return nil, fmt.Errorf("%s is not a key file. Delete it to make a new one (phones will need to turn alerts on again).", path)
		}
		k, err := x509.ParsePKCS8PrivateKey(blk.Bytes)
		if err != nil {
			return nil, fmt.Errorf("%s could not be read: %v", path, err)
		}
		ec, ok := k.(*ecdsa.PrivateKey)
		if !ok || ec.Curve != elliptic.P256() {
			return nil, fmt.Errorf("%s is not a P-256 key", path)
		}
		priv = ec
	} else if os.IsNotExist(err) {
		priv, err = ecdsa.GenerateKey(elliptic.P256(), rand.Reader)
		if err != nil {
			return nil, err
		}
		der, err := x509.MarshalPKCS8PrivateKey(priv)
		if err != nil {
			return nil, err
		}
		pemBytes := pem.EncodeToMemory(&pem.Block{Type: "PRIVATE KEY", Bytes: der})
		tmp := path + ".tmp"
		if err := os.WriteFile(tmp, pemBytes, 0o600); err != nil {
			return nil, err
		}
		if err := os.Rename(tmp, path); err != nil {
			return nil, err
		}
	} else {
		return nil, err
	}
	return newSender(priv), nil
}

// pushBlocked refuses every address that is not on the open internet, except loopback (Validate allows plain http only there).
func pushBlocked(ip net.IP) bool { return !ip.IsLoopback() && !fetch.Public(ip) }

func newSender(priv *ecdsa.PrivateKey) *Sender {
	return &Sender{
		Subject: "https://github.com/JesseWebDotCom/paddy",
		Client:  netguard.Client(pushBlocked, 10*time.Second),
		Now:     time.Now,
		priv:    priv,
	}
}

// PublicKey is the VAPID public key as an uncompressed point in base64url, the
// form PushManager.subscribe takes as applicationServerKey.
func (s *Sender) PublicKey() string {
	k, _ := s.priv.PublicKey.ECDH()
	return b64.EncodeToString(k.Bytes())
}

// Send encrypts payload for sub and posts it to the push service. ttl is how
// long the service may hold the message while the phone is unreachable.
func (s *Sender) Send(sub Subscription, payload []byte, ttl time.Duration) error {
	if err := sub.Validate(); err != nil {
		return err
	}
	salt := make([]byte, 16)
	if _, err := io.ReadFull(rand.Reader, salt); err != nil {
		return err
	}
	eph, err := ecdh.P256().GenerateKey(rand.Reader)
	if err != nil {
		return err
	}
	body, err := encrypt(sub, payload, salt, eph)
	if err != nil {
		return err
	}
	auth, err := s.vapid(sub.Endpoint)
	if err != nil {
		return err
	}
	if ttl < 0 {
		ttl = 0
	}
	req, err := http.NewRequest(http.MethodPost, sub.Endpoint, bytes.NewReader(body))
	if err != nil {
		return err
	}
	req.Header.Set("Content-Encoding", "aes128gcm")
	req.Header.Set("Content-Type", "application/octet-stream")
	req.Header.Set("TTL", strconv.Itoa(int(ttl/time.Second)))
	req.Header.Set("Authorization", auth)
	resp, err := s.Client.Do(req)
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode >= 200 && resp.StatusCode < 300 {
		io.Copy(io.Discard, io.LimitReader(resp.Body, 4096))
		return nil
	}
	msg, _ := io.ReadAll(io.LimitReader(resp.Body, 512))
	return &StatusError{Code: resp.StatusCode, Body: string(msg)}
}

// vapid builds the Authorization header (RFC 8292): an ES256 JWT for the push
// service's origin plus the public key.
func (s *Sender) vapid(endpoint string) (string, error) {
	u, err := url.Parse(endpoint)
	if err != nil {
		return "", err
	}
	now := s.Now
	if now == nil {
		now = time.Now
	}
	jwt, err := s.signJWT(u.Scheme+"://"+u.Host, now().Add(12*time.Hour))
	if err != nil {
		return "", err
	}
	return "vapid t=" + jwt + ", k=" + s.PublicKey(), nil
}

func (s *Sender) signJWT(aud string, exp time.Time) (string, error) {
	hdr, _ := json.Marshal(map[string]string{"typ": "JWT", "alg": "ES256"})
	claims, _ := json.Marshal(map[string]any{"aud": aud, "exp": exp.Unix(), "sub": s.Subject})
	in := b64.EncodeToString(hdr) + "." + b64.EncodeToString(claims)
	h := sha256.Sum256([]byte(in))
	r, sg, err := ecdsa.Sign(rand.Reader, s.priv, h[:])
	if err != nil {
		return "", err
	}
	sig := make([]byte, 64) // r and s as 32-byte big-endian numbers (JWS, RFC 7518)
	r.FillBytes(sig[:32])
	sg.FillBytes(sig[32:])
	return in + "." + b64.EncodeToString(sig), nil
}

// VerifyJWT checks an ES256 token against a public key (uncompressed point).
// The server never needs this; tests and tools do.
func VerifyJWT(token string, pub []byte) (claims map[string]any, ok bool) {
	parts := strings.Split(token, ".")
	if len(parts) != 3 {
		return nil, false
	}
	sig, err := decode(parts[2])
	if err != nil || len(sig) != 64 {
		return nil, false
	}
	pk := &ecdsa.PublicKey{Curve: elliptic.P256()}
	pk.X, pk.Y = elliptic.Unmarshal(elliptic.P256(), pub) //nolint:staticcheck // no non-deprecated way before Go 1.25
	if pk.X == nil {
		return nil, false
	}
	h := sha256.Sum256([]byte(parts[0] + "." + parts[1]))
	r := new(big.Int).SetBytes(sig[:32])
	sg := new(big.Int).SetBytes(sig[32:])
	if !ecdsa.Verify(pk, h[:], r, sg) {
		return nil, false
	}
	cb, err := decode(parts[1])
	if err != nil || json.Unmarshal(cb, &claims) != nil {
		return nil, false
	}
	return claims, true
}

// encrypt builds the aes128gcm body (RFC 8188 header plus one record) for a
// message to sub, following RFC 8291 section 3. The salt and the sender's
// ephemeral key are arguments so a test can use the RFC's fixed values.
func encrypt(sub Subscription, payload, salt []byte, eph *ecdh.PrivateKey) ([]byte, error) {
	if len(payload) > MaxPayload {
		return nil, fmt.Errorf("The alert is too long to send (%d bytes, the most is %d).", len(payload), MaxPayload)
	}
	uaPub, err := decode(sub.Keys.P256dh)
	if err != nil {
		return nil, err
	}
	authSecret, err := decode(sub.Keys.Auth)
	if err != nil {
		return nil, err
	}
	uaKey, err := ecdh.P256().NewPublicKey(uaPub)
	if err != nil {
		return nil, err
	}
	secret, err := eph.ECDH(uaKey)
	if err != nil {
		return nil, err
	}
	asPub := eph.PublicKey().Bytes()

	prkKey := hkdfExtract(authSecret, secret)
	keyInfo := append([]byte("WebPush: info\x00"), uaPub...)
	keyInfo = append(keyInfo, asPub...)
	ikm := hkdfExpand(prkKey, keyInfo, 32)

	prk := hkdfExtract(salt, ikm)
	cek := hkdfExpand(prk, []byte("Content-Encoding: aes128gcm\x00"), 16)
	nonce := hkdfExpand(prk, []byte("Content-Encoding: nonce\x00"), 12)

	blk, err := aes.NewCipher(cek)
	if err != nil {
		return nil, err
	}
	gcm, err := cipher.NewGCM(blk)
	if err != nil {
		return nil, err
	}
	plain := append(append([]byte(nil), payload...), 0x02) // last-record delimiter, no padding
	const rs = 4096
	out := make([]byte, 0, 86+len(plain)+16)
	out = append(out, salt...)
	out = binary.BigEndian.AppendUint32(out, rs)
	out = append(out, byte(len(asPub)))
	out = append(out, asPub...)
	return gcm.Seal(out, nonce, plain, nil), nil
}

// Decrypt reverses encrypt for the receiver's private key. A browser does
// this; it lives here so tests can prove a round trip.
func Decrypt(body []byte, uaPriv *ecdh.PrivateKey, authSecret []byte) ([]byte, error) {
	if len(body) < 21 {
		return nil, errors.New("short body")
	}
	salt := body[:16]
	idlen := int(body[20])
	if len(body) < 21+idlen+17 {
		return nil, errors.New("short body")
	}
	asPub := body[21 : 21+idlen]
	asKey, err := ecdh.P256().NewPublicKey(asPub)
	if err != nil {
		return nil, err
	}
	secret, err := uaPriv.ECDH(asKey)
	if err != nil {
		return nil, err
	}
	uaPub := uaPriv.PublicKey().Bytes()
	prkKey := hkdfExtract(authSecret, secret)
	keyInfo := append([]byte("WebPush: info\x00"), uaPub...)
	keyInfo = append(keyInfo, asPub...)
	ikm := hkdfExpand(prkKey, keyInfo, 32)
	prk := hkdfExtract(salt, ikm)
	cek := hkdfExpand(prk, []byte("Content-Encoding: aes128gcm\x00"), 16)
	nonce := hkdfExpand(prk, []byte("Content-Encoding: nonce\x00"), 12)
	blk, _ := aes.NewCipher(cek)
	gcm, _ := cipher.NewGCM(blk)
	plain, err := gcm.Open(nil, nonce, body[21+idlen:], nil)
	if err != nil {
		return nil, err
	}
	i := bytes.LastIndexByte(plain, 0x02)
	if i < 0 {
		return nil, errors.New("no padding delimiter")
	}
	return plain[:i], nil
}

// hkdfExtract and hkdfExpand are HKDF (RFC 5869) with SHA-256, written out
// because go.mod targets a Go release before crypto/hkdf existed.
func hkdfExtract(salt, ikm []byte) []byte {
	m := hmac.New(sha256.New, salt)
	m.Write(ikm)
	return m.Sum(nil)
}

func hkdfExpand(prk, info []byte, n int) []byte {
	var out, t []byte
	for i := byte(1); len(out) < n; i++ {
		m := hmac.New(sha256.New, prk)
		m.Write(t)
		m.Write(info)
		m.Write([]byte{i})
		t = m.Sum(nil)
		out = append(out, t...)
	}
	return out[:n]
}
