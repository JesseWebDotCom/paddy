/* Health: Settings > Health, and the small header icon that turns amber (or red) when a check fails. The server does the checking
   (internal/health, internal/server/health.go); S.health is the worst status it sends with every state: ok, warn or bad.
   Each row: a colored dot (green ok, amber warn, red bad, gray nothing to check), a one-line title and a one-line cause and fix. */
const healthScreens={health:healthScr,about:aboutScr};
const HD={rows:null,status:'ok',err:''};
const H_GROUPS=[['print','Your print'],['camera','Camera and light'],['filament','Filament and printer'],['house','Housekeeping']];

// the Health banner names the row that raised it ("Health: First layer needs a look"), never a mystery; the rows are loaded once for it
function healthLine(){
 if(S.health==='ok')return 'Health: all good';
 if(HD.forStatus!==S.health&&HD.pending!==S.health){HD.pending=S.health;hLoad()} // the rows that raised it, fetched again whenever the status changed
 const rows=(HD.rows)||[],row=rows.find(r=>r.status===S.health)||rows.find(r=>r.status==='bad'||r.status==='warn');
 return row?'Health: '+row.title:S.health==='warn'?'Health: something needs a look':'Health: something needs fixing';
}

/* the header icon: shown once the server has said how things are; amber for a warning, red for a problem to fix before printing */
function healthBtn(){
 if(!S.health)return '';
 const w=healthLine();
 return `<button class="ibtn hlt ${S.health}" data-act="go" data-v="health" aria-label="${w}">${ic('pulse',44)}</button>`;
}

async function hLoad(){
 try{const r=await jget('/api/health');HD.rows=r.rows;HD.status=r.status;HD.forStatus=r.status;HD.err=''}catch(e){HD.err=e.message||'Could not load Health.'}
 render();
}

function hRow(r){
 return `<div class="hrow ${r.status}"><i class="hdot" aria-hidden="true"></i><div class="hmain"><b>${esc(r.title)}</b><span>${esc(r.sub)}</span></div>${r.action==='light-on'?'<button class="btn sm pri" data-act="light">Turn on</button>':''}</div>`;
}

function healthScr(){
 if(!HD.rows)return `<div class="scr">${sub('Health')}<div class="lbl">${HD.err?esc(HD.err):'Loading...'}</div></div>`;
 const head=HD.status==='bad'?'Something needs fixing before the next print':HD.status==='warn'?'Something needs a look':'All checks look good';
 const groups=H_GROUPS.map(([g,t])=>{const rs=HD.rows.filter(r=>r.group===g);return rs.length?`<div class="card hcard"><div style="font-size:34px;margin-bottom:8px">${esc(t)}</div>${rs.map(hRow).join('')}</div>`:''}).join('');
 return `<div class="scr tight" style="gap:10px">${sub('Health')}<div class="hhead ${HD.status}">${ic('pulse',40)}<b>${esc(head)}</b></div>${groups}<div class="lbl" style="padding:0 6px">Paddy is not a safety device. A camera picture every minute cannot catch a fire: keep a smoke alarm near the printer.</div></div>`;
}

/* About, in Settings only: what Paddy is and one plain line about sponsoring it, with a QR code of the Sponsors page. It is a page you open, never a pop-up:
   nothing on the status screens, the alerts or AI Watch, no timer, no counter. The device does not fetch the link; the QR is drawn here. */
function aboutScr(){
 const A=PS.aboutPage,qr=typeof qrOf==='function'?qrOf(A.url,260):'';
 return `<div class="scr" style="gap:14px">${sub(A.title)}<div class="card" style="display:flex;gap:26px;align-items:center;flex-wrap:nowrap"><div class="grow" style="min-width:0"><p style="font-size:34px;margin:0 0 12px">${esc(A.line)}</p><p class="dim" style="font-size:26px;margin:0 0 6px">${esc(A.url)}</p><p class="dim" style="font-size:24px;margin:0 0 14px">${esc(A.scan)}</p><p class="dim" style="font-size:24px;margin:0">${esc(A.maipai)} ${esc(A.maipaiUrl)}</p></div><div class="aboutqr" style="flex:none;width:260px;height:260px;background:#fff;border-radius:12px;padding:6px">${qr}</div></div><div class="row"><button class="btn pri" data-act="back">${esc(A.close)}</button></div></div>`;
}
