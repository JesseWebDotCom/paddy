// Screenshots of every home state in both themes at 1280 x 720 from the demo scenarios, the owner's target page next to our printing page,
// and a contact sheet. Nothing is sent to a printer: the server must be a --demo one.
//   node tools/polished_shots.mjs <chrome> <base url> <profile dir> <out dir> [target html]
// Writes <out>/<theme>-<name>.png, <out>/target.png, <out>/side-by-side-<theme>.png and <out>/sheet.png.
import { spawn } from 'node:child_process';
import { writeFileSync, mkdirSync, readFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

const [chrome, base, profile, out, target] = process.argv.slice(2);
mkdirSync(out, { recursive: true });
const port = 9700 + Math.floor(Math.random() * 200);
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
await cdp('Emulation.setDeviceMetricsOverride', { width: 1280, height: 720, deviceScaleFactor: 1, mobile: false });

const SHOTS = [
  ['1-printing', 'printing', 0], ['2-warming', 'warming', 0], ['3-ready-hot', 'ready-hot', 0], ['4-done-hot', 'finished-hot', 0], ['5-done-cool', 'finished-cool', 0],
  ['6-warning', 'ai-warning', 0], ['7-error', 'ai-error', 0], ['8-ready-cool', 'idle', 0], ['9-paused', 'paused', 0], ['10-failed', 'failed', 0],
  ['11-page2-printer', 'printing', 1], ['12-page3-print', 'printing', 2], ['13-page4-camera', 'printing', 3],
  ['14-more-sheet', 'printing', 0, 'more'], ['15-saver-printing', 'printing', 0, 'saver'], ['16-saver-warning', 'ai-warning', 0, 'saver'], ['17-saver-error', 'ai-error', 0, 'saver'],
];
const names = [];
for (const theme of ['dark', 'light']) {
  await cdp('Page.navigate', { url: base + '/' }); await sleep(1500);
  await js(`localStorage.setItem('paddy.help','done');localStorage.setItem('paddy.anim','0');localStorage.setItem('paddy.theme','${theme}')`);
  for (const [name, scen, pg, extra] of SHOTS) {
    await fetch(`${base}/demo/scenario?name=${scen}`, { method: 'POST' });
    await cdp('Page.navigate', { url: base + '/' }); await sleep(2600);
    await js(`S.queue&&(S.queue.awaitingClear=false);S.qdismiss=true;S.sheet=null;S.hp=${pg};S.anim=false;S.more=${extra === 'more'};render()`);
    if (extra === 'saver') await js(`S.saverAt=Date.now();setStage('dim');render()`);
    await sleep(500);
    await shot(`${theme}-${name}.png`); if (theme === 'dark') names.push(name);
  }
}
if (target) {
  await cdp('Page.navigate', { url: pathToFileURL(target).href }); await sleep(1500);
  await js(`(()=>{const s=document.createElement('style');s.textContent='.app{padding:0;max-width:none}.top,.nav,.foot{display:none!important}.stage{width:1280px;height:720px;aspect-ratio:auto;padding:0;border:0;border-radius:0;margin:0;box-shadow:none}.display{border-radius:0}body{overflow:hidden}';document.head.appendChild(s)})()`);
  await sleep(300); await shot('target.png');
}
// side by side and the contact sheet: HTML pages with the PNGs, rendered by Chrome
const img = f => 'data:image/png;base64,' + readFileSync(`${out}/${f}`).toString('base64');
const render = async (html, file, w, h) => {
  await cdp('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile: false });
  await cdp('Page.navigate', { url: 'about:blank' }); await sleep(200);
  await js(`document.open();document.write(${JSON.stringify(html)});document.close()`); await sleep(1200);
  await shot(file);
};
if (target) for (const theme of ['dark', 'light']) await render(`<body style="margin:0;background:#444;font:600 20px sans-serif;color:#fff"><div style="display:flex;gap:8px"><div><div style="padding:6px">Ours (${theme})</div><img src="${img(theme + '-1-printing.png')}" width="1280"></div><div><div style="padding:6px">Target page (dark)</div><img src="${img('target.png')}" width="1280"></div></div></body>`, `side-by-side-${theme}.png`, 2576, 760);
for (const theme of ['dark', 'light']) {
  const cells = SHOTS.map(([n]) => `<figure style="margin:0"><img src="${img(theme + '-' + n + '.png')}" width="640"><figcaption style="color:#ddd;font:14px sans-serif;padding:2px 4px">${n}</figcaption></figure>`).join('');
  await render(`<body style="margin:0;background:#222"><div style="display:grid;grid-template-columns:repeat(3,640px);gap:6px;padding:6px">${cells}</div></body>`, theme === 'dark' ? 'sheet.png' : 'sheet-light.png', 1950, Math.ceil(SHOTS.length / 3) * 400 + 20);
}
ws.close(); proc.kill();
console.log('shots in ' + out);
