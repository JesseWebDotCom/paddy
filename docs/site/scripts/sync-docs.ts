// Builds content/docs and content/release.json from the repo's own files, so the site never holds a second copy.
// Run: bun scripts/sync-docs.ts [--require-gate]
//
// 0. Extra page roots (docs-sources.json) are included and gated the same way as the repo's own pages.
// 1. Publish rule: a file under <repo>/docs is a page only if its front matter has `type:` and `audience:`.
//    No front matter means a log, plan or note: skipped, never published. Half a front matter fails the sync.
// 2. Docs gate: runs the org standards core's docs gate (std-v0.4.3) on this repo and on each repo that owns a shared
//    source folder, then its publish check on every file copied. Missing core: a warning, or a stop with --require-gate.
// 3. Release highlights: the newest released CHANGELOG.md section becomes content/release.json for the landing page.
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { dirname, join, relative, resolve } from 'node:path';

const STD_TAG = 'std-v0.4.3';
const repoRoot = resolve('../..'); // <repo>/docs/site -> <repo>
const docsRoot = join(repoRoot, 'docs');
const out = resolve('content');
const requireGate = process.argv.includes('--require-gate');

// --- docs gate -------------------------------------------------------------------------------
// The org standards core's docs gate (std-v0.4.3): `bun <core>/standards/bin/docs-gate.ts <repo-root>` checks every
// page of one repo against docs/.docs-gate-baseline.json; `--publishable <file>...` refuses a file with no front matter.
// A shared source folder belongs to another repo, so that repo is gated too (its own baseline applies).
// Adopting an existing repo: write the baseline once with `bun <core>/standards/bin/docs-gate.ts . --write-baseline`.
let gateScript = '';
function findGate() {
  const stdRepo = resolve(process.env.MAIPAI_STANDARDS_DIR ?? join(repoRoot, '..', '.github'));
  const ensure = join(stdRepo, 'standards/bin/ensure-tag.sh');
  const tagged = existsSync(ensure) ? spawnSync('bash', [ensure, STD_TAG], { encoding: 'utf8' }) : null;
  const dir = tagged && tagged.status === 0 ? tagged.stdout.trim().split('\n').pop()! : '';
  const script = dir ? join(dir, 'standards/bin/docs-gate.ts') : '';
  if (script && existsSync(script)) return script;
  const msg = `docs gate not available: ${STD_TAG} was not found through ${stdRepo} (set MAIPAI_STANDARDS_DIR to a getmaipai/.github checkout).`;
  if (requireGate) { console.error(`${msg} --require-gate is set, so the sync stops.`); process.exit(1); }
  console.warn(`WARNING: ${msg} Local build continues; publishing needs the gate.`);
  return '';
}
function runDocsGate(extraDirs: string[]) {
  gateScript = findGate();
  if (!gateScript) return;
  const roots = new Set([repoRoot]);
  for (const d of extraDirs) {
    const top = spawnSync('git', ['-C', d, 'rev-parse', '--show-toplevel'], { encoding: 'utf8' });
    if (top.status !== 0) { console.error(`${d} is not inside a git repository, so the docs gate cannot check it. Point "from" at a checked-out repo.`); process.exit(1); }
    roots.add(top.stdout.trim());
  }
  for (const root of roots) {
    const r = spawnSync('bun', [gateScript, root], { stdio: 'inherit' });
    if (r.status !== 0) { console.error(`docs gate failed for ${root}. Fix the pages listed above, then run the sync again.`); process.exit(1); }
  }
}
/** Publish check: every file about to be copied must have type and audience front matter. */
function runPublishable(files: string[]) {
  if (!gateScript || !files.length) return;
  const r = spawnSync('bun', [gateScript, '--publishable', ...files], { stdio: 'inherit' });
  if (r.status !== 0) { console.error('A file without type and audience front matter cannot be published.'); process.exit(1); }
}

// --- pages -----------------------------------------------------------------------------------
// Sources: this repo's docs/ (served as /docs/user and /docs/developers by audience) plus any extra roots
// declared in docs-sources.json, so pages shared by several repos live once and are included at build time:
//   { "sources": [ { "from": "../other-repo/docs/user/shared", "into": "user/shared" } ] }
// `from` is relative to this repo's root and must exist (a sibling checkout); `into` is the folder under /docs.
type Doc = { abs: string; slug: string; type: string; body: string; shared: boolean; order: number };
type Source = { from: string; into: string };
const SKIP_DIRS = new Set(['site', 'node_modules', 'images', 'design', 'plans', 'reports', 'archive']);
const manifestFile = resolve('docs-sources.json');
const extra: Source[] = existsSync(manifestFile) ? (JSON.parse(readFileSync(manifestFile, 'utf8')).sources ?? []) : [];
const extraDirs = extra.map((e) => resolve(repoRoot, e.from));
for (const [i, e] of extra.entries()) {
  if (!e.from || !e.into || e.into.startsWith('/') || e.into.includes('..')) {
    console.error(`docs-sources.json entry ${i + 1}: needs "from" and a relative "into" with no "..".`); process.exit(1);
  }
  if (!existsSync(extraDirs[i]!)) {
    console.error(`docs-sources.json: ${e.from} does not exist (resolved to ${extraDirs[i]}). Check out that repo next to this one and retry.`); process.exit(1);
  }
}
runDocsGate(extraDirs);

function front(text: string): Record<string, string> | null {
  const m = text.match(/^---\n([\s\S]*?)\n---\n/);
  if (!m) return null;
  const fm: Record<string, string> = {};
  for (const line of m[1]!.split('\n')) {
    const kv = line.match(/^([a-z_-]+):\s*(.*)$/);
    if (kv) fm[kv[1]!] = kv[2]!.replace(/^["']|["']$/g, '');
  }
  return fm;
}

const docs: Doc[] = [];
let skipped = 0;
function collect(root: string, slugFor: (rel: string, fm: Record<string, string>) => string, shared: boolean) {
  const walk = (d: string) => {
    for (const name of readdirSync(d).sort()) {
      const p = join(d, name);
      if (statSync(p).isDirectory()) { if (!SKIP_DIRS.has(name)) walk(p); continue; }
      if (!name.endsWith('.md')) continue;
      const text = readFileSync(p, 'utf8');
      const fm = front(text);
      if (!fm || (!fm.type && !fm.audience)) { skipped++; continue; }
      if (!fm.type || !fm.audience) {
        console.error(`${p}: front matter needs both type and audience; fix it or remove it.`);
        process.exit(1);
      }
      docs.push({ abs: p, slug: slugFor(relative(root, p).replace(/\.md$/, ''), fm), type: fm.type, body: text.replace(/^---\n[\s\S]*?\n---\n+/, ''), shared, order: Number(fm.order ?? 9999) });
    }
  };
  walk(root);
}
// The repo's own pages: by audience, flat by file name (as before).
collect(docsRoot, (rel, fm) => `${fm.audience === 'developer' ? 'developers' : 'user'}/${rel.split('/').pop()}`, false);
// Extra roots: keep their folder shape under `into`. The repo's own docs/ comes first, so a clash is reported, not silently won.
extra.forEach((e, i) => {
  if (resolve(extraDirs[i]!).startsWith(docsRoot + '/')) return; // already collected as the repo's own
  collect(extraDirs[i]!, (rel) => `${e.into}/${rel}`, true);
});
const seen = new Map<string, string>();
for (const d of docs) {
  const prev = seen.get(d.slug);
  if (prev) { console.error(`Two sources publish /docs/${d.slug}: ${prev} and ${d.abs}. Rename one or change "into".`); process.exit(1); }
  seen.set(d.slug, d.abs);
}

// Relative links between pages become site links; a relative link to anything unpublished fails (the gate's link-dead rule).
const urlBySource = new Map(docs.map((d) => [d.abs, `/docs/${d.slug.replace(/\/index$/, '')}`]));
function relink(d: Doc, body: string): string {
  return body.replace(/\]\(([^)\s]+?)(#[^)\s]*)?\)/g, (m, target: string, hash = '') => {
    if (/^(https?:|mailto:|#|\/)/.test(target) || !/\.md$/.test(target)) return m;
    const hit = urlBySource.get(resolve(dirname(d.abs), target));
    if (hit) return `](${hit}${hash})`;
    console.error(`${d.abs}: link "${target}" points to a file that is not a published page. Link a published page or use a full web address.`);
    process.exit(1);
  });
}

runPublishable(docs.map((d) => d.abs));

// Images live once in docs/img and are copied to public/img at build; pages keep the repo-relative ../img/ path.
const BASE = process.env.DOCS_BASE_PATH || '';
// Status tags are <span class="tag ...">Untested</span> in the sources (the old builder styled them). The site shows plain bold words.
const fixTags = (b: string) => b.replace(/<span class="tag[^"]*">([^<]*)<\/span>/g, '**$1**').replace(/^(#{1,6} .*?)\*\*([^*]+)\*\*\s*$/gm, '$1($2)');
const fixImages = (b: string) => fixTags(b).replace(/\(\.\.\/img\//g, "(/img/");
const clean = (s: string) => s.replace(/\[([^\]]+)\]\([^)]*\)/g, '$1').replace(/[`*_]/g, '').replace(/\s+/g, ' ').trim();
rmSync(out, { recursive: true, force: true });
const pagesIn = new Map<string, Set<string>>(); // folder under docs -> entries (pages, then sub-folders)
const add = (dir: string, entry: string) => pagesIn.set(dir, (pagesIn.get(dir) ?? new Set()).add(entry));
for (const d of docs) {
  const h1 = d.body.match(/^# (.+)$/m);
  const title = h1 ? clean(h1[1]!) : d.slug;
  const body = fixImages(relink(d, d.body.replace(/^# .+\n+/m, '')));
  const para = body.split(/\n\s*\n/).map((x) => x.trim()).find((x) => x && !/^(#|<|[-*>|]|\d+\.|```)/.test(x)) ?? '';
  let description = clean(para);
  if (description.length > 160) description = description.slice(0, 157).replace(/\s+\S*$/, '') + '...';
  const file = join(out, 'docs', `${d.slug}.md`);
  mkdirSync(dirname(file), { recursive: true });
  writeFileSync(file, `---\ntitle: ${JSON.stringify(title)}\ndescription: ${JSON.stringify(description)}\n---\n\n${body}`);
  const parts = d.slug.split('/');
  add(parts.slice(0, -1).join('/'), parts[parts.length - 1]!);
  for (let i = parts.length - 1; i > 0; i--) add(parts.slice(0, i - 1).join('/'), parts[i - 1]!);
}
const titles: Record<string, string> = { user: 'User guide', developers: 'Developer guide' };
for (const [dir, entries] of pagesIn) {
  if (!dir) continue;
  const rank = (e: string) => (e === 'index' ? -1 : (docs.find((x) => x.slug === (dir ? `${dir}/${e}` : e))?.order ?? 9998));
  const pages = [...entries].sort((a, b) => rank(a) - rank(b) || a.localeCompare(b));
  writeFileSync(join(out, 'docs', dir, 'meta.json'), JSON.stringify({ title: titles[dir] ?? dir.split('/').pop()!.replace(/-/g, ' ').replace(/^./, (c) => c.toUpperCase()), pages }, null, 2) + '\n');
}
mkdirSync(join(out, 'docs'), { recursive: true });
writeFileSync(join(out, 'docs', 'meta.json'), JSON.stringify({ pages: ['index', ...[...(pagesIn.get('') ?? [])]] }, null, 2) + '\n');
const feat = JSON.parse(readFileSync(resolve('features.json'), 'utf8')) as { hero: { lead: string } };
writeFileSync(join(out, 'docs', 'index.md'), `---\ntitle: Documentation\ndescription: ${JSON.stringify(feat.hero.lead)}\n---\n\nStart with the user guide. The developer guide is for people who build on or work on the project.\n`);

// --- release highlights ------------------------------------------------------------------------
const release = { version: '', date: '', bullets: [] as string[] };
const changelog = existsSync(join(repoRoot, 'CHANGELOG.md')) ? join(repoRoot, 'CHANGELOG.md') : join(repoRoot, 'docs/user/release-notes.md');
if (existsSync(changelog)) {
  const lines = readFileSync(changelog, 'utf8').split('\n');
  const start = lines.findIndex((l) => /^## /.test(l) && !/unreleased/i.test(l));
  if (start >= 0) {
    const head = lines[start]!.replace(/^## /, '');
    release.version = (head.match(/\[?v?(\d+\.\d+\.\d+[^\]\s]*)\]?/) ?? [])[1] ?? head;
    release.date = (head.match(/\d{4}-\d{2}-\d{2}/) ?? [''])[0];
    for (const l of lines.slice(start + 1)) {
      if (/^## /.test(l)) break;
      const b = l.match(/^[-*] (.+)$/);
      if (b && release.bullets.length < 5) release.bullets.push(clean(b[1]!).replace(/^(.{150}).*$/, '$1').replace(/\s+\S*$/, (m) => (m.length > 0 && b[1]!.length > 150 ? '...' : m)));
    }
  }
}
writeFileSync(join(out, 'release.json'), JSON.stringify(release, null, 2) + '\n');
// --- files the site carries unchanged, and redirects from the old Python-built site -------------------------
// Images and the Tab5 web installer files live once under docs/ and are copied into public/ (git-ignored) at build.
import { cpSync } from 'node:fs';
const pub = resolve('public');
for (const [from, to] of [['img', 'img'], ['firmware', 'firmware']] as const) {
  rmSync(join(pub, to), { recursive: true, force: true });
  cpSync(join(docsRoot, from), join(pub, to), { recursive: true });
}
// The old site served /docs/<page>.html (users), /dev/<page>.html (developers) and a few pages at the root. Each old address
// keeps working: a small page sends the visitor (and any #section) to the new address.
const fromDir = (d: string) => readdirSync(join(docsRoot, d)).filter((n) => n.endsWith('.md')).map((n) => n.replace(/\.md$/, ''));
const redirect = (oldRel: string, to: string) => {
  const dest = `${BASE}${to}`;
  const file = join(pub, oldRel);
  mkdirSync(dirname(file), { recursive: true });
  writeFileSync(file, `<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Moved</title><meta name="robots" content="noindex"><link rel="canonical" href="${dest}"><meta http-equiv="refresh" content="0;url=${dest}"><script>location.replace(${JSON.stringify(dest)}+location.hash)</script></head><body><p>This page moved to <a href="${dest}">${dest}</a>.</p></body></html>\n`);
};
for (const d of ['docs', 'dev']) rmSync(join(pub, d), { recursive: true, force: true });
for (const f of readdirSync(pub)) if (f.endsWith('.html')) rmSync(join(pub, f));
const published = new Set(docs.map((d) => d.slug));
for (const n of fromDir('user')) if (n !== 'index') redirect(`docs/${n}.html`, `/docs/user/${n}`);
for (const n of fromDir('dev')) redirect(`dev/${n}.html`, published.has(`developers/${n}`) ? `/docs/developers/${n}` : '/docs/developers');
redirect('docs/index.html', '/docs/user');
redirect('dev/sensors-research.html', '/docs/developers'); // moved to docs/design: a research note, no longer published
redirect('dev/index.html', '/docs/developers');
redirect('search.html', '/docs');
// Pages once served at the site root (before docs/ and dev/ existed), and the renamed AI Watch page.
const LEGACY = 'alerts api clients connect-printer develop faq library-and-timelapse printers printing quickstart remote-access screens security server tab5-guide tab5-install troubleshooting using-paddy web-app'.split(' ');
for (const n of LEGACY) redirect(`${n}.html`, published.has(`user/${n}`) ? `/docs/user/${n}` : `/docs/developers/${n}`);
redirect('print-watch.html', '/docs/user/ai-watch');

console.log(`Wrote ${docs.length} doc pages (${skipped} files without front matter skipped), release ${release.version || 'none'}.`);
