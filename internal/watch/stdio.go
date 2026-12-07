package watch

import (
	"bufio"
	"bytes"
	"io"
	"net/http"
	"strings"
	"time"
)

// ServeStdio is `paddy mcp`: it reads one JSON-RPC message per line from in, sends each to a running Paddy's /mcp address with the token,
// and writes each answer as one line to out. A message that needs no answer (a notification) writes nothing.
func ServeStdio(in io.Reader, out io.Writer, base, token string, hc *http.Client) error {
	if hc == nil {
		hc = &http.Client{Timeout: 5 * time.Minute}
	}
	endpoint := strings.TrimRight(base, "/") + "/mcp"
	sc := bufio.NewScanner(in)
	sc.Buffer(make([]byte, 1<<20), 8<<20)
	for sc.Scan() {
		line := bytes.TrimSpace(sc.Bytes())
		if len(line) == 0 {
			continue
		}
		req, err := http.NewRequest("POST", endpoint, bytes.NewReader(line))
		if err != nil {
			return err
		}
		req.Header.Set("Content-Type", "application/json")
		req.Header.Set("Accept", "application/json")
		req.Header.Set("Authorization", "Bearer "+token)
		resp, err := hc.Do(req)
		if err != nil {
			out.Write([]byte(`{"jsonrpc":"2.0","id":null,"error":{"code":-32000,"message":"Could not reach Paddy at ` + strings.ReplaceAll(base, `"`, "") + `."}}` + "\n"))
			continue
		}
		b, _ := io.ReadAll(io.LimitReader(resp.Body, 16<<20))
		resp.Body.Close()
		if resp.StatusCode == 202 || len(bytes.TrimSpace(b)) == 0 {
			continue
		}
		if resp.StatusCode == 401 {
			out.Write([]byte(`{"jsonrpc":"2.0","id":null,"error":{"code":-32001,"message":"Paddy refused the token. Copy it again from Settings, Print watch."}}` + "\n"))
			continue
		}
		out.Write(append(bytes.ReplaceAll(bytes.TrimSpace(b), []byte("\n"), []byte(" ")), '\n'))
	}
	return sc.Err()
}
