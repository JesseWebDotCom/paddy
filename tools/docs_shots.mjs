// Web screenshots for the docs, one for every home state, page, sheet, screen and theme, from the demo server only.
//   node tools/docs_shots.mjs <chrome> <base url> <out dir> <profile dir>
// Used by tools/screenshots.sh (make screenshots). The clock is frozen at 2:00 PM on 15 June so "Ready by" does not change between runs.
// Never point it at a real server: it sets demo scenarios and an AI Watch test server (demo data only).
import { spawn } from 'node:child_process';
import { writeFileSync } from 'node:fs';
import { createServer } from 'node:http';

const [chrome, base, out, profile] = process.argv.slice(2);
const port = 9400 + Math.floor(Math.random() * 400);
const proc = spawn(chrome, ['--headless=new', `--remote-debugging-port=${port}`, `--user-data-dir=${profile}`,
  '--hide-scrollbars', '--no-first-run', '--disable-gpu', 'about:blank'], { stdio: 'ignore' });
const sleep = ms => new Promise(r => setTimeout(r, ms));
let targets;
for (let i = 0; i < 50; i++) {
  try { targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json(); if (targets.some(t => t.type === 'page')) break; } catch {}
  await sleep(200);
}
const ws = new WebSocket(targets.find(t => t.type === 'page').webSocketDebuggerUrl);
await new Promise(r => (ws.onopen = r));
let id = 0; const pending = new Map();
ws.onmessage = e => { const m = JSON.parse(e.data); if (m.id && pending.has(m.id)) { pending.get(m.id)(m); pending.delete(m.id); } };
const cdp = (method, params = {}) => new Promise(res => { const i = ++id; pending.set(i, res); ws.send(JSON.stringify({ id: i, method, params })); });
const js = async expr => (await cdp('Runtime.evaluate', { expression: expr, awaitPromise: true, returnByValue: true })).result?.result?.value;

// A pretend vision server that says "looks fine", so the AI Watch settings page shows a working setup. Demo data only.
let vis;
async function watchOn() {
  if (!vis) {
    vis = createServer((req, res) => {
      req.resume();
      const t = JSON.stringify({ status: 'ok', problem: 'none', confidence: 0.92, class: 'print', reason: 'The print looks fine.' });
      res.setHeader('Content-Type', 'application/json');
      res.end(JSON.stringify({ choices: [{ message: { content: t } }] }));
    }).listen(0, '127.0.0.1');
    await new Promise(r => vis.once('listening', r));
  }
  const H = { 'X-Paddy': '1', 'Content-Type': 'application/json' };
  await fetch(`${base}/api/watch`, { method: 'POST', headers: H, body: JSON.stringify({ on: true, provider: 'openai', url: `http://127.0.0.1:${vis.address().port}`, model: 'demo-vision', minutes: 3, threshold: 'warning' }) });
  for (let i = 0; i < 2; i++) await fetch(`${base}/api/watch/test`, { method: 'POST', headers: H, body: '{}' });
}

const FREEZE = `(()=>{const D=Date,f=new D(2026,5,15,14,0,0).getTime(),s=D.now();class F extends D{constructor(...a){a.length?super(...a):super(f+(D.now()-s))}static now(){return f+(D.now()-s)}}window.Date=F})()`;
await cdp('Page.enable');
await cdp('Page.addScriptToEvaluateOnNewDocument', { source: FREEZE });

const D = { w: 1280, h: 720 }, T = { w: 1280, h: 1040 }, // T: a tall settings page
   P = { w: 844, h: 390, mobile: true }; // P: an iPhone held sideways, the shape the home page is drawn for
// file, demo scenario, then options: theme, size, page (0 to 3), extra (more, heat, ai, saver), screen
const J = (file, scenario, o = {}) => [file, { scenario, theme: 'light', ...D, ...o }];
const jobs = [
  // the main page, every state (light), plus dark for the main one
  J('web-home-printing-dark.png', 'printing', { theme: 'dark' }),
  J('web-home-printing-light.png', 'printing'),
  J('web-home-printing-abs-light.png', 'printing-abs'),
  J('web-home-warming-light.png', 'warming'),
  J('web-home-ready-light.png', 'idle'),
  J('web-home-ready-warm-light.png', 'warm-plate', { waitBed: [40.5, 43.2] }), // caught while the plate cools through the warm band
  J('web-home-ready-hot-light.png', 'ready-hot'),
  J('web-home-paused-light.png', 'paused'),
  J('web-home-finished-hot-light.png', 'finished-hot'),
  J('web-home-finished-cool-light.png', 'finished-cool'),
  J('web-home-error-light.png', 'failed'),
  J('web-home-ai-watching-light.png', 'ai-watching'),
  J('web-home-ai-warning-light.png', 'ai-warning'),
  J('web-home-ai-warning-dark.png', 'ai-warning', { theme: 'dark' }),
  J('web-home-ai-error-light.png', 'ai-error'),
  J('web-home-ai-down-light.png', 'ai-down'),
  J('web-home-safety-heat-light.png', 'safety-heat'),
  // the swipe pages
  J('web-page-printer-light.png', 'printing', { page: 1 }),
  J('web-page-print-light.png', 'printing', { page: 2 }),
  J('web-page-camera-light.png', 'printing', { page: 3 }),
  // sheets
  J('web-sheet-more-light.png', 'printing', { extra: 'more' }),
  J('web-sheet-temperature-light.png', 'printing', { extra: 'heat' }),
  J('web-sheet-ai-light.png', 'ai-warning', { extra: 'ai' }),
  J('web-saver-clock-dark.png', 'printing', { theme: 'dark', extra: 'saver' }),
  // settings and other screens
  J('web-screen-display-light.png', 'idle', { ...T, screen: 'display' }),
  J('web-screen-units-light.png', 'idle', { ...T, screen: 'sounds' }),
  J('web-screen-ai-watch-light.png', 'printing', { ...T, screen: 'watch', watch: true }),
  J('web-screen-ai-watch-options-light.png', 'printing', { ...T, screen: 'watch', watch: true, scrollText: 'Look every' }),
  J('web-screen-history-light.png', 'idle', { ...T, screen: 'history' }),
  J('web-screen-library-light.png', 'idle', { ...T, screen: 'library' }),
  J('web-screen-menu-light.png', 'idle', { ...T, screen: 'settings' }),
  J('web-screen-about-light.png', 'idle', { ...D, screen: 'about' }),
  J('web-screen-filaments-light.png', 'idle', { ...T, screen: 'filaments' }),
  J('web-screen-timelapse-light.png', 'idle', { ...T, screen: 'timelapse' }),
  J('web-screen-tips-light.png', 'idle', { ...T, screen: 'tips' }),
  // a phone held sideways
  J('web-phone-printing-light.png', 'printing', P),
  J('web-phone-printing-dark.png', 'printing', { ...P, theme: 'dark' }),
  J('web-phone-ai-warning-light.png', 'ai-warning', P),
  J('web-phone-ready-hot-light.png', 'ready-hot', P),
];

async function shot(file, { scenario, theme, w, h, mobile, page, extra, screen, watch, waitBed, scrollText }) {
  await fetch(`${base}/demo/scenario?name=${scenario}`, { method: 'POST' });
  if (watch) await watchOn();
  await cdp('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile: !!mobile });
  await cdp('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: theme }] });
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(1200);
  await js(`localStorage.setItem('paddy.theme','${theme}');localStorage.setItem('paddy.anim','0');localStorage.setItem('paddy.help','done');localStorage.setItem('paddy.tips',JSON.stringify(GD.tips.map(t=>t.id)))`);
  await fetch(`${base}/api/queue/dismiss`, { method: 'POST' });
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(2600);
  await js(`S.queue&&(S.queue.awaitingClear=false);S.qdismiss=true;S.sheet=null;S.hp=${page || 0};S.anim=false;S.more=${extra === 'more'};render()`);
  if (extra === 'heat') await js(`S.hs={k:'nozzle',v:S.nozzle[1]};S.sheet='heat';render()`);
  if (extra === 'ai') await js(`S.sheet='ai';render();const st=document.createElement('style');st.textContent='.wframe{display:none!important}';document.head.appendChild(st)`); // the demo has no alert picture, so the sheet would show a broken one
  if (extra === 'saver') await js(`S.saverAt=Date.now();setStage('dim');render()`);
  await sleep(500);
  if (waitBed) for (let i = 0; i < 100; i++) { const b = await js('S.bed[0]'); if (b >= waitBed[0] && b <= waitBed[1]) break; await sleep(300) }
  if (waitBed) await sleep(700);
  if (screen) { await js(`go('${screen}')`); await sleep(3500); if (scrollText) { await js(`(()=>{const w=[...document.querySelectorAll('.card,.lbl,b')].find(e=>e.textContent.trim().startsWith(${JSON.stringify(scrollText)}));if(w)w.scrollIntoView({block:'start'})})()`); await sleep(600); } }
  const r = await cdp('Page.captureScreenshot', { format: 'png' });
  writeFileSync(`${out}/${file}`, Buffer.from(r.result.data, 'base64'));
  console.log('wrote', file);
}

const only = process.env.ONLY ? process.env.ONLY.split(',') : null;
jobs.sort((a, b) => !!a[1].watch - !!b[1].watch); // the pretend AI server is set up last so it does not touch the other pictures
for (const [f, o] of jobs) if (!only || only.includes(f)) await shot(f, o);
ws.close(); proc.kill(); if (vis) vis.close();
