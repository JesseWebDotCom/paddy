// Drives headless Chrome over the DevTools protocol to take the web screenshots for the docs.
// Used by tools/screenshots.sh:  node tools/screenshots.mjs <chrome> <base url> <out dir> <profile dir>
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

// Print watch: a pretend vision server that always says the print is failing, so the pictures can show a warning. Demo data only.
let vis;
async function watchOn() {
  if (!vis) {
    vis = createServer((req, res) => {
      req.resume();
      const t = JSON.stringify({ status: 'failing', problem: 'spaghetti', confidence: 0.9, reason: 'Loose filament is tangled around the nozzle and the part has come off the plate.' });
      res.setHeader('Content-Type', 'application/json');
      res.end(JSON.stringify({ choices: [{ message: { content: t } }] }));
    }).listen(0, '127.0.0.1');
    await new Promise(r => vis.once('listening', r));
  }
  const H = { 'X-Paddy': '1', 'Content-Type': 'application/json' };
  await fetch(`${base}/api/watch`, { method: 'POST', headers: H, body: JSON.stringify({ on: true, provider: 'openai', url: `http://127.0.0.1:${vis.address().port}`, model: 'demo-vision', minutes: 3, threshold: 'warning' }) });
  for (let i = 0; i < 2; i++) await fetch(`${base}/api/watch/test`, { method: 'POST', headers: H, body: '{}' });
}

async function shot(file, { scenario, theme, w, h, screen, mobile, watch }) {
  await fetch(`${base}/demo/scenario?name=${scenario}`, { method: 'POST' });
  if (watch) await watchOn();
  await cdp('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile: !!mobile });
  await cdp('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: theme }] });
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(1500);
  await js(`localStorage.setItem('paddy.theme','${theme}');localStorage.setItem('paddy.anim','0');localStorage.setItem('paddy.help','done');localStorage.setItem('paddy.tips',JSON.stringify(GD.tips.map(t=>t.id)))`);
  await fetch(`${base}/api/queue/dismiss`, { method: 'POST' });
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(2500);
  await js(`if(S.queue)S.queue.awaitingClear=false;S.qdismiss=true;S.sheet=null;render()`);
  await sleep(500);
  if (screen) { await js(`go('${screen}')`); await sleep(3500); }
  const r = await cdp('Page.captureScreenshot', { format: 'png' });
  writeFileSync(`${out}/${file}`, Buffer.from(r.result.data, 'base64'));
  console.log('wrote', file);
}

await cdp('Page.enable');
const D = { w: 1280, h: 720 }, P = { w: 390, h: 844, mobile: true };
const jobs = [
  ['web-printing-light.png', { scenario: 'printing', theme: 'light', ...D }],
  ['web-printing-dark.png', { scenario: 'printing', theme: 'dark', ...D }],
  ['web-printing-phone-light.png', { scenario: 'printing', theme: 'light', ...P }],
  ['web-printing-phone-dark.png', { scenario: 'printing', theme: 'dark', ...P }],
  ['web-idle-light.png', { scenario: 'idle', theme: 'light', ...D }],
  ['web-filaments-light.png', { scenario: 'idle', theme: 'light', ...D, screen: 'filaments' }],
  ['web-library-light.png', { scenario: 'idle', theme: 'light', ...D, screen: 'library' }],
  ['web-timelapse-light.png', { scenario: 'idle', theme: 'light', ...D, screen: 'timelapse' }],
  ['web-settings-light.png', { scenario: 'idle', theme: 'light', ...D, screen: 'settings' }],
  ['web-print-watch-light.png', { scenario: 'printing', theme: 'light', ...D, watch: true }],
];
const only = process.env.ONLY ? process.env.ONLY.split(',') : null;
for (const [f, o] of jobs) if (!only || only.includes(f)) await shot(f, o);
ws.close(); proc.kill(); if (vis) vis.close();
