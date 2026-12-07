// Package region works out the country Paddy runs in, from the server's own time zone, and the units people there expect: temperature, 12 or 24 hour
// clock, date order and the currency symbol for cost estimates. Each can be overridden in Settings. Length and filament weight stay millimeters and
// grams (the printing standard); ounces are an option.
package region

import (
	"fmt"
	"os"
	"sort"
	"strings"
)

// Info is the detected or chosen region.
type Info struct {
	Code   string `json:"code"`   // ISO 3166 country code, "" when nothing could tell
	Name   string `json:"name"`   // English name
	Source string `json:"source"` // "chosen", "time zone", "system time zone", "language" or "default"
}

// Units are the display units for a region.
type Units struct {
	Temp      string `json:"temp"`      // "C" or "F"
	Clock24   bool   `json:"clock24"`   // 24 hour clock
	DateOrder string `json:"dateOrder"` // "mdy" or "dmy"
	Currency  string `json:"currency"`  // a symbol such as $
}

// Fahrenheit countries: the United States and its territories, plus the Bahamas, Belize, the Cayman Islands, Palau and Liberia.
var fahrenheit = set("US", "PR", "GU", "VI", "AS", "MP", "UM", "BS", "BZ", "KY", "PW", "LR")

// 12 hour clock regions (the clock people say and write there).
var clock12 = set("US", "PR", "GU", "VI", "AS", "MP", "CA", "AU", "NZ", "IN", "PH", "PK", "BD", "EG", "SA", "CO", "MX", "MY", "JO", "IQ", "SY", "KW", "QA")

// Month-day-year regions.
var monthFirst = set("US", "PR", "GU", "VI", "AS", "MP", "UM", "BZ", "PW", "FM", "MH", "PH")

var euro = set("AT", "BE", "CY", "EE", "FI", "FR", "DE", "GR", "IE", "IT", "LV", "LT", "LU", "MT", "NL", "PT", "SK", "SI", "ES", "HR", "AD", "MC", "SM", "VA", "ME", "XK")

var currencies = map[string]string{"GB": "£", "JP": "¥", "CN": "¥", "IN": "₹", "KR": "₩", "CH": "CHF", "SE": "kr", "NO": "kr", "DK": "kr", "PL": "zł", "CZ": "Kč",
	"BR": "R$", "TR": "₺", "RU": "₽", "UA": "₴", "IL": "₪", "ZA": "R", "TH": "฿", "VN": "₫", "PH": "₱", "NG": "₦", "EG": "E£"}

func set(c ...string) map[string]bool {
	m := map[string]bool{}
	for _, x := range c {
		m[x] = true
	}
	return m
}

// For gives the units a country uses. An unknown country gets metric units, a 24 hour clock, day first and "$".
func For(code string) Units {
	u := Units{Temp: "C", Clock24: !clock12[code], DateOrder: "dmy", Currency: "$"}
	if fahrenheit[code] {
		u.Temp = "F"
	}
	if monthFirst[code] {
		u.DateOrder = "mdy"
	}
	if euro[code] {
		u.Currency = "€"
	} else if c, ok := currencies[code]; ok {
		u.Currency = c
	}
	return u
}

// Name is the English name of a country code, "" when unknown.
func Name(code string) string { return countryName[strings.ToUpper(code)] }

// FromZone is the country of an IANA zone name, "" when the zone has none (UTC, Etc/...).
func FromZone(zone string) string { return zoneCountry[strings.TrimSpace(zone)] }

// FromLang reads a country from a locale such as en_US.UTF-8 or de-DE.
func FromLang(l string) string {
	if i := strings.IndexAny(l, ".@"); i >= 0 {
		l = l[:i]
	}
	l = strings.ReplaceAll(l, "-", "_")
	if i := strings.IndexByte(l, '_'); i >= 0 && len(l) >= i+3 {
		c := strings.ToUpper(l[i+1 : i+3])
		if _, ok := countryName[c]; ok {
			return c
		}
	}
	return ""
}

// Env is where the system answers come from; tests replace it.
type Env struct {
	Getenv    func(string) string
	LocalZone func() string // the zone the machine is set to ("" if unknown), for example from the /etc/localtime link
}

// System is what the server asks for the environment; it is the real one unless a test replaces it.
var System = SystemEnv

// SystemEnv reads the real process environment and /etc/localtime.
func SystemEnv() Env {
	return Env{Getenv: os.Getenv, LocalZone: func() string {
		p, err := os.Readlink("/etc/localtime")
		if err != nil {
			return ""
		}
		if i := strings.Index(p, "zoneinfo/"); i >= 0 {
			return p[i+len("zoneinfo/"):]
		}
		return ""
	}}
}

// Detect finds the region. chosen is a country code the owner picked ("" means detect). zone is the configured time zone ("" for none), hint is the
// zone the first browser reported. After those it tries TZ and the machine's own zone, then LANG and LC_ALL.
func Detect(chosen, zone, hint string, e Env) Info {
	mk := func(c, src string) Info { return Info{Code: c, Name: Name(c), Source: src} }
	if c := strings.ToUpper(strings.TrimSpace(chosen)); c != "" && Name(c) != "" {
		return mk(c, "chosen")
	}
	if c := FromZone(zone); c != "" {
		return mk(c, "time zone")
	}
	if e.Getenv != nil {
		if c := FromZone(strings.TrimPrefix(e.Getenv("TZ"), ":")); c != "" {
			return mk(c, "system time zone")
		}
	}
	if e.LocalZone != nil {
		if c := FromZone(e.LocalZone()); c != "" {
			return mk(c, "system time zone")
		}
	}
	if c := FromZone(hint); c != "" {
		return mk(c, "time zone")
	}
	if e.Getenv != nil {
		for _, k := range []string{"LC_ALL", "LANG"} {
			if c := FromLang(e.Getenv(k)); c != "" {
				return mk(c, "language")
			}
		}
	}
	return Info{Source: "default"}
}

// Country is one entry of the list the Change option shows.
type Country struct {
	Code string `json:"code"`
	Name string `json:"name"`
}

// Countries lists every country, by name.
func Countries() []Country {
	out := make([]Country, 0, len(countryName))
	for c, n := range countryName {
		out = append(out, Country{c, n})
	}
	sort.Slice(out, func(i, j int) bool { return out[i].Name < out[j].Name })
	return out
}

// TempText writes a temperature given in degrees C with its unit in the unit asked for: "72°C" or "162°F".
func TempText(unit string, c float64) string {
	if unit == "F" {
		return fmt.Sprintf("%.0f°F", c*9/5+32)
	}
	return fmt.Sprintf("%.0f°C", c)
}

// DeltaText writes a difference of degrees C ("65 above target") in the unit asked for, which scales by 9/5 and adds nothing.
func DeltaText(unit string, c float64) string {
	if unit == "F" {
		return fmt.Sprintf("%.0f°F", c*9/5)
	}
	return fmt.Sprintf("%.0f°C", c)
}
