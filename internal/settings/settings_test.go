package settings

import "testing"

func TestDefaultsValidateAndPersist(t *testing.T) {
	dir := t.TempDir()
	s, _ := Open(dir)
	if g := s.Get(); g.Watts != 100 || g.Currency != "$" || g.Timelapse {
		t.Fatalf("defaults: %+v", g)
	}
	if err := s.Set(Values{PricePerKg: -1}); err == nil {
		t.Fatal("accepted a negative price")
	}
	if err := s.Set(Values{PricePerKg: 20, KWhPrice: 0.3, Watts: 90, Currency: "EUR", Timelapse: true}); err != nil {
		t.Fatal(err)
	}
	s2, _ := Open(dir)
	if g := s2.Get(); g.PricePerKg != 20 || !g.Timelapse || g.Currency != "EUR" {
		t.Fatalf("not saved: %+v", g)
	}
}
