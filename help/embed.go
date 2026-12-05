package help

import (
	_ "embed"
	"encoding/json"
)

//go:embed lessons.json
var raw []byte

// Site is a place to find a model. The list is written once, in lessons.json, so the web app,
// the server and the Tab5 agree.
type Site struct {
	Name  string   `json:"name"`
	URL   string   `json:"url"`
	Hosts []string `json:"hosts,omitempty"` // hosts Paddy may fetch files from for this site
	Note  string   `json:"note,omitempty"`
}

// DefaultSites is the standard list of model sites.
func DefaultSites() []Site {
	var d struct {
		Find struct {
			Sites []Site `json:"sites"`
		} `json:"find"`
	}
	if json.Unmarshal(raw, &d) != nil {
		return nil
	}
	return d.Find.Sites
}
