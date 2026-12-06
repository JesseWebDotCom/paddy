package help

import (
	_ "embed"
	"log"
	"strings"
	"sync"
	"unicode"
)

//go:embed jobnames.txt
var jobnamesRaw string

type jobName struct {
	words  []string
	prefix bool
	name   string
}

var jobTable = func() []jobName {
	var t []jobName
	for _, ln := range strings.Split(jobnamesRaw, "\n") {
		ln = strings.TrimSpace(ln)
		if ln == "" || strings.HasPrefix(ln, "#") {
			continue
		}
		p, n, ok := strings.Cut(ln, "|")
		if !ok {
			continue
		}
		p = strings.ToLower(strings.TrimSpace(p))
		pre := strings.HasSuffix(p, "*")
		t = append(t, jobName{words: strings.Fields(strings.TrimSuffix(p, "*")), prefix: pre, name: strings.TrimSpace(n)})
	}
	return t
}()

func jobWords(s string) []string {
	return strings.Fields(strings.Map(func(r rune) rune {
		if unicode.IsLetter(r) || unicode.IsDigit(r) {
			return unicode.ToLower(r)
		}
		return ' '
	}, s))
}

// PlainJobName answers the plain name of one of the printer's own jobs (the same table the web app and the Tab5 use).
func PlainJobName(job string) (string, bool) {
	w := jobWords(job)
	for _, e := range jobTable {
		for i := 0; i+len(e.words) <= len(w); i++ {
			ok := true
			for k, x := range e.words {
				if k == len(e.words)-1 && e.prefix {
					ok = ok && strings.HasPrefix(w[i+k], x)
				} else {
					ok = ok && w[i+k] == x
				}
			}
			if ok {
				return e.name, true
			}
		}
	}
	return "", false
}

var jobHints = []string{"cali", "level", "vibrat", "clean", "flow", "auto", "purge", "load", "unload", "resonan", "wipe", "advance"}

// LooksInternal says whether a job name looks like one of the printer's own (no spaces, lower case, words joined by _ or -, a telltale word)
// but is not in the table, so it would show up humanized.
func LooksInternal(job string) bool {
	if job == "" || strings.ContainsAny(job, " ") || !strings.ContainsAny(job, "_-") || job != strings.ToLower(job) {
		return false
	}
	if _, ok := PlainJobName(job); ok {
		return false
	}
	for _, w := range jobWords(job) {
		for _, h := range jobHints {
			if strings.HasPrefix(w, h) {
				return true
			}
		}
	}
	return false
}

var (
	jobSeenMu sync.Mutex
	jobSeen   = map[string]bool{}
)

// NoteJob writes unknown, internal-looking job names to the log once, so new ones get added to jobnames.txt.
func NoteJob(job string) {
	if !LooksInternal(job) {
		return
	}
	jobSeenMu.Lock()
	defer jobSeenMu.Unlock()
	if jobSeen[job] || len(jobSeen) > 200 {
		return
	}
	jobSeen[job] = true
	log.Printf("unknown printer job name %q: add it to help/jobnames.txt so it shows a plain name", job)
}
