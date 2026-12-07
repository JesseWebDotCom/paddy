// Screenshots of the home screens from the demo scenarios at 1280 x 720, next to the mock frames they are built to (design/mockups/home-v26.html).
//   node tools/home_shots.mjs <chrome> <base url> <profile dir> <out dir> [mock html]
// Writes <out>/web-<name>.png for every state, and <out>/mock-<n>.png for the mock's frames when the mock is given (the mock loads its icon
// font from a CDN, so mock shots need a network). Nothing is sent to a printer: the server must be a --demo one.
import { spawn } from 'node:child_process';
import { writeFileSync, mkdirSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

const [chrome, base, profile, out, mock] = process.argv.slice(2);
mkdirSync(out, { recursive: true });
const port = 9800 + Math.floor(Math.random() * 300);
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
const shot = async file => { const r = await cdp('Page.captureScreenshot', { format: 'png' }); writeFileSync(`${out}/${file}`, Buffer.from(r.result.data, 'base64')); };
await cdp('Page.enable');
const VW = +(process.env.WIDTH || 1280), VH = +(process.env.HEIGHT || 720);
await cdp('Emulation.setDeviceMetricsOverride', { width: VW, height: VH, deviceScaleFactor: 1, mobile: VW < 600 });

// [file name, demo scenario, page (0 to 3), saver?, extra script run after the screen is up]
const SHOTS = [
  ['1-printing', 'printing', 0], ['2-warming', 'warming', 0], ['3-ready-hot', 'ready-hot', 0], ['4-done-hot', 'finished-hot', 0], ['5-done-cool', 'finished-cool', 0],
  ['6-warning', 'ai-warning', 0], ['7-error', 'ai-error', 0], ['8-page2-printer', 'printing', 1], ['9-page3-print', 'printing', 2], ['9b-page4-camera', 'printing', 3],
  ['10-saver-printing', 'printing', 0, true], ['11-saver-warning', 'ai-warning', 0, true], ['12-saver-error', 'ai-error', 0, true], ['13-ready-cool', 'idle', 0], ['14-paused', 'paused', 0], ['15-failed', 'failed', 0],
];
await cdp('Page.navigate', { url: base + '/' });
await sleep(1500);
await js(`localStorage.setItem('paddy.help','done');localStorage.setItem('paddy.anim','0')`);
for (const [name, scen, pg, saver] of process.env.SKIPWEB ? [] : SHOTS) {
  await fetch(`${base}/demo/scenario?name=${scen}`, { method: 'POST' });
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(2600);
  await js(`S.queue&&(S.queue.awaitingClear=false);S.qdismiss=true;S.sheet=null;S.hp=${pg};S.anim=false;render()`);
  if (saver) await js(`S.saverAt=Date.now();setStage('dim');render()`);
  await sleep(500);
  await shot(`web-${name}.png`);
  console.log('web-' + name);
}
if (mock) {
  await cdp('Page.navigate', { url: pathToFileURL(mock).href });
  await sleep(2500);
  const n = await js(`document.querySelectorAll('#g > div').length`);
  for (let k = 0; k < n; k++) {
    await js(`(()=>{document.querySelector('.leg').style.display='none';const g=document.getElementById('g');g.style.cssText='display:block;padding:0;margin:0;max-width:none';
      document.body.style.background='#000';[...g.children].forEach((d,i)=>{d.style.display=i===${k}?'block':'none';d.querySelector('.cap').style.display='none';const v=d.querySelector('.vp');v.style.cssText='width:1280px;height:720px;border-radius:0;aspect-ratio:auto;overflow:hidden;position:relative'});fit()})()`);
    await sleep(300);
    await shot(`mock-${k + 1}.png`);
    console.log('mock-' + (k + 1));
  }
}
ws.close(); proc.kill();
