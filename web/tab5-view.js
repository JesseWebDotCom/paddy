/* The Tab5 screens in a browser. The real paddy_ui code, compiled to WebAssembly (tab5/sim/wasm_main.c), draws a 1280x720
 * frame; this file shows it on a canvas, turns clicks into touches and does the network calls the Tab5 does (main/net.c and
 * main/api.c) with fetch(): the same /api/events stream, /api/cmd and the other routes, with this browser's sign-in. */
(async () => {
  const W = 1280, H = 720;
  const $ = (id) => document.getElementById(id);
  const cv = $('cv'), ov = $('ov'), wrap = $('wrap'), stage = $('stage'), note = $('note'), info = $('info');
  const ctx = cv.getContext('2d'), octx = ov.getContext('2d');
  const LS = {
    get(k, d) { try { const v = localStorage.getItem('tv.' + k); return v === null ? d : JSON.parse(v); } catch (e) { return d; } },
    set(k, v) { try { localStorage.setItem('tv.' + k, JSON.stringify(v)); } catch (e) { /* private window */ } },
  };
  const H1 = { 'X-Paddy': '1', 'Content-Type': 'application/json' };

  let M;
  try { M = await Tab5Module({ locateFile: (f) => 'tab5-view/' + f }); }
  catch (e) { stage.innerHTML = '<div id="err">The Tab5 screens could not load: ' + String(e) + '</div>'; return; }
  const c = M.cwrap, call = {
    init: c('tv_init', null, ['number', 'number', 'number', 'number', 'number', 'number', 'number', 'number']),
    frame: c('tv_frame', 'number', ['number']), fb: c('tv_fb', 'number', []), pointer: c('tv_pointer', null, ['number', 'number', 'number']),
    link: c('tv_link', null, ['number']), pinMode: c('tv_pin_mode', null, ['number']), loginError: c('tv_login_error', null, ['string']),
    notice: c('tv_notice', null, ['string', 'number']), role: c('tv_role', null, ['number']), go: c('tv_goto', null, ['string']),
    sheet: c('tv_sheet', null, ['string']), alerts: c('tv_alerts', null, ['string']),
    camBuf: c('tv_cam_buf', 'number', []), camFrame: c('tv_camera_frame', null, ['number']),
    thBuf: c('tv_thumb_buf', 'number', ['number']), thDone: c('tv_thumb_done', null, ['number', 'number', 'number']),
    phBuf: c('tv_photo_buf', 'number', []), phDone: c('tv_photo_done', null, ['number', 'number']),
    dump: c('tv_dump', 'string', []),
  };
  /* strings go in through the heap, not the stack: a library list is far bigger than the stack */
  const withStr = (s, fn) => {
    const n = M.lengthBytesUTF8(s) + 1, p = M._malloc(n);
    M.stringToUTF8(s, p, n);
    try { return fn(p); } finally { M._free(p); }
  };
  const tvState = (j) => withStr(j, (p) => M._tv_state(p));
  const tvHttp = (what, status, body) => withStr(body || '', (p) => M._tv_http(what, status, p));

  /* ---- the screen ---- */
  call.init(LS.get('theme', 0), LS.get('anim', 1), LS.get('tint', 1), LS.get('sound', 1), LS.get('units', 0), LS.get('clock24', 0),
    -new Date().getTimezoneOffset(), LS.get('volume', 2));
  const img = ctx.createImageData(W, H), px32 = new Uint32Array(img.data.buffer);
  let dirtyDraw = true, lastRuler = 0;
  function draw() {
    const src = new Uint32Array(M.HEAPU8.buffer, call.fb(), W * H); // memory B,G,R,A as one little-endian word 0xAARRGGBB
    for (let i = 0; i < src.length; i++) { const v = src[i]; px32[i] = 0xff000000 | ((v & 0xff) << 16) | (v & 0xff00) | ((v >> 16) & 0xff); }
    ctx.putImageData(img, 0, 0);
    dirtyDraw = false;
  }
  let last = performance.now();
  function loop(t) {
    const dt = Math.max(1, Math.min(200, Math.round(t - last)));
    last = t;
    pumpPointer(t);
    if (call.frame(dt)) dirtyDraw = true;
    if (dirtyDraw) { draw(); if (ruler) drawRuler(); }
    else if (ruler && t - lastRuler > 700) drawRuler();
    requestAnimationFrame(loop);
  }

  /* ---- touch ---- */
  /* LVGL reads the pointer on its own 33 ms timer, once per frame. Every press and release goes through a queue, one change per
   * frame, and a press is held for 90 ms, so a quick click is seen even when the page is slow or in the background. */
  let down = false;
  const pq = []; let pressAt = 0;
  const pointer = (x, y, d, rel) => { const l = pq[pq.length - 1]; if (l && l[2] === d && !l[3] && !rel) { l[0] = x; l[1] = y; } else pq.push([x, y, d, rel]); }; /* only moves merge; a release keeps its own spot */
  const pumpPointer = (t) => {
    if (!pq.length) return;
    const e = pq[0];
    if (e[2] === 0 && pressAt && t - pressAt < 90) return; /* keep a short press down a little longer */
    pq.shift();
    if (e[2] === 1 && !pressAt) pressAt = t;
    if (e[2] === 0) pressAt = 0;
    call.pointer(e[0], e[1], e[2]);
  };
  const pos = (e) => { const r = cv.getBoundingClientRect(); return [Math.round((e.clientX - r.left) * W / r.width), Math.round((e.clientY - r.top) * H / r.height)]; };
  wrap.addEventListener('pointerdown', (e) => { down = true; try { wrap.setPointerCapture(e.pointerId); } catch (err) { /* a pointer that is already gone */ } const [x, y] = pos(e); pointer(x, y, 1); e.preventDefault(); });
  wrap.addEventListener('pointermove', (e) => { const [x, y] = pos(e); pointer(x, y, down ? 1 : 0); hover(x, y); });
  wrap.addEventListener('pointerup', (e) => { down = false; const [x, y] = pos(e); pointer(x, y, 0, true); });
  wrap.addEventListener('pointercancel', () => { down = false; pointer(0, 0, 0, true); });

  /* ---- scale: fit the window or 1:1 ---- */
  let size = LS.get('size', 'fit'), ruler = LS.get('ruler', false);
  function layout() {
    $('size').textContent = size === 'fit' ? 'Fit window' : 'Actual size 1:1';
    $('size').classList.toggle('on', size === 'actual');
    $('ruler').classList.toggle('on', ruler);
    let sc = 1;
    if (size === 'fit') sc = Math.max(0.1, Math.min((stage.clientWidth - 24) / W, (window.innerHeight - stage.getBoundingClientRect().top - 24) / H));
    wrap.style.transform = sc === 1 ? 'none' : 'scale(' + sc + ')';
    stage.style.height = size === 'fit' ? Math.round(H * sc + 24) + 'px' : '';
    stage.style.overflow = size === 'fit' ? 'hidden' : 'auto';
    info.style.display = ruler ? 'block' : 'none';
    ov.style.display = ruler ? 'block' : 'none';
  }
  $('size').onclick = () => { size = size === 'fit' ? 'actual' : 'fit'; LS.set('size', size); layout(); };
  $('ruler').onclick = () => { ruler = !ruler; LS.set('ruler', ruler); layout(); dirtyDraw = true; octx.clearRect(0, 0, W, H); };
  $('sizesbtn').onclick = () => { const e = $('sizes'); e.hidden = !e.hidden; layout(); };
  $('shot').onclick = () => { const a = document.createElement('a'); a.download = 'tab5-view.png'; a.href = cv.toDataURL('image/png'); a.click(); };
  window.addEventListener('resize', layout);

  /* ---- the ruler: bounds of every button and label, text heights, buttons under 80 px in red ---- */
  let items = [];
  function drawRuler() {
    lastRuler = performance.now();
    try { items = JSON.parse(call.dump()); } catch (e) { items = []; }
    octx.clearRect(0, 0, W, H);
    octx.lineWidth = 2;
    octx.font = '13px ui-monospace,monospace';
    for (const [k, x, y, w, h, t, lh] of items) {
      if (k === 1) { const small = w < 80 || h < 80; octx.strokeStyle = small ? '#ff3b30' : '#1f9bff'; octx.strokeRect(x + 1, y + 1, w - 2, h - 2); if (small) { octx.fillStyle = '#ff3b30'; octx.fillText(w + 'x' + h, x + 3, y + 14); } }
      else if (k === 2 && t) { octx.strokeStyle = '#ffb020'; octx.strokeRect(x + 0.5, y + 0.5, w, h); octx.fillStyle = '#ffb020'; octx.fillText(lh + 'px', x + w - 36, y + 11); }
    }
  }
  function hover(x, y) {
    if (!ruler) return;
    let best = null;
    for (const it of items) { const [k, ix, iy, w, h] = it; if (x >= ix && x < ix + w && y >= iy && y < iy + h && (!best || w * h < best[3] * best[4])) best = it; }
    info.textContent = best ? (best[0] === 1 ? 'button ' : 'text ') + best[3] + ' x ' + best[4] + ' px at ' + best[1] + ',' + best[2] + (best[6] ? '  line ' + best[6] + ' px' : '') + (best[5] ? '  "' + best[5].slice(0, 40) + '"' : '') : x + ',' + y;
  }

  /* ---- sign-in and the live stream ---- */
  let es = null, live = true, authed = false, gotState = false;
  function setNote() {
    note.innerHTML = live ? (authed ? 'Live: this is the Tab5 screen, driven by your printer. Click is touch.' : 'Sign in with the PIN on the screen below.') :
      '<b>Mocked state</b> (the real screens, not your printer). Pick Live to go back.';
  }
  function linkDown() { call.link(1); }
  function startEvents() {
    if (es) es.close();
    gotState = false;
    es = new EventSource('/api/events');
    es.onmessage = (e) => {
      if (!live) return;
      if (!gotState) { gotState = true; call.link(0); }
      tvState(e.data);
    };
    es.onerror = async () => {
      if (!live) return;
      try {
        const r = await (await fetch('/api/session')).json();
        if (!r.authed && !r.open) { authed = false; es.close(); call.link(2); call.pinMode(1); setNote(); return; }
      } catch (err) { /* offline */ }
      linkDown();
    };
  }
  async function session() {
    try {
      const r = await (await fetch('/api/session')).json();
      authed = !!(r.authed || r.open);
      call.role(r.role === 'view' ? 1 : 0);
    } catch (e) { authed = false; }
    setNote();
    if (authed) startEvents(); else { call.link(2); call.pinMode(1); }
  }
  async function login(pin) {
    try {
      const r = await fetch('/api/login', { method: 'POST', headers: H1, body: JSON.stringify({ pin, name: 'Tab5 browser view' }) });
      if (r.ok) { call.loginError(''); await session(); return; }
      const t = (await r.text()).trim();
      call.loginError(t || 'That PIN is not right.');
    } catch (e) { call.loginError("Can't reach Paddy. Check the server is running."); }
  }

  /* ---- the Tab5's network calls ---- */
  async function http(method, path, body, what) {
    let status = -1, text = '';
    try {
      const r = await fetch(path, { method, headers: method === 'GET' ? {} : H1, body: method === 'POST' ? body : undefined });
      status = r.status; text = await r.text();
    } catch (e) { /* status stays -1 */ }
    if (status === 401) { authed = false; call.link(2); call.pinMode(1); setNote(); return; }
    tvHttp(what, status, text);
  }
  async function command(body) {
    try {
      const r = await fetch('/api/cmd', { method: 'POST', headers: H1, body });
      if (r.status === 401) { authed = false; call.link(2); call.pinMode(1); return; }
      if (!r.ok) {
        const t = (await r.text()).trim() || 'That did not work. Try again.';
        if (r.status === 403 && /view only/.test(t)) call.role(1);
        call.notice(t, 1);
      }
    } catch (e) { call.notice("Can't reach Paddy. Check the server is running.", 1); }
  }
  // camera: draw the newest frame of /api/camera into 640x360 RGB565, as the unit's decoder does
  let camTimer = null, camImg = null;
  const cc = document.createElement('canvas'); cc.width = 640; cc.height = 360;
  const cctx = cc.getContext('2d', { willReadFrequently: true });
  function to565(data, dst, n) { for (let i = 0, j = 0; i < n; i++, j += 4) dst[i] = ((data[j] & 0xf8) << 8) | ((data[j + 1] & 0xfc) << 3) | (data[j + 2] >> 3); }
  function camera(on) {
    if (!on) { clearInterval(camTimer); camTimer = null; if (camImg) camImg.src = ''; camImg = null; call.camFrame(0); return; }
    if (camTimer) return;
    camImg = new Image();
    camImg.src = '/api/camera?' + Date.now();
    camTimer = setInterval(() => {
      if (!camImg.naturalWidth) return;
      cctx.drawImage(camImg, 0, 0, 640, 360);
      const d = cctx.getImageData(0, 0, 640, 360).data;
      to565(d, new Uint16Array(M.HEAPU8.buffer, call.camBuf(), 640 * 360), 640 * 360);
      call.camFrame(1);
    }, 120);
  }
  function loadImage(url) {
    return new Promise((res, rej) => { const i = new Image(); i.onload = () => res(i); i.onerror = rej; i.src = url; });
  }
  async function thumb(arg) { // "slot\nplate\nname"
    const [slot, plate, ...nm] = arg.split('\n'), s = parseInt(slot, 10), name = nm.join('\n');
    try {
      const i = await loadImage('/api/library/thumb?name=' + encodeURIComponent(name) + '&plate=' + (parseInt(plate, 10) || 1) + '&fmt=jpg&w=256');
      const k = Math.min(1, 256 / Math.max(i.naturalWidth, i.naturalHeight)), w = Math.max(1, Math.round(i.naturalWidth * k)), h = Math.max(1, Math.round(i.naturalHeight * k));
      const t = document.createElement('canvas'); t.width = w; t.height = h;
      const x = t.getContext('2d'); x.drawImage(i, 0, 0, w, h);
      to565(x.getImageData(0, 0, w, h).data, new Uint16Array(M.HEAPU8.buffer, call.thBuf(s), w * h), w * h);
      call.thDone(s, w, h);
    } catch (e) { call.thDone(s, 0, 0); }
  }
  async function photo(name) {
    try {
      const i = await loadImage('/api/snapshots/get?name=' + encodeURIComponent(name));
      const k = Math.min(1, W / i.naturalWidth, H / i.naturalHeight), w = Math.max(1, Math.round(i.naturalWidth * k)), h = Math.max(1, Math.round(i.naturalHeight * k));
      const t = document.createElement('canvas'); t.width = w; t.height = h;
      const x = t.getContext('2d'); x.drawImage(i, 0, 0, w, h);
      to565(x.getImageData(0, 0, w, h).data, new Uint16Array(M.HEAPU8.buffer, call.phBuf(), w * h), w * h);
      call.phDone(w, h);
    } catch (e) { call.phDone(0, 0); }
  }
  window.tv = {
    call(what, a, b, n) {
      switch (what) {
        case 'cmd': command(a); break;
        case 'login': login(a); break;
        case 'camera': camera(n); break;
        case 'pref': LS.set(a, n); break;
        case 'signout': fetch('/api/logout', { method: 'POST', headers: H1 }).finally(() => { if (es) es.close(); authed = false; call.link(2); call.pinMode(1); setNote(); }); break;
        case 'thumb': thumb(a); break;
        case 'photo': photo(a); break;
        case 'GET': case 'POST': case 'DELETE': http(what, a, b, n); break;
        default: break; // sounds, pairing and the backlight do nothing in a browser
      }
    },
  };

  /* ---- pickers: any screen, any sheet, any mocked state ---- */
  const SCREENS = ['home', 'details', 'camera', 'controls', 'filaments', 'settings', 'display', 'network', 'move', 'history', 'maint', 'notices', 'activity',
    'sounds', 'photos', 'library', 'file', 'queue', 'objects', 'timelapse', 'costs', 'devices', 'people', 'find', 'presence', 'prestest'];
  const SHEETS = ['stop', 'pause', 'cancel', 'home', 'zdown'];
  const ALERTS = ['ask', 'pick', 'pin', 'name', 'newpin', 'method', 'made', 'close'];
  const BASE = {
    online: true, model: 'P1S', name: 'Bench P1S', phase: 'printing', job: 'Benchy hull', plate: 1, percent: 42, layer: 120, layers: 300, minutes: 95,
    nozzle: { now: 214.6, target: 215 }, bed: { now: 60, target: 60 }, chamber: { now: 31, target: 0 }, fanPart: 70, fanAux: 0, fanExhaust: 10, speed: 2, light: false,
    trays: [{ unit: 0, slot: 0, type: 'PLA', color: '#d92d20', remain: -1, active: true, humidity: 2 }, { unit: 0, slot: 1, type: 'PLA', color: '#f5f5f5', remain: -1, active: false },
      { unit: 0, slot: 2, type: 'PLA', color: '#2266ff', remain: -1, active: false }, { unit: 0, slot: 3, type: 'PLA', color: '#222222', remain: -1, active: false }],
    ext: { unit: -1, slot: 0, type: '', color: '#000000', remain: -1 }, firmware: '01.08.02.00', wifi: '-48dBm', lastSeen: Math.floor(Date.now() / 1000),
  };
  const mk = (f) => { const o = JSON.parse(JSON.stringify(BASE)); f(o); return JSON.stringify(o); };
  const PRESETS = {
    'Printing': (o) => {},
    'Idle': (o) => { o.phase = 'idle'; o.percent = 0; o.layer = 0; o.minutes = 0; o.job = ''; o.nozzle.now = 30; o.nozzle.target = 0; o.bed.now = 28; o.bed.target = 0; },
    'Heating up': (o) => { o.phase = 'prepare'; o.nozzle.now = 120; o.bed.now = 55; },
    'Paused': (o) => { o.phase = 'paused'; },
    'Print done': (o) => { o.phase = 'done'; o.percent = 100; o.layer = 300; o.minutes = 0; },
    'Print failed': (o) => { o.phase = 'failed'; o.error = 'The nozzle seems clogged.'; o.errorCode = '0300-8003'; },
    'Filament ran out': (o) => { o.phase = 'paused'; o.error = 'Filament ran out in slot 1.'; o.trays[0].remain = 0; },
    'Filament low': (o) => { o.trays[0].remain = 8; },
    'Spools with amounts': (o) => { o.trays.forEach((t, i) => { t.remain = [80, 55, 9, 100][i]; }); o.trays[3].type = 'PETG'; },
    'External spool loaded': (o) => { o.ext = { unit: -1, slot: 0, type: 'TPU', color: '#ff8800', remain: -1, active: true }; },
    'Humid AMS': (o) => { o.trays[0].humidity = 1; },
    'Printer offline': (o) => { o.online = false; o.problem = 'network'; o.lastSeen = Math.floor(Date.now() / 1000) - 540; },
    'Wrong access code': (o) => { o.online = false; o.problem = 'code'; },
    'X1 (chamber and door)': (o) => { o.model = 'X1C'; o.caps = { chamber: true, door: true }; o.chamber = { now: 45, target: 50 }; },
    'Door open': (o) => { o.phase = 'idle'; o.percent = 0; o.caps = { chamber: false, door: true }; o.door = true; },
  };
  const fill = (id, list, first) => { const s = $(id); s.innerHTML = (first ? '<option value="">' + first + '</option>' : '') + list.map((x) => '<option>' + x + '</option>').join(''); };
  fill('screen', SCREENS, 'Go to...');
  fill('sheet', SHEETS, 'Open a sheet...');
  $('state').innerHTML = '<option>Live printer</option>' + Object.keys(PRESETS).map((x) => '<option>' + x + '</option>').join('');
  $('screen').onchange = (e) => { if (e.target.value) call.go(e.target.value); e.target.value = ''; };
  $('sheet').onchange = (e) => { if (e.target.value) call.sheet(e.target.value); e.target.value = ''; };
  $('state').onchange = (e) => {
    const v = e.target.value;
    live = v === 'Live printer';
    setNote();
    if (live) { gotState = false; if (authed) startEvents(); return; }
    if (es) es.close();
    call.pinMode(0);
    call.link(0);
    tvState(mk(PRESETS[v]));
  };

  layout();
  setNote();
  requestAnimationFrame(loop);
  await session();
})();
