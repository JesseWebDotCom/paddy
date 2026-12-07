package region

import "testing"

func env(m map[string]string, local string) Env {
	return Env{Getenv: func(k string) string { return m[k] }, LocalZone: func() string { return local }}
}

func TestUnitsByCountry(t *testing.T) {
	for _, z := range []string{"America/New_York", "America/Chicago", "America/Los_Angeles", "Pacific/Honolulu", "America/Puerto_Rico", "Pacific/Guam"} {
		c := FromZone(z)
		u := For(c)
		if u.Temp != "F" || u.Clock24 || u.DateOrder != "mdy" {
			t.Fatalf("%s (%s): %+v", z, c, u)
		}
	}
	if u := For(FromZone("Europe/Berlin")); u.Temp != "C" || !u.Clock24 || u.DateOrder != "dmy" || u.Currency != "€" {
		t.Fatalf("Berlin: %+v", u)
	}
	if u := For(FromZone("Asia/Kolkata")); u.Temp != "C" || u.Clock24 || u.Currency != "₹" {
		t.Fatalf("Kolkata: %+v", u)
	}
	if u := For(FromZone("America/Toronto")); u.Temp != "C" || u.Clock24 {
		t.Fatalf("Toronto is metric with a 12 hour clock: %+v", u)
	}
	for _, c := range []string{"BS", "BZ", "KY", "PW", "LR"} {
		if For(c).Temp != "F" {
			t.Fatalf("%s uses Fahrenheit", c)
		}
	}
	if u := For(""); u.Temp != "C" || !u.Clock24 {
		t.Fatalf("unknown: %+v", u)
	}
}

func TestDetectOrder(t *testing.T) {
	// the configured zone first, then the system, then the language; a chosen country beats all
	if i := Detect("", "America/New_York", "", env(map[string]string{"TZ": "Europe/Berlin"}, "")); i.Code != "US" || i.Source != "time zone" || i.Name != "United States" {
		t.Fatalf("%+v", i)
	}
	if i := Detect("", "", "", env(map[string]string{"TZ": "Europe/Berlin"}, "America/New_York")); i.Code != "DE" || i.Source != "system time zone" {
		t.Fatalf("%+v", i)
	}
	if i := Detect("", "", "", env(nil, "Asia/Kolkata")); i.Code != "IN" {
		t.Fatalf("%+v", i)
	}
	if i := Detect("", "", "", env(map[string]string{"LANG": "fr_CA.UTF-8"}, "")); i.Code != "CA" || i.Source != "language" {
		t.Fatalf("%+v", i)
	}
	if i := Detect("jp", "America/New_York", "", env(nil, "")); i.Code != "JP" || i.Source != "chosen" {
		t.Fatalf("%+v", i)
	}
	if i := Detect("", "UTC", "", env(nil, "")); i.Code != "" || i.Source != "default" {
		t.Fatalf("%+v", i)
	}
	if i := Detect("", "", "Europe/Paris", env(nil, "")); i.Code != "FR" {
		t.Fatalf("the browser's zone is used after the machine's: %+v", i)
	}
}

func TestCountriesAndAliases(t *testing.T) {
	cs := Countries()
	if len(cs) < 200 || Name("US") != "United States" || FromZone("US/Eastern") != "US" || FromZone("Asia/Calcutta") != "IN" {
		t.Fatal("country table")
	}
}
