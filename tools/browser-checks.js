// Browser checks for the web app, run against the demo printer.
//
//   paddy --demo --web-dir web --pin 123456
//   open http://localhost:8080 , sign in, open the developer console, paste this file, then run:
//     await Checks.layout()   every screen in every mock state: clipped text, things off screen, overlaps, small buttons
//     await Checks.saver()    the screen saver stages, the roaming clock, and that a touch only wakes
//     await Checks.light()    the light button on the front page
//     await Checks.wording()  the offline wording
//     await Checks.sheetLinks()  a link inside the AI sheet closes it and shows the page
//   Each returns a list of lines that start with PASS, FAIL or the problem found. An empty layout list is a pass.
//   Run layout at 1280x720, a tablet (768x1024) and a phone (375x812); the app reshapes itself.
(() => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const SCREENS = ['home', 'camera', 'details', 'filaments', 'controls', 'settings', 'display', 'sounds', 'history', 'maint', 'move', 'notices', 'alertppl', 'activity', 'photos', 'library', 'queue', 'costs', 'timelapse', 'objects', 'network', 'devices'];
  const SCENARIOS = ['idle', 'preparing', 'printing', 'paused', 'finished', 'failed', 'long-error', 'runout', 'lowfilament', 'ams-many', 'no-ams', 'door-open', 'firmware-update', 'offline', 'offline-code'];
  const DEPENDS = ['home', 'details', 'filaments', 'controls', 'camera', 'move', 'notices', 'network'];

  function audit() {
    const st = document.querySelector('#stage'), wr = document.querySelector('#wrap');
    const sr = st.getBoundingClientRect(), out = [];
    const desc = e => e.tagName.toLowerCase() + (typeof e.className === 'string' && e.className ? '.' + e.className.trim().split(/\s+/).join('.') : '') + (e.dataset && e.dataset.act ? '[' + e.dataset.act + (e.dataset.v ? ':' + e.dataset.v : '') + ']' : '') + ' "' + (e.textContent || '').trim().slice(0, 22) + '"';
    const all = [...st.querySelectorAll('*')].filter(e => !e.closest('svg') || e.tagName === 'svg');
    const sheet = !!st.querySelector('.ovl');
    for (const e of all) {
      const r = e.getBoundingClientRect();
      if (!r.width || !r.height) continue;
      const cs = getComputedStyle(e);
      if (cs.visibility === 'hidden' || cs.display === 'none') continue;
      if (!e.closest('.ovl') && !e.closest('.cf,.okpulse,.pulse') && (r.right > sr.right + 2 || r.bottom > sr.bottom + 2 || r.left < sr.left - 2 || r.top < sr.top - 2)) out.push('outside ' + desc(e));
      if (e.children.length === 0 && (e.textContent || '').trim() && e.clientWidth > 0 && (e.scrollWidth > e.clientWidth + 2 || e.scrollHeight > e.clientHeight + 3)) out.push((cs.textOverflow === 'ellipsis' ? 'ellipsis ' : 'clipped ') + desc(e));
      if ((e.tagName === 'BUTTON' || e.dataset.act) && !e.classList.contains('tg') && Math.min(r.width, r.height) < 44) out.push('small ' + desc(e) + ' ' + Math.round(r.width) + 'x' + Math.round(r.height));
    }
    const bs = [...st.querySelectorAll('button,[data-act]')].filter(e => e.getBoundingClientRect().width > 0 && !e.closest('svg') && (!sheet || e.closest('.ovl')));
    for (let i = 0; i < bs.length; i++) for (let j = i + 1; j < bs.length; j++) {
      const a = bs[i], b = bs[j];
      if (a.contains(b) || b.contains(a)) continue;
      const A = a.getBoundingClientRect(), B = b.getBoundingClientRect();
      if (Math.min(A.right, B.right) - Math.max(A.left, B.left) > 4 && Math.min(A.bottom, B.bottom) - Math.max(A.top, B.top) > 4) out.push('overlap ' + desc(a) + ' / ' + desc(b));
    }
    return [...new Set(out)];
  }
  const scenario = async n => {
    await fetch('/demo/scenario?name=' + n, { method: 'POST' });
    await fetch('/api/alerts/dismiss', { method: 'POST', headers: { 'X-Paddy': '1' } });
    await fetch('/api/queue/dismiss', { method: 'POST', headers: { 'X-Paddy': '1' } });
    S.qdismiss = true; S.anim = false; S.idleMin = 0; await sleep(500); S.sheet = null; render();
  };
  const open = async (s, w = 500) => { S.anim = false; S.stack = []; S.sheet = null; S.screen = 'home'; if (s !== 'home') go(s); render(); await sleep(w); return audit(); };

  async function layout() {
    const res = [];
    for (const n of SCENARIOS) { await scenario(n); S.dismissed = false; for (const s of DEPENDS) for (const i of await open(s, 350)) res.push(n + '/' + s + ': ' + i); }
    await scenario('printing');
    for (const s of SCREENS.filter(x => !DEPENDS.includes(x))) for (const i of await open(s, 450)) res.push('printing/' + s + ': ' + i);
    await scenario('printing'); await open('home');
    return res;
  }

  async function saver() {
    const R = [], ok = (n, c) => R.push((c ? 'PASS ' : 'FAIL ') + n);
    await scenario('idle'); await open('home');
    S.idleMin = 2; S.offMin = 10; S.dimLv = 2;
    const cmds = [], of = window.fetch; window.fetch = (u, o) => { if (String(u).includes('/api/cmd')) cmds.push(o && o.body); return of(u, o) };
    try {
      S.lastTouch = Date.now() - 119000; screenTick(); ok('full at 119 s', S.sstage === 'full');
      S.lastTouch = Date.now() - 123000; screenTick(); ok('dim at 123 s', S.sstage === 'dim' && !!document.querySelector('.sblk'));
      ok('says Tap to wake', document.querySelector('.shint')?.textContent === 'Tap to wake');
      let px = S.sx, py = S.sy, moved = 0, inside = true; const st = document.querySelector('#stage');
      for (let i = 0; i < 6; i++) {
        S.hopAt = 0; screenTick(); await sleep(650);
        const b = document.querySelector('.sblk');
        if (Math.abs(S.sx - px) + Math.abs(S.sy - py) >= 100) moved++;
        if (b.style.left !== S.sx + 'px' || b.style.top !== S.sy + 'px') inside = false;
        if (S.sx < 0 || S.sy < 0 || S.sx + 640 > st.offsetWidth || S.sy + 380 > st.offsetHeight) inside = false;
        px = S.sx; py = S.sy;
      }
      ok('clock hops 100 px or more, stays on screen', moved === 6 && inside);
      S.lastTouch = Date.now() - 12 * 60000 - 2000; screenTick();
      ok('screen off after 12 minutes', S.sstage === 'off' && !!document.querySelector('.saver.off') && !document.querySelector('.sblk'));
      const sv = document.querySelector('.saver');
      document.dispatchEvent(new PointerEvent('pointerdown', { bubbles: true }));
      sv.dispatchEvent(new MouseEvent('click', { bubbles: true })); await sleep(100);
      ok('a touch wakes it', S.sstage === 'full' && !document.querySelector('.saver'));
      ok('the waking touch pressed nothing', cmds.length === 0);
      await sleep(600);
      document.dispatchEvent(new PointerEvent('pointerdown', { bubbles: true }));
      document.querySelector('[data-act=light]').dispatchEvent(new MouseEvent('click', { bubbles: true })); await sleep(100);
      ok('the next touch is a normal press', cmds.length === 1 && cmds[0].includes('"light"'));
      await scenario('printing'); await open('home'); S.idleMin = 2; S.offMin = 10;
      S.lastTouch = Date.now() - 90 * 60000; screenTick();
      ok('a running print keeps the dim saver, never black', S.sstage === 'dim');
      const ax = S.sx, ay = S.sy; S.hopAt = 0; screenTick();
      ok('the clock still roams during a print', Math.abs(S.sx - ax) + Math.abs(S.sy - ay) >= 100);
      ok('the status line shows the print', /%/.test(document.querySelector('.sline').textContent));
      await scenario('runout'); await sleep(1500); ok('a runout wakes it', S.sstage === 'full');
      await scenario('printing'); await sleep(800); S.lastTouch = Date.now() - 90 * 60000; screenTick();
      await scenario('failed'); await sleep(1500); ok('a failed print wakes it', S.sstage === 'full');
    } finally { window.fetch = of; }
    return R;
  }

  async function light() {
    const R = [], ok = (n, c) => R.push((c ? 'PASS ' : 'FAIL ') + n);
    for (const n of ['idle', 'printing', 'paused']) {
      await scenario(n); await open('home');
      const b = document.querySelector('[data-act=light]');
      ok(n + ': the light button is on the front page', !!b);
      const was = S.light;
      ok(n + ': it shows the state', b.classList.contains('sel') === was);
      const cmds = [], of = window.fetch; window.fetch = (u, o) => { if (String(u).includes('/api/cmd')) cmds.push(o.body); return of(u, o) };
      b.dispatchEvent(new MouseEvent('click', { bubbles: true })); await sleep(900); window.fetch = of;
      ok(n + ': one tap sends one light command', cmds.length === 1 && JSON.parse(cmds[0]).on === !was);
      ok(n + ': the screen follows the printer', S.light === !was);
    }
    return R;
  }
  // The offline wording: nothing about the server before the browser has any connection, and no "Paddy is offline".
  async function wording() {
    const R = [], ok = (n, c) => R.push((c ? 'PASS ' : 'FAIL ') + n);
    const save = { srv: S.srv, hs: S.hasState, conn: S.conn, pr: S.problem };
    S.srv = false; let h = offline();
    ok("server down says Can't connect", h.includes("Can&#39;t connect") || h.includes("Can't connect"));
    ok('no "Paddy is offline"', !/Paddy is offline/.test(h));
    ok('says it will retry', h.includes('Trying the Paddy server again'));
    Object.defineProperty(navigator, 'onLine', { get: () => false, configurable: true }); h = offline();
    ok('no Wi-Fi: Connecting to Wi-Fi', h.includes('Connecting to Wi-Fi') && h.includes('Just a moment'));
    ok('no Wi-Fi: nothing about the server', !/server|Paddy/i.test(h.replace(/<[^>]*>/g, '')));
    delete navigator.onLine;
    S.srv = true; S.hasState = false; S.conn = 'offline'; render();
    ok('before a connection: no offline card', !document.querySelector('.offl'));
    ok('top bar says Connecting', /Connecting/.test(document.querySelector('.top')?.textContent || ''));
    Object.assign(S, { srv: save.srv, hasState: true, conn: save.conn, problem: save.pr }); render();
    return R;
  }
  // A link inside a sheet closes the sheet and opens the page in front: "Open Health" and "AI Watch settings" in the AI sheet.
  async function sheetLinks() {
    const R = [], ok = (n, c) => R.push((c ? 'PASS ' : 'FAIL ') + n);
    for (const [label, page, sel] of [['Open Health', 'health', '.hhead'], ['AI Watch settings', 'watch', '.scr']]) {
      go('home'); S.stack = []; S.screen = 'home'; S.sheet = 'aisheet'; render(); await sleep(150);
      const b = [...document.querySelectorAll('.sheet button')].find(x => x.textContent.trim() === label);
      if (!b) { R.push('FAIL no "' + label + '" button in the AI sheet (is AI Watch on and a verdict in?)'); continue; }
      b.click(); await sleep(400);
      ok(label + ': the sheet is gone', !document.querySelector('.ovl') && !S.sheet);
      ok(label + ': the page is showing (' + page + ')', S.screen === page && !!document.querySelector(sel));
    }
    S.screen = 'home'; S.stack = []; S.sheet = null; render();
    return R;
  }
  window.Checks = { layout, saver, light, wording, audit, sheetLinks };
})();
