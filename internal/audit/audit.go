// Package audit keeps a short, readable log of who changed what on the
// printer, so a household can answer "who paused that?".
package audit

import (
	"bufio"
	"encoding/json"
	"os"
	"path/filepath"
	"sync"
	"time"
)

type Entry struct {
	At   time.Time `json:"at"`
	Who  string    `json:"who"`
	What string    `json:"what"`
}

type Log struct {
	path string
	mu   sync.Mutex
	list []Entry // newest last
	Now  func() time.Time
}

const keep = 200

// maxFile is how big audit.jsonl may get before it is rewritten with only the entries that are kept (about 1,000 lines).
const maxFile = 128 << 10

func Open(dir string) (*Log, error) {
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return nil, err
	}
	l := &Log{path: filepath.Join(dir, "audit.jsonl"), Now: time.Now}
	if f, err := os.Open(l.path); err == nil {
		defer f.Close()
		sc := bufio.NewScanner(f)
		for sc.Scan() {
			var e Entry
			if json.Unmarshal(sc.Bytes(), &e) == nil {
				l.list = append(l.list, e)
			}
		}
		if len(l.list) > keep {
			l.list = l.list[len(l.list)-keep:]
		}
		if fi, err := f.Stat(); err == nil && fi.Size() > maxFile {
			l.rewrite()
		}
	}
	return l, nil
}

// Add records one action.
func (l *Log) Add(who, what string) {
	if who == "" {
		who = "Someone"
	}
	l.mu.Lock()
	defer l.mu.Unlock()
	e := Entry{At: l.Now(), Who: who, What: what}
	l.list = append(l.list, e)
	if len(l.list) > keep {
		l.list = l.list[len(l.list)-keep:]
	}
	if f, err := os.OpenFile(l.path, os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0o600); err == nil {
		b, _ := json.Marshal(e)
		f.Write(append(b, '\n'))
		if fi, err := f.Stat(); err == nil && fi.Size() > maxFile {
			f.Close()
			l.rewrite()
		} else {
			f.Close()
		}
	}
}

// rewrite replaces the file with the entries still kept in memory. The caller holds l.mu (or is Open).
func (l *Log) rewrite() {
	var buf []byte
	for _, e := range l.list {
		b, _ := json.Marshal(e)
		buf = append(append(buf, b...), '\n')
	}
	tmp := l.path + ".tmp"
	if os.WriteFile(tmp, buf, 0o600) == nil {
		os.Rename(tmp, l.path)
	}
}

// Recent returns up to n entries, newest first.
func (l *Log) Recent(n int) []Entry {
	l.mu.Lock()
	defer l.mu.Unlock()
	out := []Entry{}
	for i := len(l.list) - 1; i >= 0 && len(out) < n; i-- {
		out = append(out, l.list[i])
	}
	return out
}
