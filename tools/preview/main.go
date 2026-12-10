// Intent: a read-only local preview of the repo's Markdown as GitHub would show it, plus the generated docs site under /site/.
// Run through tools/preview.sh (make preview). Own module, so the main Paddy module keeps zero dependencies.
package main

import (
	"bytes"
	"embed"
	"flag"
	"fmt"
	"html"
	"net"
	"net/http"
	"os"
	"os/exec"
	"path"
	"path/filepath"
	"sort"
	"strconv"
	"strings"
	"time"

	"github.com/yuin/goldmark"
	"github.com/yuin/goldmark/ast"
	"github.com/yuin/goldmark/extension"
	"github.com/yuin/goldmark/parser"
	gmhtml "github.com/yuin/goldmark/renderer/html"
	"github.com/yuin/goldmark/text"
	"github.com/yuin/goldmark/util"
)

//go:embed assets/github-markdown.css
var assets embed.FS

var repoRoot string
var siteDir string

var skipParts = map[string]bool{"vendor": true, "managed_components": true, "node_modules": true}

var md = goldmark.New(
	goldmark.WithExtensions(extension.GFM, extension.Footnote),
	goldmark.WithParserOptions(parser.WithAutoHeadingID(), parser.WithASTTransformers(util.Prioritized(alertTransformer{}, 100))),
	goldmark.WithRendererOptions(gmhtml.WithUnsafe()),
)

var alertKinds = map[string][2]string{
	"NOTE":      {"note", "Note"},
	"TIP":       {"tip", "Tip"},
	"IMPORTANT": {"important", "Important"},
	"WARNING":   {"warning", "Warning"},
	"CAUTION":   {"caution", "Caution"},
}

// alertIcons are GitHub's octicons (MIT), inline so nothing is fetched at view time.
var alertIcons = map[string]string{
	"note":      `<path d="M0 8a8 8 0 1 1 16 0A8 8 0 0 1 0 8Zm8-6.5a6.5 6.5 0 1 0 0 13 6.5 6.5 0 0 0 0-13ZM6.5 7.75A.75.75 0 0 1 7.25 7h1a.75.75 0 0 1 .75.75v2.75h.25a.75.75 0 0 1 0 1.5h-2a.75.75 0 0 1 0-1.5h.25v-2h-.25a.75.75 0 0 1-.75-.75ZM8 6a1 1 0 1 1 0-2 1 1 0 0 1 0 2Z"/>`,
	"tip":       `<path d="M8 1.5c-2.363 0-4 1.69-4 3.75 0 .984.424 1.625.984 2.304l.214.253c.223.264.47.556.673.848.284.411.537.896.621 1.49a.75.75 0 0 1-1.484.211c-.04-.282-.163-.547-.37-.847a8.456 8.456 0 0 0-.542-.68c-.084-.1-.173-.205-.268-.32C3.201 7.75 2.5 6.766 2.5 5.25 2.5 2.31 4.863 0 8 0s5.5 2.31 5.5 5.25c0 1.516-.701 2.5-1.328 3.259-.095.115-.184.22-.268.319-.207.245-.383.453-.541.681-.208.3-.33.565-.37.847a.751.751 0 0 1-1.485-.212c.084-.593.337-1.078.621-1.489.203-.292.45-.584.673-.848.075-.088.147-.173.213-.253.561-.679.985-1.32.985-2.304 0-2.06-1.637-3.75-4-3.75ZM5.75 12h4.5a.75.75 0 0 1 0 1.5h-4.5a.75.75 0 0 1 0-1.5ZM6 15.25a.75.75 0 0 1 .75-.75h2.5a.75.75 0 0 1 0 1.5h-2.5a.75.75 0 0 1-.75-.75Z"/>`,
	"important": `<path d="M0 1.75C0 .784.784 0 1.75 0h12.5C15.216 0 16 .784 16 1.75v9.5A1.75 1.75 0 0 1 14.25 13H8.06l-2.573 2.573A1.458 1.458 0 0 1 3 14.543V13H1.75A1.75 1.75 0 0 1 0 11.25Zm1.75-.25a.25.25 0 0 0-.25.25v9.5c0 .138.112.25.25.25h2a.75.75 0 0 1 .75.75v2.19l2.72-2.72a.749.749 0 0 1 .53-.22h6.5a.25.25 0 0 0 .25-.25v-9.5a.25.25 0 0 0-.25-.25Zm7 2.25v2.5a.75.75 0 0 1-1.5 0v-2.5a.75.75 0 0 1 1.5 0ZM9 9a1 1 0 1 1-2 0 1 1 0 0 1 2 0Z"/>`,
	"warning":   `<path d="M6.457 1.047c.659-1.234 2.427-1.234 3.086 0l6.082 11.378A1.75 1.75 0 0 1 14.082 15H1.918a1.75 1.75 0 0 1-1.543-2.575Zm1.763.707a.25.25 0 0 0-.44 0L1.698 13.132a.25.25 0 0 0 .22.368h12.164a.25.25 0 0 0 .22-.368Zm.53 3.996v2.5a.75.75 0 0 1-1.5 0v-2.5a.75.75 0 0 1 1.5 0ZM9 11a1 1 0 1 1-2 0 1 1 0 0 1 2 0Z"/>`,
	"caution":   `<path d="M4.47.22A.749.749 0 0 1 5 0h6c.199 0 .389.079.53.22l4.25 4.25c.141.14.22.331.22.53v6a.749.749 0 0 1-.22.53l-4.25 4.25A.749.749 0 0 1 11 16H5a.749.749 0 0 1-.53-.22L.22 11.53A.749.749 0 0 1 0 11V5c0-.199.079-.389.22-.53Zm.84 1.28L1.5 5.31v5.38l3.81 3.81h5.38l3.81-3.81V5.31L10.69 1.5ZM8 4a.75.75 0 0 1 .75.75v3.5a.75.75 0 0 1-1.5 0v-3.5A.75.75 0 0 1 8 4Zm0 8a1 1 0 1 1 0-2 1 1 0 0 1 0 2Z"/>`,
}

type alertTransformer struct{}

func (alertTransformer) Transform(doc *ast.Document, reader text.Reader, pc parser.Context) {
	src := reader.Source()
	var quotes []*ast.Blockquote
	ast.Walk(doc, func(n ast.Node, entering bool) (ast.WalkStatus, error) {
		if b, ok := n.(*ast.Blockquote); ok && entering {
			quotes = append(quotes, b)
		}
		return ast.WalkContinue, nil
	})
	for _, bq := range quotes {
		p, ok := bq.FirstChild().(*ast.Paragraph)
		if !ok || p.Lines().Len() == 0 {
			continue
		}
		seg := p.Lines().At(0)
		line := string(seg.Value(src))
		close := strings.Index(line, "]")
		if !strings.HasPrefix(line, "[!") || close < 0 {
			continue
		}
		kind, ok := alertKinds[strings.ToUpper(line[2:close])]
		if !ok {
			continue
		}
		end := seg.Start + close + 1
		for c := p.FirstChild(); c != nil; {
			next := c.NextSibling()
			t, ok := c.(*ast.Text)
			if !ok {
				break
			}
			if t.Segment.Stop <= end {
				p.RemoveChild(p, c)
			} else {
				if t.Segment.Start < end {
					t.Segment.Start = end
				}
				break
			}
			c = next
		}
		// drop a leading line break left after the marker
		if t, ok := p.FirstChild().(*ast.Text); ok && t.Segment.Len() == 0 {
			p.RemoveChild(p, t)
		}
		if !p.HasChildren() {
			bq.RemoveChild(bq, p)
		}
		title := ast.NewParagraph()
		title.SetAttributeString("class", []byte("markdown-alert-title"))
		s := ast.NewString([]byte(`<svg class="octicon" viewBox="0 0 16 16" width="16" height="16" aria-hidden="true" fill="currentColor">` + alertIcons[kind[0]] + `</svg>` + kind[1]))
		s.SetCode(true)
		title.AppendChild(title, s)
		bq.InsertBefore(bq, bq.FirstChild(), title)
		bq.SetAttributeString("class", []byte("markdown-alert markdown-alert-"+kind[0]))
	}
}

// ---- file selection -------------------------------------------------------

func blocked(rel string) bool {
	for _, part := range strings.Split(rel, "/") {
		if part == "" || part == ".." {
			return true
		}
		if strings.HasPrefix(part, ".") && part != ".github" {
			return true
		}
		if skipParts[part] || part == "Library" {
			return true
		}
	}
	return false
}

func mdFiles() []string {
	out, err := exec.Command("git", "-C", repoRoot, "ls-files", "-co", "--exclude-standard", "-z", "--", "*.md").Output()
	var list []string
	if err == nil {
		for _, f := range strings.Split(string(out), "\x00") {
			if f != "" && !blocked(f) {
				list = append(list, f)
			}
		}
	}
	sort.Strings(list)
	return list
}

func resolve(rel string) (string, bool) {
	rel = strings.TrimPrefix(path.Clean("/"+rel), "/")
	if rel != "" && blocked(rel) {
		return "", false
	}
	full := filepath.Join(repoRoot, filepath.FromSlash(rel))
	real, err := filepath.EvalSymlinks(full)
	if err != nil {
		return "", false
	}
	if real != repoRoot && !strings.HasPrefix(real, repoRoot+string(filepath.Separator)) {
		return "", false
	}
	return real, true
}

// ---- pages ----------------------------------------------------------------

const pageCSS = `
:root{--bg:#fff;--bar:#f6f8fa;--bd:#d1d9e0;--fg:#1f2328;--mut:#59636e;--link:#0969da;--pbar:#24292f}
@media (prefers-color-scheme:dark){:root{--bg:#0d1117;--bar:#151b23;--bd:#3d444d;--fg:#f0f6fc;--mut:#9198a1;--link:#4493f8;--pbar:#010409}}
html{color-scheme:light dark}
body{margin:0;background:var(--bg);color:var(--fg);font:14px/1.5 -apple-system,BlinkMacSystemFont,"Segoe UI","Noto Sans",Helvetica,Arial,sans-serif}
a{color:var(--link)}
.topbar{position:sticky;top:0;z-index:50;background:var(--pbar);color:#fff;display:flex;gap:6px;align-items:center;padding:8px 16px;font-size:14px}
.topbar a{color:#fff;text-decoration:none;padding:4px 12px;border-radius:6px;border:1px solid transparent}
.topbar a:hover{background:rgba(255,255,255,.15)}
.topbar a.on{background:rgba(255,255,255,.2);border-color:rgba(255,255,255,.35);font-weight:600}
.topbar .sp{flex:1}.topbar .note{opacity:.65;font-size:12px}
.wrap{max-width:1012px;margin:0 auto;padding:24px 16px 64px}
.crumbs{font-size:20px;margin:0 0 16px;color:var(--mut)}
.crumbs a{text-decoration:none}.crumbs b{color:var(--fg)}
.box{border:1px solid var(--bd);border-radius:6px;overflow:hidden}
.boxhead{background:var(--bar);border-bottom:1px solid var(--bd);padding:8px 16px;font-size:13px;color:var(--mut);display:flex;gap:12px;align-items:center}
.boxhead b{color:var(--fg);font-weight:600}
.markdown-body{padding:32px;box-sizing:border-box;min-width:200px;background:transparent}
.markdown-body img{max-width:100%}
@media (max-width:767px){.markdown-body{padding:16px}}
table.idx{border-collapse:collapse;width:100%}
table.idx td{padding:6px 16px;border-top:1px solid var(--bd)}
table.idx tr:first-child td{border-top:0}
table.idx td.n{color:var(--mut);text-align:right;white-space:nowrap}
h2.grp{font-size:14px;margin:0;padding:8px 16px;background:var(--bar);border-top:1px solid var(--bd);color:var(--mut);font-weight:600}
.markdown-alert{padding:0 1em;margin-bottom:16px;border-left:.25em solid var(--bd);color:inherit}
.markdown-alert>:first-child{margin-top:0}.markdown-alert>:last-child{margin-bottom:0}
.markdown-alert-title{display:flex;align-items:center;gap:8px;font-weight:500;line-height:1;margin-bottom:8px}
.markdown-alert-note{border-left-color:#0969da}.markdown-alert-note .markdown-alert-title{color:#0969da}
.markdown-alert-tip{border-left-color:#1a7f37}.markdown-alert-tip .markdown-alert-title{color:#1a7f37}
.markdown-alert-important{border-left-color:#8250df}.markdown-alert-important .markdown-alert-title{color:#8250df}
.markdown-alert-warning{border-left-color:#9a6700}.markdown-alert-warning .markdown-alert-title{color:#9a6700}
.markdown-alert-caution{border-left-color:#cf222e}.markdown-alert-caution .markdown-alert-title{color:#cf222e}
@media (prefers-color-scheme:dark){.markdown-alert-note{border-left-color:#1f6feb}.markdown-alert-note .markdown-alert-title{color:#4493f8}
.markdown-alert-tip{border-left-color:#238636}.markdown-alert-tip .markdown-alert-title{color:#3fb950}
.markdown-alert-important{border-left-color:#8957e5}.markdown-alert-important .markdown-alert-title{color:#ab7df8}
.markdown-alert-warning{border-left-color:#9e6a03}.markdown-alert-warning .markdown-alert-title{color:#d29922}
.markdown-alert-caution{border-left-color:#da3633}.markdown-alert-caution .markdown-alert-title{color:#f85149}}
`

func topbar(active string) string {
	cls := func(n string) string {
		if n == active {
			return ` class="on"`
		}
		return ""
	}
	return `<div class="topbar"><a href="/"` + cls("github") + `>GitHub view</a><a href="/site/"` + cls("site") + `>Docs site</a><span class="sp"></span><span class="note">Paddy preview (read-only, this machine and Tailscale only)</span></div>`
}

func page(w http.ResponseWriter, title, active, body string) {
	w.Header().Set("Content-Type", "text/html; charset=utf-8")
	w.Header().Set("Cache-Control", "no-store")
	w.Header().Set("Content-Security-Policy", "default-src 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'; script-src 'none'; frame-ancestors 'none'")
	fmt.Fprintf(w, `<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>%s</title><link rel="stylesheet" href="/_preview/github-markdown.css"><style>%s</style></head><body>%s<div class="wrap">%s</div></body></html>`,
		html.EscapeString(title), pageCSS, topbar(active), body)
}

func crumbs(rel string) string {
	var b strings.Builder
	b.WriteString(`<div class="crumbs"><a href="/">JesseWebDotCom</a> / <a href="/"><b>paddy</b></a>`)
	parts := strings.Split(strings.Trim(rel, "/"), "/")
	for i, p := range parts {
		if p == "" {
			continue
		}
		href := "/" + strings.Join(parts[:i+1], "/")
		if i == len(parts)-1 {
			b.WriteString(` / <b>` + html.EscapeString(p) + `</b>`)
		} else {
			b.WriteString(` / <a href="` + html.EscapeString(href) + `/">` + html.EscapeString(p) + `</a>`)
		}
	}
	b.WriteString(`</div>`)
	return b.String()
}

func serveIndex(w http.ResponseWriter) {
	files := mdFiles()
	groups := map[string][]string{}
	var keys []string
	for _, f := range files {
		d := path.Dir(f)
		if _, ok := groups[d]; !ok {
			keys = append(keys, d)
		}
		groups[d] = append(groups[d], f)
	}
	sort.Slice(keys, func(i, j int) bool {
		if keys[i] == "." || keys[j] == "." {
			return keys[i] == "."
		}
		return keys[i] < keys[j]
	})
	var b strings.Builder
	b.WriteString(`<div class="crumbs"><a href="/">JesseWebDotCom</a> / <b>paddy</b></div><div class="box"><div class="boxhead"><b>All Markdown files</b><span>` + strconv.Itoa(len(files)) + ` files, rendered the way GitHub shows them. Edit a file and refresh.</span></div>`)
	for _, k := range keys {
		name := k
		if k == "." {
			name = "(repository root)"
		}
		b.WriteString(`<h2 class="grp">` + html.EscapeString(name) + `</h2><table class="idx">`)
		for _, f := range groups[k] {
			n := 0
			if data, err := os.ReadFile(filepath.Join(repoRoot, filepath.FromSlash(f))); err == nil {
				n = bytes.Count(data, []byte("\n"))
			}
			b.WriteString(`<tr><td><a href="/` + html.EscapeString(f) + `">` + html.EscapeString(path.Base(f)) + `</a></td><td class="n">` + strconv.Itoa(n) + ` lines</td></tr>`)
		}
		b.WriteString(`</table>`)
	}
	b.WriteString(`</div>`)
	page(w, "Paddy: all Markdown", "github", b.String())
}

// splitFrontMatter shows a leading YAML block as a small table, the way GitHub does.
func splitFrontMatter(src []byte) ([]byte, string) {
	if !bytes.HasPrefix(src, []byte("---\n")) {
		return src, ""
	}
	end := bytes.Index(src[4:], []byte("\n---"))
	if end < 0 {
		return src, ""
	}
	block := string(src[4 : 4+end])
	rest := src[4+end+4:]
	rest = bytes.TrimLeft(rest, "\r\n")
	var keys, vals strings.Builder
	for _, l := range strings.Split(block, "\n") {
		k, v, ok := strings.Cut(l, ":")
		if !ok {
			continue
		}
		keys.WriteString("<th>" + html.EscapeString(strings.TrimSpace(k)) + "</th>")
		vals.WriteString("<td>" + html.EscapeString(strings.TrimSpace(v)) + "</td>")
	}
	return rest, "<table><thead><tr>" + keys.String() + "</tr></thead><tbody><tr>" + vals.String() + "</tr></tbody></table>\n"
}

func serveMarkdown(w http.ResponseWriter, rel, full string) {
	src, err := os.ReadFile(full)
	if err != nil {
		http.NotFound(w, nil)
		return
	}
	var out bytes.Buffer
	src, front := splitFrontMatter(src)
	out.WriteString(front)
	if err := md.Convert(src, &out); err != nil {
		http.Error(w, err.Error(), 500)
		return
	}
	lines := bytes.Count(src, []byte("\n"))
	body := crumbs(rel) + `<div class="box"><div class="boxhead"><b>` + html.EscapeString(path.Base(rel)) + `</b><span>` + strconv.Itoa(lines) + ` lines</span><span style="flex:1"></span><a href="/_raw/` + html.EscapeString(rel) + `">Raw</a></div><article class="markdown-body">` + out.String() + `</article></div>`
	page(w, rel+" - Paddy", "github", body)
}

func serveDir(w http.ResponseWriter, rel, full string) {
	for _, n := range []string{"README.md", "readme.md", "index.md"} {
		if _, err := os.Stat(filepath.Join(full, n)); err == nil {
			serveMarkdown(w, path.Join(rel, n), filepath.Join(full, n))
			return
		}
	}
	ents, _ := os.ReadDir(full)
	var b strings.Builder
	b.WriteString(crumbs(rel) + `<div class="box"><table class="idx">`)
	if rel != "" {
		b.WriteString(`<tr><td colspan="2"><a href="../">..</a></td></tr>`)
	}
	for _, e := range ents {
		r := path.Join(rel, e.Name())
		if blocked(r) {
			continue
		}
		name := e.Name()
		href := "/" + r
		if e.IsDir() {
			name += "/"
			href += "/"
		}
		b.WriteString(`<tr><td><a href="` + html.EscapeString(href) + `">` + html.EscapeString(name) + `</a></td></tr>`)
	}
	b.WriteString(`</table></div>`)
	page(w, rel+"/ - Paddy", "github", b.String())
}

// ---- docs site ------------------------------------------------------------

func serveSite(w http.ResponseWriter, r *http.Request) {
	rel := strings.TrimPrefix(r.URL.Path, "/site")
	if rel == "" {
		http.Redirect(w, r, "/site/", http.StatusMovedPermanently)
		return
	}
	clean := path.Clean("/" + rel)
	full := filepath.Join(siteDir, filepath.FromSlash(clean))
	real, err := filepath.EvalSymlinks(full)
	if err != nil || (real != siteDir && !strings.HasPrefix(real, siteDir+string(filepath.Separator))) {
		http.NotFound(w, r)
		return
	}
	st, err := os.Stat(real)
	if err != nil {
		http.NotFound(w, r)
		return
	}
	if st.IsDir() {
		if !strings.HasSuffix(r.URL.Path, "/") {
			http.Redirect(w, r, r.URL.Path+"/", http.StatusMovedPermanently)
			return
		}
		real = filepath.Join(real, "index.html")
	}
	if strings.HasSuffix(real, ".html") {
		data, err := os.ReadFile(real)
		if err != nil {
			http.NotFound(w, r)
			return
		}
		bar := `<style>.pvbar{background:#24292f;color:#fff;display:flex;gap:6px;align-items:center;padding:8px 16px;font:14px -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}.pvbar a{color:#fff;text-decoration:none;padding:4px 12px;border-radius:6px;border:1px solid transparent}.pvbar a:hover{background:rgba(255,255,255,.15)}.pvbar a.on{background:rgba(255,255,255,.2);border-color:rgba(255,255,255,.35);font-weight:600}</style><div class="pvbar"><a href="/">GitHub view</a><a class="on" href="/site/">Docs site</a></div>`
		if i := bytes.Index(data, []byte("<body")); i >= 0 {
			if j := bytes.IndexByte(data[i:], '>'); j >= 0 {
				k := i + j + 1
				data = append(append(append([]byte{}, data[:k]...), bar...), data[k:]...)
			}
		}
		w.Header().Set("Content-Type", "text/html; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		w.Write(data)
		return
	}
	w.Header().Set("Cache-Control", "no-store")
	f, err := os.Open(real)
	if err != nil {
		http.NotFound(w, r)
		return
	}
	defer f.Close()
	http.ServeContent(w, r, real, st.ModTime(), f)
}

// ---- routing --------------------------------------------------------------

func handler(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodGet && r.Method != http.MethodHead {
		http.Error(w, "read-only", http.StatusMethodNotAllowed)
		return
	}
	p := r.URL.Path
	switch {
	case p == "/_preview/github-markdown.css":
		data, _ := assets.ReadFile("assets/github-markdown.css")
		w.Header().Set("Content-Type", "text/css; charset=utf-8")
		w.Write(data)
		return
	case p == "/site" || strings.HasPrefix(p, "/site/"):
		serveSite(w, r)
		return
	case p == "/":
		serveIndex(w)
		return
	}
	raw := false
	if strings.HasPrefix(p, "/_raw/") {
		raw = true
		p = strings.TrimPrefix(p, "/_raw")
	}
	rel := strings.Trim(p, "/")
	full, ok := resolve(rel)
	if !ok {
		http.NotFound(w, r)
		return
	}
	st, err := os.Stat(full)
	if err != nil {
		http.NotFound(w, r)
		return
	}
	switch {
	case st.IsDir():
		if !strings.HasSuffix(p, "/") {
			http.Redirect(w, r, p+"/", http.StatusMovedPermanently)
			return
		}
		serveDir(w, rel, full)
	case strings.HasSuffix(strings.ToLower(full), ".md") && !raw:
		serveMarkdown(w, rel, full)
	default:
		f, err := os.Open(full)
		if err != nil {
			http.NotFound(w, r)
			return
		}
		defer f.Close()
		if raw || strings.HasSuffix(strings.ToLower(full), ".md") {
			w.Header().Set("Content-Type", "text/plain; charset=utf-8")
		}
		w.Header().Set("Cache-Control", "no-store")
		w.Header().Set("X-Content-Type-Options", "nosniff")
		if strings.HasSuffix(strings.ToLower(full), ".svg") || strings.HasSuffix(strings.ToLower(full), ".html") {
			w.Header().Set("Content-Security-Policy", "default-src 'none'; img-src data:; style-src 'unsafe-inline'")
		}
		http.ServeContent(w, r, full, st.ModTime(), f)
	}
}

func main() {
	root := flag.String("root", ".", "repository root")
	site := flag.String("site", "", "built docs site directory (default <root>/docs/site/out)")
	from := flag.Int("from", 8192, "first port to try")
	hosts := flag.String("hosts", "127.0.0.1", "comma separated addresses to listen on (never 0.0.0.0)")
	portFile := flag.String("portfile", "", "write the chosen port here once listening")
	flag.Parse()
	var err error
	if repoRoot, err = filepath.EvalSymlinks(*root); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	repoRoot, _ = filepath.Abs(repoRoot)
	if *site == "" {
		*site = filepath.Join(repoRoot, "docs", "site", "out")
	}
	siteDir, _ = filepath.Abs(*site)
	if s, err := filepath.EvalSymlinks(siteDir); err == nil {
		siteDir = s
	}
	addrs := strings.Split(*hosts, ",")
	for _, a := range addrs {
		if a == "0.0.0.0" || a == "" || a == "::" {
			fmt.Fprintln(os.Stderr, "refusing to listen on all interfaces")
			os.Exit(1)
		}
	}
	for port := *from; port < *from+200; port++ {
		if port == 8090 {
			continue
		}
		var ls []net.Listener
		okAll := true
		for _, a := range addrs {
			l, err := net.Listen("tcp", net.JoinHostPort(a, strconv.Itoa(port)))
			if err != nil {
				okAll = false
				break
			}
			ls = append(ls, l)
		}
		if !okAll {
			for _, l := range ls {
				l.Close()
			}
			continue
		}
		if *portFile != "" {
			os.WriteFile(*portFile, []byte(strconv.Itoa(port)+"\n"), 0o644)
		}
		fmt.Printf("%s listening on port %d for %s (root %s)\n", time.Now().Format(time.RFC3339), port, *hosts, repoRoot)
		srv := &http.Server{Handler: http.HandlerFunc(handler), ReadHeaderTimeout: 10 * time.Second}
		for _, l := range ls[1:] {
			go srv.Serve(l)
		}
		fmt.Fprintln(os.Stderr, srv.Serve(ls[0]))
		return
	}
	fmt.Fprintln(os.Stderr, "no free port")
	os.Exit(1)
}
