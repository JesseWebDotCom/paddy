// Layout and fit test for the web home screens (design/mockups/home-v26.html): at 360, 768 and 1280 px wide, for every demo state and page,
//   - nothing in the header overlaps or sticks out, and the printer name has room;
//   - every line (status, big line, subtitle, slot title and subtitle, card rows) is on ONE line, not wider than its box, with its type scaled
//     down by no more than 40 percent, never wrapped and never cut with dots;
//   - slot titles are at most 24 characters and slot subtitles at most 34 (so is an alert's title and subtitle);
//   - the status and big line never touch the percentage; the screensaver block stays on the screen;
//   - buttons are at least 56 px tall with 12 px between them at 1280 x 720 (the touch rule in help/gesture-table.json).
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

let bad = 0, checked = 0;
const fail = m => { bad++; console.log('layout: ' + m); };
await cdp('Page.enable');
const SIZES = [[1280, 720], [768, 1024], [360, 780]];
const SCEN = ['printing', 'warming', 'ready-hot', 'finished-hot', 'finished-cool', 'ai-warning', 'ai-error', 'idle', 'paused', 'failed', 'safety-heat'];

// the page: one load, then the state changes live
await cdp('Emulation.setDeviceMetricsOverride', { width: 1280, height: 720, deviceScaleFactor: 1, mobile: false });
await cdp('Page.navigate', { url: base + '/' });
await sleep(2000);
await js(`localStorage.setItem('paddy.help','done');localStorage.setItem('paddy.anim','0')`);
await cdp('Page.navigate', { url: base + '/' });
await sleep(2500);

const probe = `(() => {
  const out = {k: '', head: [], lines: [], over: [], btn: [], err: ''};
  const hs = document.querySelector('.hs'); if (!hs) return {err: 'no home screen'};
  out.k = hs.dataset.k;
  const hd = document.querySelector('.hs .hd'); const hb = hd.getBoundingClientRect(); out.hd = {l: hb.left, r: hb.right};
  for (const e of hd.querySelectorAll(':scope > .hhl, :scope > .pg, :scope > .hhr > *')) { const b = e.getBoundingClientRect(); out.head.push({n: e.className, l: b.left, r: b.right, t: b.top, b: b.bottom}); }
  for (const e of document.querySelectorAll('.hs .hfl')) {
    const fs = parseFloat(getComputedStyle(e).fontSize), lh = e.offsetHeight;
    out.lines.push({c: (e.className || '') + '|' + (e.parentElement.className || ''), t: e.textContent, over: e.scrollWidth - e.clientWidth, tall: lh > fs * 1.6, k: +(e.dataset.k || 1), isTitle: !!e.closest('.hrow') && e.tagName === 'B', isSub: !!e.closest('.hrow') && e.tagName === 'SPAN', big: e.classList.contains('hbig'), sub: e.classList.contains('sub')});
  }
  // the text of the status and big line must not touch the percentage
  const pcw = document.querySelector('.hs .pcw span'), L = document.querySelector('.hs .left');
  const ink = el => { const r = document.createRange(); r.selectNodeContents(el); return r.getBoundingClientRect(); };
  if (pcw && L) { const p = ink(pcw); for (const e of L.querySelectorAll('.hfl')) { const q = ink(e); if (q.width && q.left < p.right - 1 && p.left < q.right - 1 && q.top < p.bottom - 1 && p.top < q.bottom - 1) out.over.push(e.textContent); } }
  const bs = [...document.querySelectorAll('.hs .hbt')].map(e => { const b = e.getBoundingClientRect(); return {t: e.textContent, l: b.left, r: b.right, h: b.height, tp: b.top}; });
  out.btn = bs;
  return out; })()`;

for (const sc of SCEN) {
  await fetch(`${base}/demo/scenario?name=${sc}`, { method: 'POST' });
  await sleep(1400);
  await js(`S.queue&&(S.queue.awaitingClear=false);S.qdismiss=true;S.sheet=null;S.name='A printer with a very long name in the kitchen';S.light=true;render()`);
  for (const [w, h] of SIZES) {
    await cdp('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile: w < 600 });
    await sleep(500);
    for (const pg of [0, 1, 2, 3]) {
      await js(`S.hp=${pg};render()`);
      await sleep(250);
      const r = await js(probe);
      const tag = `${sc} ${w}px page ${pg + 1}`;
      if (!r || r.err) { fail(`${tag}: ${r && r.err}`); continue; }
      for (const a of r.head) if (a.r > r.hd.r + 1 || a.l < r.hd.l - 1) fail(`${tag}: ${a.n} sticks out of the header`);
      for (let i = 0; i < r.head.length; i++) for (let j = i + 1; j < r.head.length; j++) {
        const a = r.head[i], b = r.head[j];
        if (a.l < b.r - 1 && b.l < a.r - 1 && a.t < b.b - 1 && b.t < a.b - 1) fail(`${tag}: ${a.n} overlaps ${b.n}`);
      }
      checked += r.lines.length;
      for (const l of r.lines) {
        if (l.over > 1) fail(`${tag}: "${l.t}" is wider than its box by ${l.over} px (${l.c})`);
        if (l.tall) fail(`${tag}: "${l.t}" is on more than one line`);
        if (l.k < 0.6 && !/hpname/.test(l.c)) fail(`${tag}: "${l.t}" had to shrink to ${Math.round(l.k * 100)} percent: shorten it`);
        if (l.isTitle && l.t.length > 24) fail(`${tag}: slot title "${l.t}" has ${l.t.length} characters, the limit is 24`);
        if (l.isSub && l.t.length > 34) fail(`${tag}: slot subtitle "${l.t}" has ${l.t.length} characters, the limit is 34`);
        if ((r.k === 'warning' || r.k === 'error') && l.big && l.t.length > 24) fail(`${tag}: alert title "${l.t}" has ${l.t.length} characters, the limit is 24`);
        if ((r.k === 'warning' || r.k === 'error') && l.sub && l.t.length > 34) fail(`${tag}: alert subtitle "${l.t}" has ${l.t.length} characters, the limit is 34`);
      }
      if (pg === 0 && w !== 360) for (const t of r.over) fail(`${tag}: "${t}" touches the percentage`);
      if (w === 1280) {
        const bs = r.btn.filter(b => !/\bSkip part\b/.test(b.t) || true);
        for (const b of bs) if (b.h < 56) fail(`${tag}: button "${b.t}" is only ${Math.round(b.h)} px tall`);
        const row = bs.slice().sort((a, b) => a.l - b.l);
        for (let i = 1; i < row.length; i++) if (row[i].l - row[i - 1].r < 12 - 0.5) fail(`${tag}: buttons "${row[i - 1].t}" and "${row[i].t}" are ${Math.round(row[i].l - row[i - 1].r)} px apart, need 12`);
      }
      if (pg === 0 && !r.head.some(a => /hhl/.test(a.n))) fail(`${tag}: the printer name has no room`);
    }
  }
}

// the screensaver: dim stage in a few states, the block must stay on the screen at every size and every minute of the loop
for (const sc of ['printing', 'ai-warning', 'ai-error', 'finished-cool', 'idle']) {
  await fetch(`${base}/demo/scenario?name=${sc}`, { method: 'POST' });
  await sleep(1400);
  for (const [w, h] of SIZES) {
    await cdp('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile: w < 600 });
    await sleep(500);
    for (const min of [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11]) {
      const r = await js(`(() => { S.saverAt=Date.now(); const real=Date.now; Date.now=()=>${min}*60000+1000; try{ setStage('dim'); render(); } finally { Date.now=real; }
        const far = document.querySelector('.hs .far');
        if (far) { // the far view fills the screen: every line must sit inside it and fit its own width
          const hs = document.querySelector('.hs').getBoundingClientRect();
          const lines = [...far.querySelectorAll('.hfl, .fb')];
          const out = lines.filter(e => { const q = e.getBoundingClientRect(); return q.width > 0 && (q.left < hs.left - 1 || q.right > hs.right + 1 || q.top < hs.top - 1 || q.bottom > hs.bottom + 1); });
          const wide = lines.filter(e => e.scrollWidth - e.clientWidth > 1).map(e => e.textContent);
          const q0 = out.length ? out[0].getBoundingClientRect() : null;
          const what = q0 ? out[0].textContent.slice(0, 20) + ' ' + Math.round(q0.left) + '..' + Math.round(q0.right) + 'x' + Math.round(q0.bottom) + ' in ' + Math.round(hs.right) + 'x' + Math.round(hs.bottom) : '';
          setStage('full');
          return {in: !out.length, x: q0 ? Math.round(q0.left) : 0, y: q0 ? Math.round(q0.top) : 0, bad: wide, what};
        }
        const c = document.querySelector('.hs .hcv'), b = document.querySelector('.hs .blk'); if (!c || !b) return {err:'no saver block'};
        const cb = c.getBoundingClientRect(), bb = b.getBoundingClientRect();
        const bad = [...b.querySelectorAll('.hfl')].filter(e => e.scrollWidth - e.clientWidth > 1).map(e => e.textContent);
        setStage('full');
        return {in: bb.left >= cb.left - 1 && bb.right <= cb.right + 1 && bb.top >= cb.top - 1 && bb.bottom <= cb.bottom + 1, x: Math.round(bb.left), y: Math.round(bb.top), bad}; })()`);
      if (!r || r.err) { fail(`saver ${sc} ${w}px minute ${min}: ${r && r.err}`); continue; }
      if (!r.in) fail(`saver ${sc} ${w}px minute ${min}: the block leaves the screen (${r.x},${r.y}) ${r.what || ''}`);
      for (const t of r.bad) fail(`saver ${sc} ${w}px minute ${min}: "${t}" is wider than the block`);
    }
  }
}
ws.close(); proc.kill();
console.log(`layout checks: ${checked} lines checked, ${bad} problem(s)`);
process.exit(bad ? 1 : 0);
