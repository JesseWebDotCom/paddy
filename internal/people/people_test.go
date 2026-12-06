package people

import (
	"strings"
	"testing"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/events"
)

func open(t *testing.T) *Store {
	s, err := Open(t.TempDir(), "https://ntfy.example.com/")
	if err != nil {
		t.Fatal(err)
	}
	return s
}

func TestCreateWithNtfyMakesATopicAndHidesIt(t *testing.T) {
	s := open(t)
	p, m, err := s.Create("Sage", "1234", "ntfy", "")
	if err != nil || m == nil || !strings.HasPrefix(m.Target, "https://ntfy.example.com/paddy-") || len(m.Target) < 40 {
		t.Fatalf("create: %+v %+v %v", p, m, err)
	}
	for _, pub := range s.List() {
		for _, label := range pub.Methods {
			if strings.Contains(label, "paddy-") {
				t.Fatalf("the secret topic leaked into the list: %q", label)
			}
		}
	}
}

func TestValidation(t *testing.T) {
	s := open(t)
	for _, c := range []struct{ name, pin, typ, target string }{
		{"", "1234", "", ""}, {"Sage", "12", "", ""}, {"Sage", "abcd", "", ""}, {"Sage", "1234", "webhook", "not a url"},
		{"Sage", "1234", "webhook", "ftp://x"}, {"Sage", "1234", "carrier-pigeon", ""},
	} {
		if _, _, err := s.Create(c.name, c.pin, c.typ, c.target); err == nil {
			t.Fatalf("accepted %+v", c)
		}
	}
	s.Create("Sage", "1234", "", "")
	if _, _, err := s.Create("sage", "5678", "", ""); err == nil {
		t.Fatal("duplicate name accepted")
	}
}

func TestSubscribeNeedsThePersonsPIN(t *testing.T) {
	s := open(t)
	p, _, _ := s.Create("Sage", "1234", "webhook", "http://192.0.2.9/hook")
	if _, err := s.Subscribe(p.ID, "0000", false, false); err != ErrPIN {
		t.Fatalf("wrong pin: %v", err)
	}
	if len(s.Targets(events.Done)) != 0 {
		t.Fatal("alerts went to someone who did not subscribe")
	}
	if _, err := s.Subscribe(p.ID, "1234", false, false); err != nil {
		t.Fatal(err)
	}
	if got := s.Targets(events.Done); len(got) != 1 || got[0].Type != "webhook" || got[0].URL != "http://192.0.2.9/hook" {
		t.Fatalf("targets: %+v", got)
	}
	s.NewPrint() // the next print starts fresh
	if len(s.Targets(events.Done)) != 0 {
		t.Fatal("the last print's subscription carried over")
	}
}

func TestAlwaysStaysAcrossPrintsAndPersists(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir, "")
	p, _, _ := s.Create("Sage", "1234", "webhook", "http://192.0.2.9/hook")
	s.Subscribe(p.ID, "1234", true, false)
	s.NewPrint()
	if len(s.Targets(events.Done)) != 1 {
		t.Fatal("always did not survive a new print")
	}
	s2, _ := Open(dir, "")
	if len(s2.Targets(events.Done)) != 1 {
		t.Fatal("always lost after a restart")
	}
	if _, err := s2.Subscribe(p.ID, "1234", false, false); err != nil {
		t.Fatalf("pin lost after restart: %v", err)
	}
}

func TestLockoutAfterFiveWrongPINs(t *testing.T) {
	s := open(t)
	now := time.Unix(1000, 0)
	s.Now = func() time.Time { return now }
	p, _, _ := s.Create("Sage", "1234", "", "")
	for i := 0; i < 5; i++ {
		s.Subscribe(p.ID, "0000", false, false)
	}
	if _, err := s.Subscribe(p.ID, "1234", false, false); err != ErrLocked {
		t.Fatalf("not locked: %v", err)
	}
	now = now.Add(61 * time.Second)
	if _, err := s.Subscribe(p.ID, "1234", false, false); err != nil {
		t.Fatalf("still locked after a minute: %v", err)
	}
}

func TestRemoveAndAddMethodNeedPIN(t *testing.T) {
	s := open(t)
	p, _, _ := s.Create("Sage", "1234", "", "")
	if _, err := s.AddMethod(p.ID, "9999", "ntfy", ""); err != ErrPIN {
		t.Fatalf("add method without pin: %v", err)
	}
	if _, err := s.AddMethod(p.ID, "1234", "ntfy", ""); err != nil {
		t.Fatal(err)
	}
	if err := s.Remove(p.ID, "9999"); err != ErrPIN {
		t.Fatalf("remove without pin: %v", err)
	}
	if err := s.Remove(p.ID, "1234"); err != nil || len(s.List()) != 0 {
		t.Fatalf("remove: %v %v", err, s.List())
	}
}

func TestMilestonesAreOptIn(t *testing.T) {
	s := open(t)
	p, _, _ := s.Create("Sage", "1234", "webhook", "http://192.0.2.9/hook")
	s.Subscribe(p.ID, "1234", false, false)
	if len(s.Targets(events.FirstLayer)) != 0 || len(s.Targets(events.Nearly)) != 0 {
		t.Fatal("milestone alerts went to someone who did not ask")
	}
	if len(s.Targets(events.Done)) != 1 || len(s.Targets(events.Cooled)) != 1 {
		t.Fatal("normal alerts missing")
	}
	s.Subscribe(p.ID, "1234", false, true)
	if len(s.Targets(events.Nearly)) != 1 {
		t.Fatal("milestones not on after asking")
	}
}

func pushSub(endpoint string) string {
	// A real P-256 point (the RFC 8291 receiver key) and a 16-byte secret.
	return `{"endpoint":"` + endpoint + `","keys":{"p256dh":"BCVxsr7N_eNgVRqvHtD0zTZsEc6-VV-JvLexhqUzORcxaOzi6-AYWXvTBHm4bjyPjs7Vd8pZGH6SRpkNtoIAiw4","auth":"BTBZMqHH6r4Tts7J_aSIgg"}}`
}

func TestPushMethodAddRemoveAndPersist(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir, "")
	p, _, _ := s.Create("Sage", "1234", "", "")
	if _, err := s.AddMethod(p.ID, "1234", "push", pushSub("https://push.example.com/a")); err == nil {
		t.Fatal("push accepted while it is not set up")
	}
	s.PushKey = "BKEY"
	if _, err := s.AddMethod(p.ID, "0000", "push", pushSub("https://push.example.com/a")); err != ErrPIN {
		t.Fatalf("wrong pin: %v", err)
	}
	if _, err := s.AddMethod(p.ID, "1234", "push", "not json"); err == nil {
		t.Fatal("garbage accepted")
	}
	m, err := s.AddMethod(p.ID, "1234", "push", pushSub("https://push.example.com/a"))
	if err != nil || m.Type != "push" {
		t.Fatalf("add: %+v %v", m, err)
	}
	s.AddMethod(p.ID, "1234", "push", pushSub("https://push.example.com/b"))
	s.AddMethod(p.ID, "1234", "push", pushSub("https://push.example.com/a")) // same phone again
	if got := len(s.List()[0].Methods); got != 2 {
		t.Fatalf("%d methods, want 2", got)
	}
	again, _ := Open(dir, "")
	if got := len(again.List()[0].Methods); got != 2 {
		t.Fatalf("after reopening: %d methods", got)
	}
	s.RemovePush(m.Target)
	ms := s.List()[0].Methods
	if len(ms) != 1 || !strings.Contains(ms[0], "push.example.com") {
		t.Fatalf("after RemovePush: %v", ms)
	}
	again, _ = Open(dir, "")
	if len(again.List()[0].Methods) != 1 {
		t.Fatal("RemovePush was not saved")
	}
}

// A person's alert address may not point at the server itself or at the link-local range (where cloud services keep secrets),
// but ordinary home addresses stay allowed: a self-hosted ntfy or Home Assistant lives there.
func TestAlertAddressesCannotPointAtThisMachine(t *testing.T) {
	s, _ := Open(t.TempDir(), "https://ntfy.example.com")
	for _, u := range []string{"http://127.0.0.1:8090/api/cmd", "http://localhost/x", "http://[::1]/x", "http://169.254.169.254/latest/meta-data",
		"http://0.0.0.0:80/x", "https://LOCALHOST./x"} {
		for _, typ := range []string{"webhook", "ntfy"} {
			if _, _, err := s.Create("Sage", "1234", typ, u); err == nil {
				t.Errorf("%s %s was accepted", typ, u)
			}
		}
	}
	for _, u := range []string{"http://192.168.1.20:8123/api/webhook/x", "http://10.0.0.5/x", "https://hooks.example.com/x", "http://homeassistant.local:8123/x"} {
		if _, _, err := s.Create("Pat"+u[len(u)-3:], "1234", "webhook", u); err != nil {
			t.Errorf("%s was refused: %v", u, err)
		}
	}
}
