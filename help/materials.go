package help

import (
	_ "embed"
	"encoding/json"
	"strings"
	"unicode"
)

// Print tips: material-aware advice (is the door cracked open for PLA, closed for ABS, which nozzle, which plate) from
// materials.json. Every fact there comes from a Bambu Lab wiki page. The rule that picks the material and layers the
// advice is written in tools/genmaterials.py; the web app (web/tips.js) and the Tab5 (paddy_core.c) copy it, and all
// of them are tested against tab5/tests/materials.txt and materials_all.txt.

//go:embed materials.json
var materialsRaw []byte

type tipMaterial struct {
	Name     string                                `json:"name"`
	Match    []string                              `json:"match"`
	Default  map[string]json.RawMessage            `json:"default"`
	Models   map[string]map[string]json.RawMessage `json:"models"`
	Variants map[string]map[string]json.RawMessage `json:"variants"`
}

type tipFile struct {
	Order     []string                `json:"order"`
	Materials map[string]*tipMaterial `json:"materials"`
}

var tipData = func() *tipFile {
	var f tipFile
	if json.Unmarshal(materialsRaw, &f) != nil {
		return &tipFile{}
	}
	return &f
}()

// Tip is the advice for one material on one printer model. A text is "" when Bambu Lab's pages do not say.
type Tip struct {
	Key      string   `json:"key"`  // the material: pla, petg, tpu, abs, asa, pc, pa, cf-gf, pva-support
	Name     string   `json:"name"` // PLA
	Variant  string   `json:"variant,omitempty"`
	Door     string   `json:"door"`     // open, crack, closed, off or unspecified
	BedOverC int      `json:"bedOverC"` // the door advice depends on the bed: see DoorAt. 0 when it does not
	Vent     bool     `json:"vent"`     // print with fresh air
	Headline string   `json:"headline"` // one line, at most 40 characters
	Details  []string `json:"details"`  // 2 or 3 short lines
	Plate    string   `json:"plate,omitempty"`
	Nozzle   string   `json:"nozzle,omitempty"`
	Dry      string   `json:"dry,omitempty"`
	AMS      string   `json:"ams,omitempty"`
}

func tipWords(s string) []string {
	return strings.FieldsFunc(strings.ToLower(s), func(r rune) bool { return !(r < unicode.MaxASCII && (unicode.IsLetter(r) || unicode.IsDigit(r))) })
}

// wordHits: a match word hits when its parts (split on anything but letters and digits) are consecutive tokens.
func wordHits(word string, toks []string) bool {
	parts := tipWords(word)
	if len(parts) == 0 {
		return false
	}
	for i := 0; i+len(parts) <= len(toks); i++ {
		ok := true
		for k, p := range parts {
			if toks[i+k] != p {
				ok = false
				break
			}
		}
		if ok {
			return true
		}
	}
	return false
}

func anyHits(words []string, toks []string) bool {
	for _, w := range words {
		if wordHits(w, toks) {
			return true
		}
	}
	return false
}

func tipField[T any](layers []map[string]json.RawMessage, name string) (v T, ok bool) {
	for i := len(layers) - 1; i >= 0; i-- { // the last layer that has the field wins, even when it is null
		if raw, has := layers[i][name]; has {
			if string(raw) == "null" || json.Unmarshal(raw, &v) != nil {
				var zero T
				return zero, false
			}
			return v, true
		}
	}
	return v, false
}

// ResolveTip answers the advice for one filament type string ("PLA", "PETG-CF", "TPU 95A") on a printer model key (P1S, A1M ...).
// A model that is not known gets the default advice. It answers false for a type that matches no material.
func ResolveTip(filamentType, model string) (Tip, bool) {
	toks := tipWords(filamentType)
	for _, key := range tipData.Order {
		m := tipData.Materials[key]
		if m == nil || !anyHits(m.Match, toks) {
			continue
		}
		layers := []map[string]json.RawMessage{m.Default}
		variant := ""
		for _, name := range tipVariantOrder(key) { // variants are tried in the order the file writes them
			var match []string
			_ = json.Unmarshal(m.Variants[name]["match"], &match)
			if anyHits(match, toks) {
				variant = name
				layers = append(layers, m.Variants[name])
				break
			}
		}
		if ov, ok := m.Models[model]; ok {
			layers = append(layers, ov)
		}
		t := Tip{Key: key, Name: m.Name, Variant: variant}
		if d, ok := tipField[struct {
			Value    string `json:"value"`
			BedOverC int    `json:"bed_over_c"`
		}](layers, "door_lid"); ok {
			t.Door, t.BedOverC = d.Value, d.BedOverC
		}
		if t.Door == "" {
			t.Door = "unspecified"
		}
		if v, ok := tipField[struct {
			Needed bool `json:"needed"`
		}](layers, "ventilation"); ok {
			t.Vent = v.Needed
		}
		t.Headline, _ = tipField[string](layers, "headline")
		t.Details, _ = tipField[[]string](layers, "details")
		type text struct {
			Text string `json:"text"`
		}
		p, _ := tipField[text](layers, "plate")
		n, _ := tipField[text](layers, "nozzle")
		d, _ := tipField[text](layers, "dry")
		a, _ := tipField[text](layers, "ams")
		t.Plate, t.Nozzle, t.Dry, t.AMS = p.Text, n.Text, d.Text, a.Text
		return t, true
	}
	return Tip{}, false
}

// tipVariantOrder lists a material's variant names in the order the file writes them (a Go map has no order).
func tipVariantOrder(key string) []string {
	if tipVariants == nil {
		tipVariants = map[string][]string{}
		var raw struct {
			Materials map[string]struct {
				Variants json.RawMessage `json:"variants"`
			} `json:"materials"`
		}
		_ = json.Unmarshal(materialsRaw, &raw)
		for k, m := range raw.Materials {
			tipVariants[k] = objectKeys(m.Variants)
		}
	}
	return tipVariants[key]
}

var tipVariants map[string][]string

// objectKeys lists the keys of a JSON object in the order they are written.
func objectKeys(b json.RawMessage) []string {
	dec := json.NewDecoder(strings.NewReader(string(b)))
	var keys []string
	if t, err := dec.Token(); err != nil || t != json.Delim('{') {
		return nil
	}
	for dec.More() {
		t, err := dec.Token()
		if err != nil {
			return keys
		}
		keys = append(keys, t.(string))
		var skip json.RawMessage
		if dec.Decode(&skip) != nil {
			return keys
		}
	}
	return keys
}

// demand sorts the filaments of one print: a closed door first, then fresh air, then the order of the file.
func tipDemand(t Tip) [3]int {
	d := 0
	switch t.Door {
	case "closed":
		d = 2
	case "crack", "open":
		d = 1
	}
	v := 1
	if t.Vent {
		v = 0
	}
	o := len(tipData.Order)
	for i, k := range tipData.Order {
		if k == t.Key {
			o = i
		}
	}
	return [3]int{-d, v, o}
}

func tipLess(a, b [3]int) bool {
	for i := range a {
		if a[i] != b[i] {
			return a[i] < b[i]
		}
	}
	return false
}

// TipKeys lists the materials in the order of materials.json: the keys "don't show again" can name.
func TipKeys() []string { return append([]string(nil), tipData.Order...) }

// PickTip answers the advice for the most demanding of several filament types (a print can use more than one):
// closed-door materials first, then ones that need fresh air, then the order of materials.json. false when none is known.
func PickTip(types []string, model string) (Tip, bool) {
	var best Tip
	found := false
	for _, ft := range types {
		t, ok := ResolveTip(ft, model)
		if ok && (!found || tipLess(tipDemand(t), tipDemand(best))) {
			best, found = t, true
		}
	}
	return best, found
}

// DoorAt is the door advice for a bed target in C. Without a bed target (0 or less) the plain value stands. Where
// BedOverC is set, the advice holds above it: a closed door opens a crack (PETG over 70 C), and open or crack becomes
// "shut_ok" (PLA at or under 45 C: the door can stay shut).
func (t Tip) DoorAt(bedC float64) string {
	v := t.Door
	if t.BedOverC == 0 || bedC <= 0 {
		return v
	}
	if bedC > float64(t.BedOverC) {
		if v == "closed" {
			return "crack"
		}
		return v
	}
	if v == "crack" || v == "open" {
		return "shut_ok"
	}
	return v
}

// Chip is the short text for the printing screen's tip chip.
func (t Tip) Chip(bedC float64) string {
	switch t.DoorAt(bedC) {
	case "crack":
		return "Door: crack open"
	case "open":
		return "Door: open"
	case "closed":
		if t.Vent {
			return "Keep door closed, ventilate"
		}
		return "Keep door closed"
	case "shut_ok":
		return "Door can stay shut"
	}
	if t.Vent {
		return "Print in fresh air"
	}
	return t.Name + " tips"
}
