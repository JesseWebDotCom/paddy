package server

import (
	"encoding/base64"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"strings"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/watch"
)

// MCP: Paddy speaks the Model Context Protocol (streamable HTTP, JSON answers) at /mcp, so an AI program such as Claude Desktop or Claude
// Code can look at the printer and the camera, and post its own verdict about a print. It is reached with a signed-in screen's session or
// with the token from Settings, AI Watch. `paddy mcp` is the same thing over standard input and output for programs that start a command.

const mcpVersion = "2025-03-26"

type rpcReq struct {
	JSONRPC string          `json:"jsonrpc"`
	ID      json.RawMessage `json:"id,omitempty"`
	Method  string          `json:"method"`
	Params  json.RawMessage `json:"params,omitempty"`
}

type rpcErr struct {
	Code    int    `json:"code"`
	Message string `json:"message"`
}

func (s *Server) mcp(w http.ResponseWriter, r *http.Request, guard func(http.Handler) http.Handler) {
	if s.pw == nil {
		http.NotFound(w, r)
		return
	}
	if h := r.Header.Get("Authorization"); strings.HasPrefix(h, "Bearer ") {
		if !s.pw.store.TokenOK(strings.TrimSpace(strings.TrimPrefix(h, "Bearer "))) {
			http.Error(w, "That token is not right. Copy it again from Settings, AI Watch.", http.StatusUnauthorized)
			return
		}
		s.mcpServe(w, r)
		return
	}
	guard(http.HandlerFunc(s.mcpServe)).ServeHTTP(w, r)
}

func (s *Server) mcpServe(w http.ResponseWriter, r *http.Request) {
	if o := r.Header.Get("Origin"); o != "" && !strings.HasSuffix(o, "://"+r.Host) {
		http.Error(w, "Blocked a request from another site.", http.StatusForbidden)
		return
	}
	if r.Method != http.MethodPost {
		w.Header().Set("Allow", "POST")
		http.Error(w, "POST JSON-RPC messages to /mcp.", http.StatusMethodNotAllowed)
		return
	}
	raw, err := io.ReadAll(http.MaxBytesReader(w, r.Body, 1<<20))
	if err != nil {
		http.Error(w, "Could not read that.", 400)
		return
	}
	var msgs []rpcReq
	batch := len(raw) > 0 && strings.TrimSpace(string(raw))[0] == '['
	if batch {
		err = json.Unmarshal(raw, &msgs)
	} else {
		var one rpcReq
		err = json.Unmarshal(raw, &one)
		msgs = []rpcReq{one}
	}
	if err != nil {
		writeJSON(w, map[string]any{"jsonrpc": "2.0", "id": nil, "error": rpcErr{-32700, "Parse error"}})
		return
	}
	var out []any
	for _, m := range msgs {
		if len(m.ID) == 0 { // a notification needs no answer
			continue
		}
		res, e := s.mcpCall(m)
		a := map[string]any{"jsonrpc": "2.0", "id": json.RawMessage(m.ID)}
		if e != nil {
			a["error"] = e
		} else {
			a["result"] = res
		}
		out = append(out, a)
	}
	if len(out) == 0 {
		w.WriteHeader(http.StatusAccepted)
		return
	}
	if batch {
		writeJSON(w, out)
		return
	}
	writeJSON(w, out[0])
}

type mcpTool struct {
	Name        string         `json:"name"`
	Description string         `json:"description"`
	InputSchema map[string]any `json:"inputSchema"`
}

func obj(props map[string]any, req ...string) map[string]any {
	m := map[string]any{"type": "object", "properties": props}
	if len(req) > 0 {
		m["required"] = req
	}
	return m
}

func (s *Server) mcpTools() []mcpTool {
	t := []mcpTool{
		{"get_status", "The printer's state now: phase (idle, prepare, printing, paused, done, failed, offline), job name, percent, layer, minutes left, temperatures, filament, any printer error, and AI Watch's last verdict.", obj(map[string]any{})},
		{"get_camera_frame", "One live picture from the printer's camera, as a JPEG.", obj(map[string]any{})},
		{"get_model_picture", "The picture of what the current print should look like when finished (from the print file), as an image. Fails when the print file has no picture.", obj(map[string]any{})},
		{"get_print_watch_history", "The last verdicts from AI Watch, oldest first: status, problem, confidence, reason, source.", obj(map[string]any{})},
		{"report_verdict", "Tell Paddy what you think of the print after looking at the camera. A warning or failing verdict raises the same alert as AI Watch's own (a failing one from you alerts at once).", obj(map[string]any{
			"status":     map[string]any{"type": "string", "enum": []string{"ok", "warning", "failing"}},
			"problem":    map[string]any{"type": "string", "enum": []string{"spaghetti", "detached", "blob", "layer-shift", "no-extrusion", "smoke", "flame", "toolhead-off", "plate-off", "plate-missing", "knocked-loose", "toolhead-hit", "first-layer", "plate-not-clear", "plate-type", "other", "none"}},
			"confidence": map[string]any{"type": "number", "minimum": 0, "maximum": 1, "description": "How sure you are. An alert needs two agreeing verdicts at 0.85 or more."},
			"reason":     map[string]any{"type": "string", "description": "One plain sentence."},
		}, "status", "reason")},
	}
	if s.pw.store.Config().AutoPause {
		t = append(t, mcpTool{"pause_print", "Pause the running print. Available only because the owner turned on automatic pausing in AI Watch. It cannot resume or stop a print.", obj(map[string]any{"reason": map[string]any{"type": "string"}}, "reason")})
	}
	return t
}

func (s *Server) mcpCall(m rpcReq) (any, *rpcErr) {
	switch m.Method {
	case "initialize":
		return map[string]any{
			"protocolVersion": mcpVersion,
			"capabilities":    map[string]any{"tools": map[string]any{"listChanged": false}},
			"serverInfo":      map[string]any{"name": "paddy", "version": "1"},
			"instructions":    "Paddy watches one Bambu Lab printer. Use get_camera_frame to look at the print, then report_verdict if something looks wrong.",
		}, nil
	case "ping":
		return map[string]any{}, nil
	case "tools/list":
		return map[string]any{"tools": s.mcpTools()}, nil
	case "tools/call":
		var p struct {
			Name string          `json:"name"`
			Args json.RawMessage `json:"arguments"`
		}
		if json.Unmarshal(m.Params, &p) != nil || p.Name == "" {
			return nil, &rpcErr{-32602, "Invalid params"}
		}
		known := false
		for _, t := range s.mcpTools() {
			known = known || t.Name == p.Name
		}
		if !known {
			return nil, &rpcErr{-32602, "Unknown tool " + p.Name}
		}
		content, err := s.mcpTool(p.Name, p.Args)
		if err != nil {
			return map[string]any{"isError": true, "content": []any{text(err.Error())}}, nil
		}
		return map[string]any{"content": content}, nil
	}
	return nil, &rpcErr{-32601, "Method not found"}
}

func text(t string) map[string]any { return map[string]any{"type": "text", "text": t} }
func imgPart(b []byte, mime string) map[string]any {
	return map[string]any{"type": "image", "data": base64.StdEncoding.EncodeToString(b), "mimeType": mime}
}

func (s *Server) mcpTool(name string, args json.RawMessage) ([]any, error) {
	switch name {
	case "get_status":
		st := s.Store.Snapshot()
		st.Watch = s.watchInfo()
		st.Issues = s.safetyIssues()
		b, _ := json.MarshalIndent(st, "", " ")
		return []any{text(string(b))}, nil
	case "get_camera_frame":
		f, err := s.grabFrame()
		if err != nil {
			return nil, err
		}
		return []any{imgPart(f, "image/jpeg")}, nil
	case "get_model_picture":
		st := s.Store.Snapshot()
		b, ok := s.printerThumb(st.Job, st.Plate)
		if !ok {
			return nil, errors.New("There is no picture for this print: nothing is printing, or its file has none.")
		}
		return []any{imgPart(b, "image/png")}, nil
	case "get_print_watch_history":
		b, _ := json.MarshalIndent(s.pw.store.History(), "", " ")
		return []any{text(string(b))}, nil
	case "report_verdict":
		var v watch.Verdict
		if err := json.Unmarshal(args, &v); err != nil {
			return nil, errors.New("Send status, problem, confidence and reason.")
		}
		if err := v.Normalize(); err != nil {
			return nil, err
		}
		if v.Reason == "" {
			return nil, errors.New("Say why in one sentence.")
		}
		st := s.Store.Snapshot()
		v.At, v.Job, v.Source, v.Percent, v.Layer = time.Now().Unix(), st.Job, "agent", st.Percent, st.Layer
		s.watchRecord(v, nil)
		return []any{text(fmt.Sprintf("Recorded: %s. %s", v.Status, map[bool]string{true: "An alert was raised.", false: "No alert was needed."}[s.pw.lastAlerted()]))}, nil
	case "pause_print":
		if !s.pw.store.Config().AutoPause {
			return nil, errors.New("Automatic pausing is off in AI Watch.")
		}
		var a struct{ Reason string }
		json.Unmarshal(args, &a)
		why := strings.Join(strings.Fields(a.Reason), " ")
		if len(why) > 200 {
			why = why[:200]
		}
		if err := s.pausePrint("An outside program paused the print through MCP: " + why); err != nil {
			return nil, err
		}
		return []any{text("The print was paused. Resume it from the printer or a Paddy screen.")}, nil
	}
	return nil, errors.New("Unknown tool")
}

// lastAlerted says whether the newest stored verdict raised an alert.
func (p *printWatch) lastAlerted() bool {
	v, ok := p.store.Last()
	return ok && v.Alerted
}
