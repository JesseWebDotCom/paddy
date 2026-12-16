// Paging check: the home screens turn pages with a finger, a mouse, a trackpad, the keys and the buttons, on a phone, an iPad and a desktop.
//   node tools/paging_check.mjs <chrome> <base url> <profile dir> [screenshot dir]
// Real touch comes from Chrome's DevTools protocol (Input.dispatchTouchEvent with touch emulation on), so the page sees pointer events of type touch.
// It checks: swipe left and right; tap each page dot (48 screen px square); the edge chevrons (tablet and desktop only); arrow keys, Page Up and Page Down;
// one page per trackpad gesture; no ghost click after a swipe that starts on a button; a tap on that button afterwards works; and the first-run
// welcome card does not stop any of it. Pass a screenshot dir to save each page after swiping. Needs a --demo server.
import { spawn } from 'node:child_process';
import { writeFileSync, mkdirSync } from 'node:fs';

const [chrome, base, profile, shots] = process.argv.slice(2);
if (shots) mkdirSync(shots, { recursive: true });
const port = 9200 + Math.floor(Math.random() * 150);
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
const shot = async file => { if (!shots) return; const r = await cdp('Page.captureScreenshot', { format: 'png' }); writeFileSync(`${shots}/${file}`, Buffer.from(r.result.data, 'base64')); };

let bad = 0, checked = 0;
const check = (ok, m) => { checked++; if (!ok) { bad++; console.log('paging: ' + m); } };
const page = () => js('S.hp||0');
const rectOf = sel => js(`(()=>{const e=document.querySelector(${JSON.stringify(sel)});if(!e)return null;const b=e.getBoundingClientRect();return{x:b.left+b.width/2,y:b.top+b.height/2,w:b.width,h:b.height,l:b.left,r:b.right}})()`);

// ---- input helpers ----
async function touch(points, stepMs = 16) { // points: [[x,y],...] first is touch down, last is touch up
  const tp = (x, y) => [{ x, y, id: 1, radiusX: 4, radiusY: 4, force: 1 }];
  await cdp('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: tp(...points[0]) });
  for (const p of points.slice(1, -1)) { await sleep(stepMs); await cdp('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: tp(...p) }); }
  await sleep(stepMs);
  await cdp('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
}
const swipe = async (x0, y0, x1, y1, n = 10) => { const pts = []; for (let i = 0; i <= n; i++) pts.push([x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n]); await touch(pts); await sleep(450); };
const tap = async (x, y) => { await touch([[x, y], [x, y]], 40); await sleep(450); };
const mouse = async (type, x, y, extra = {}) => cdp('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: type === 'mouseReleased' ? 0 : 1, clickCount: 1, ...extra });
const click = async (x, y) => { await cdp('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y }); await mouse('mousePressed', x, y); await sleep(40); await mouse('mouseReleased', x, y); await sleep(450); };
const key = async (k, code, vk) => { await cdp('Input.dispatchKeyEvent', { type: 'keyDown', key: k, code, windowsVirtualKeyCode: vk }); await cdp('Input.dispatchKeyEvent', { type: 'keyUp', key: k, code, windowsVirtualKeyCode: vk }); await sleep(300); };

async function load(w, h, mobile, welcome) {
  await cdp('Emulation.setDeviceMetricsOverride', { width: w, height: h, deviceScaleFactor: 1, mobile });
  await cdp('Emulation.setTouchEmulationEnabled', { enabled: mobile, maxTouchPoints: 5 });
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(1500);
  await js(welcome ? `localStorage.removeItem('paddy.help');localStorage.removeItem('paddy.helpskips');localStorage.setItem('paddy.anim','0')` : `localStorage.setItem('paddy.help','done');localStorage.setItem('paddy.anim','0')`);
  await fetch(`${base}/demo/scenario?name=printing`, { method: 'POST' });
  await cdp('Page.navigate', { url: base + '/' });
  await sleep(2600);
  await js(`S.queue&&(S.queue.awaitingClear=false);S.qdismiss=true;S.sheet=null;S.hp=0;render()`);
  await sleep(300);
}
const dotTarget = async k => { const r = await rectOf(`.hs .pgd[data-v="${k}"]`); return r; };

async function touchSuite(name, w, h, welcome) {
  await load(w, h, true, welcome);
  const tag = `${name} ${w}x${h}${welcome ? ' with the welcome card' : ''}`;
  await cdp('Page.bringToFront');
  if (welcome) check(await js(`!!document.querySelector('.welc')`), `${tag}: the welcome card should be showing`);
  else check(!(await js(`!!document.querySelector('.welc')`)), `${tag}: no welcome card expected`);
  const y = Math.round(h * (w < 600 ? 0.3 : 0.42));
  // swipe left x3 pages forward, then right x3 back
  for (let k = 1; k <= 3; k++) { await swipe(w * 0.85, y, w * 0.15, y); check(await page() === k, `${tag}: swipe left should show page ${k + 1}, shows ${await page() + 1}`); await shot(`${name}${welcome ? '-welcome' : ''}-page${k + 1}-after-swipe.png`); }
  await swipe(w * 0.85, y, w * 0.15, y); check(await page() === 3, `${tag}: swipe left on the last page stays on it`);
  for (let k = 2; k >= 0; k--) { await swipe(w * 0.15, y, w * 0.85, y); check(await page() === k, `${tag}: swipe right should show page ${k + 1}, shows ${await page() + 1}`); }
  await shot(`${name}${welcome ? '-welcome' : ''}-page1-after-swipe-back.png`);
  // a short fast flick (under the distance rule) also pages
  await swipe(w * 0.6, y, w * 0.45, y, 4); check(await page() === 1, `${tag}: a fast short flick should page, page is ${await page() + 1}`);
  await swipe(w * 0.45, y, w * 0.6, y, 4);
  // tap every dot, in a scrambled order
  for (const k of [2, 0, 3, 1, 0]) {
    const d = await dotTarget(k);
    check(d && d.h >= 47.5 && d.w >= (h > w ? 47.5 : 20), `${tag}: dot ${k + 1} is ${d && Math.round(d.w)}x${d && Math.round(d.h)} screen px, needs 48 tall (48 wide on a tall screen, at least 20 wide beside a wide one)`);
    if (!d) continue;
    await tap(d.x, d.y);
    check(await page() === k, `${tag}: tapping dot ${k + 1} shows page ${await page() + 1}`);
  }
  // chevrons: tablets show them, a narrow phone does not
  const ch = await rectOf('.hs .pgc.r'); const shown = await js(`(()=>{const e=document.querySelector('.hs .pgc.r');return !!e&&getComputedStyle(e).display!=='none'})()`);
  if (w >= 600) {
    check(shown, `${tag}: the next-page chevron should show`);
    if (ch && shown) { await tap(ch.x, ch.y); check(await page() === 1, `${tag}: tapping the right chevron shows page 2, shows ${await page() + 1}`); const l = await rectOf('.hs .pgc.l'); await tap(l.x, l.y); check(await page() === 0, `${tag}: tapping the left chevron goes back to page 1`); }
  } else check(!shown, `${tag}: chevrons are hidden on a narrow phone`);
  // ghost click: swipe that starts ON a button must not press it; a tap afterwards must
  await js(`S.hp=0;render()`); await sleep(300);
  const b = await rectOf('.hs .hbt:not(.off):last-of-type') || await rectOf('.hs .hbt:not(.off)');
  const stateKey = `S.screen+'|'+S.sheet+'|'+!!S.more`;
  const before = await js(stateKey);
  await swipe(b.x + 5, b.y, Math.max(8, b.x - w * 0.5), b.y);
  const afterSwipe = await js(stateKey);
  check(afterSwipe === before, `${tag}: a swipe that starts on a button pressed it (${afterSwipe})`);
  check(await page() === 1, `${tag}: a swipe that starts on a button should still page`);
  await js(`S.hp=0;render()`); await sleep(300);
  const b2 = await rectOf('.hs .hbt:not(.off):last-of-type') || await rectOf('.hs .hbt:not(.off)');
  await tap(b2.x, b2.y);
  const afterTap = await js(stateKey);
  check(afterTap !== before, `${tag}: a tap on the button after the swipe did nothing (${afterTap})`);
  await js(`S.sheet=null;S.more=false;S.screen='home';S.stack=[];S.hp=0;render()`); await sleep(300);
}

async function desktopSuite(welcome) {
  const w = 1280, h = 720, tag = `desktop ${w}x${h}${welcome ? ' with the welcome card' : ''}`;
  await load(w, h, false, welcome);
  await js(`S.hp=0;render()`); await sleep(300);
  // mouse drag
  await cdp('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 900, y: 300 });
  await mouse('mousePressed', 900, 300); for (let i = 1; i <= 10; i++) { await sleep(16); await mouse('mouseMoved', 900 - i * 60, 300); } await mouse('mouseReleased', 300, 300); await sleep(450);
  check(await page() === 1, `${tag}: a mouse drag should page, page is ${await page() + 1}`);
  // dots
  for (const k of [3, 0, 2]) { await sleep(450); /* the page slide of the last step must finish: a click during it is ignored, which made this check flaky */ const d = await dotTarget(k); await click(d.x, d.y); await sleep(150); check(await page() === k, `${tag}: clicking dot ${k + 1} shows page ${await page() + 1}`); await shot(`desktop${welcome ? '-welcome' : ''}-page${k + 1}-after-dot.png`); }
  // chevrons
  const r = await rectOf('.hs .pgc.r'), l = await rectOf('.hs .pgc.l');
  check(r && l, `${tag}: chevrons exist`);
  await js(`S.hp=1;render()`); await sleep(300);
  const r1 = await rectOf('.hs .pgc.r'); await click(r1.x, r1.y); await sleep(500); check(await page() === 2, `${tag}: right chevron shows page 3, shows ${await page() + 1}`);
  const l1 = await rectOf('.hs .pgc.l'); await click(l1.x, l1.y); await sleep(500); check(await page() === 1, `${tag}: left chevron goes back to page 2`);
  await js(`S.hp=0;render()`); await sleep(300);
  check(await js(`getComputedStyle(document.querySelector('.hs .pgc.l')).display==='none'`), `${tag}: no left chevron on the first page`);
  // keys
  await key('ArrowRight', 'ArrowRight', 39); check(await page() === 1, `${tag}: ArrowRight pages forward`);
  await key('PageDown', 'PageDown', 34); check(await page() === 2, `${tag}: Page Down pages forward`);
  await key('ArrowLeft', 'ArrowLeft', 37); check(await page() === 1, `${tag}: ArrowLeft pages back`);
  await key('PageUp', 'PageUp', 33); check(await page() === 0, `${tag}: Page Up pages back`);
  await key('PageUp', 'PageUp', 33); check(await page() === 0, `${tag}: Page Up on the first page stays`);
  // trackpad: a long burst of sideways wheel events is ONE page; a second burst after a pause is the next
  const burst = async (sign, n) => { for (let i = 0; i < n; i++) { await cdp('Input.dispatchMouseEvent', { type: 'mouseWheel', x: 640, y: 300, deltaX: sign * (i < 6 ? 30 : 4), deltaY: 2 }); await sleep(16); } await sleep(500); };
  await burst(1, 40); check(await page() === 1, `${tag}: one trackpad swipe pages once, page is ${await page() + 1}`);
  await burst(1, 40); check(await page() === 2, `${tag}: the next trackpad swipe pages once more, page is ${await page() + 1}`);
  await burst(-1, 40); check(await page() === 1, `${tag}: a trackpad swipe back pages back, page is ${await page() + 1}`);
  for (let i = 0; i < 20; i++) { await cdp('Input.dispatchMouseEvent', { type: 'mouseWheel', x: 640, y: 300, deltaX: 0, deltaY: 80 }); await sleep(16); }
  check(await page() === 1, `${tag}: vertical wheel does not page`);
  // keys do nothing while typing in a field
  await js(`(()=>{const i=document.createElement('input');i.id='tmpin';document.body.appendChild(i);i.focus()})()`);
  await key('ArrowRight', 'ArrowRight', 39); check(await page() === 1, `${tag}: arrow keys in a text field do not page`);
  await js(`document.getElementById('tmpin').remove()`);
}

await cdp('Page.enable');
await touchSuite('phone', 390, 844, true);
await touchSuite('phone', 390, 844, false);
await touchSuite('ipad', 820, 1180, true);
await touchSuite('ipad', 1180, 820, false);
await cdp('Emulation.setTouchEmulationEnabled', { enabled: false });
await desktopSuite(true);
await desktopSuite(false);
ws.close(); proc.kill();
console.log(`paging checks: ${checked} checked, ${bad} problem(s)`);
process.exit(bad ? 1 : 0);
