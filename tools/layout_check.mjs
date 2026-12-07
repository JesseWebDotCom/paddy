// Layout test for the web header and print screen: with every slot lit (a long printer name, View only, the eye, five spools, the light on),
// no two header items may overlap and no text may be clipped, at widths 360, 768 and 1280.
//   node tools/layout_check.mjs <chrome> <base url> <profile dir>
import { spawn } from 'node:child_process';

const [chrome, base, profile] = process.argv.slice(2);
const port = 9400 + Math.floor(Math.random() * 400);
const proc = spawn(chrome, ['--headless=new', `--remote-debugging-port=${port}`, `--user-data-dir=${profile}`, '--hide-scrollbars', '--no-first-run', '--disable-gpu', 'about:blank'], { stdio: 'ignore' });
const sleep = ms => new Promise(r => setTimeout(r, ms));
let targets;
for (let i = 0; i < 50; i++) { try { targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json(); if (targets.some(t => t.type === 'page')) break; } catch {} await sleep(200); }
const ws = new WebSocket(targets.find(t => t.type === 'page').webSocketDebuggerUrl);
await new Promise(r => (ws.onopen = r));
let id = 0; const pending = new Map();
ws.onmessage = e => { const m = JSON.parse(e.data); if (m.id && pending.has(m.id)) { pending.get(m.id)(m); pending.delete(m.id); } };
const cdp = (method, params = {}) => new Promise(res => { const i = ++id; pending.set(i, res); ws.send(JSON.stringify({ id: i, method, params })); });
const js = async expr => (await cdp('Runtime.evaluate', { expression: expr, awaitPromise: true, returnByValue: true })).result?.result?.value;

let bad = 0;
const fail = m => { bad++; console.log('layout: ' + m); };
await cdp('Page.enable');
await fetch(`${base}/demo/scenario?name=ai-warning`, { method: 'POST' });
for (const [w, h] of [[1280, 720], [768, 1024], [360, 780]]) {
  await cdp('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile: w < 600 });
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(2500);
  await js(`localStorage.setItem('paddy.help','done');localStorage.setItem('paddy.anim','0')`);
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(2500);
  // every slot lit: a long name, View only, health amber on top of the AI warning, the light on
  await js(`S.queue&&(S.queue.awaitingClear=false);S.qdismiss=true;S.sheet=null`);
  await sleep(600);
  const r = await js(`(() => {
    S.name='A printer with a very long name in the kitchen';S.role='view';S.health='warn';S.light=true;render();
    const out = {items: [], clipped: [], names: []};
    const top = document.querySelector('.top.v21t'); if (!top) return {err: 'no header'};
    const tb = top.getBoundingClientRect();
    const items = [...top.querySelectorAll('.tl > *, .tr > *')];
    for (const e of items) { const b = e.getBoundingClientRect(); out.items.push({n: e.className || e.tagName, l: b.left, r: b.right, t: b.top, b: b.bottom}); }
    out.top = {l: tb.left, r: tb.right};
    for (const e of document.querySelectorAll('.ipanel b, .ipanel span, .pcs, .pch')) {
      if (e.scrollWidth > e.clientWidth + 1) out.clipped.push((e.className || e.tagName) + ' ' + (e.textContent || '').slice(0, 30));
    }
    const sb = document.querySelector('.v21t .pname'); out.name = sb ? sb.textContent : '';
    out.ids = [...document.querySelectorAll('.top.v21t .aib, .top.v21t .spools, .top.v21t .lamp')].map(e => e.className);
    return out; })()`);
  if (!r || r.err) { fail(`${w}px: ${r && r.err}`); continue; }
  for (const a of r.items) if (a.r > r.top.r + 1 || a.l < r.top.l - 1) fail(`${w}px: ${a.n} sticks out of the header`);
  for (let i = 0; i < r.items.length; i++) for (let j = i + 1; j < r.items.length; j++) {
    const a = r.items[i], b = r.items[j];
    if (a.l < b.r - 1 && b.l < a.r - 1 && a.t < b.b - 1 && b.t < a.b - 1 && a.r > a.l && b.r > b.l) fail(`${w}px: ${a.n} overlaps ${b.n}`);
  }
  for (const c of r.clipped) fail(`${w}px: clipped text: ${c}`);
  if (!(r.items.find(a => /pname/.test(a.n)) || {r: 0, l: 0}).r) fail(`${w}px: the printer name has no room`); else { const p = r.items.find(a => /pname/.test(a.n)); if (p.r - p.l < 20) fail(`${w}px: the printer name is squeezed to nothing`); }
  if (!r.ids.some(x => /aib/.test(x))) fail(`${w}px: the eye is not in the header`);
}
ws.close(); proc.kill();
console.log(`layout checks: ${bad} problem(s)`);
process.exit(bad ? 1 : 0);
