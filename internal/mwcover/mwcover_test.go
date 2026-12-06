package mwcover

import (
	"context"
	"fmt"
	"net/http"
	"net/http/httptest"
	"sync/atomic"
	"testing"
)

func TestOnlyDigitsAndOnlyMakerWorldHosts(t *testing.T) {
	var hits int32
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		atomic.AddInt32(&hits, 1)
		fmt.Fprint(w, `{"coverUrl":"https://evil.example.com/x.png"}`)
	}))
	defer srv.Close()
	old := APIBase
	APIBase = srv.URL + "/d/"
	defer func() { APIBase = old }()
	f := &Fetcher{Dir: t.TempDir()}
	if _, err := f.Get(context.Background(), "../etc/passwd"); err == nil {
		t.Fatal("an id that is not a number must be refused")
	}
	if atomic.LoadInt32(&hits) != 0 {
		t.Fatal("a bad id must not reach the network")
	}
	if _, err := f.Get(context.Background(), "5"); err != ErrNone {
		t.Fatalf("a cover on another host is refused as no cover, got %v", err)
	}
	if n := atomic.LoadInt32(&hits); n != 1 {
		t.Fatalf("one look at the design record, none at the other host: %d", n)
	}
	if _, err := f.Get(context.Background(), "5"); err != ErrNone || atomic.LoadInt32(&hits) != 1 {
		t.Fatal("the miss is remembered")
	}
}
