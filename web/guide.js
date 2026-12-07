/* Guidance built into the screens: the next step on the front page, a row of checks, a step bar on the
   print screens, and a tip when something is new or wrong. The words and the rules come from
   LESSONS.guide (lessons.js, made from help/lessons.json). The Tab5 runs the same rules (paddy_guide.c).
   app.js calls gIdle(), gBar(), gTip(), gWatch() and gAct(). */
const GD=LESSONS.guide;
const gNum=v=>{const n=parseFloat(v);return isNaN(n)?null:n};

/* A condition is "fact=value" (value may be a|b), "fact<number" or "fact>number". All must hold. */
function gMatch(cs,f){
 return cs.every(c=>{
  const m=/^([a-z]+)([=<>])(.*)$/.exec(c);if(!m)return false;
  const v=String(f[m[1]]);
  if(m[2]==='=')return m[3].split('|').includes(v);
  const a=gNum(v),b=gNum(m[3]);
  return a!==null&&b!==null&&(m[2]==='<'?a<b:a>b);
 });
}
const gAny=(cs,f)=>cs.length>0&&gMatch(cs,f);
const gStuck=f=>GD.stuck.find(x=>gMatch(x.if,f))||null;
const gReady=f=>GD.ready.find(r=>gMatch(r.if,f));
const gStep=f=>GD.flow.find(r=>gMatch(r.if,f))||null;
function gCheck(c,f){return gAny(c.hide,f)?'hide':gAny(c.bad,f)?'bad':'ok'}
function gTipFor(f,retired){return GD.tips.find(t=>!retired.includes(t.id)&&gMatch(t.if,f))||null}

/* ---- what the screen knows ---- */
function gFilament(){
 const have=AMS.map((a,i)=>({a,i})).filter(x=>x.a.t&&x.a.t!=='Empty');
 if(!have.length)return '';
 const use=have.find(x=>x.a.act)||have[0];
 return use.a.t+', slot '+(use.i+1)+(have.length>1?' (+'+(have.length-1)+' more)':'');
}
function gFacts(){
 const lib=S.lib?S.lib.filter(x=>x.plates&&x.plates.length).length:0,pf=S.pf?S.pf.length:0;
 const files=S.lib===null||S.lib===undefined?'?':(lib+pf>0?lib+pf:(S.pf?0:'?'));
 return {screen:S.screen,sheet:S.sheet==='qprompt'?'plate':(S.sheet||''),mode:S.mode,online:S.conn==='ok'?1:0,door:S.door?1:0,
  doorcap:S.caps&&S.caps.door?1:0,library:1,notices:(S.alerts||[]).length,files,filament:AMS.length?(gFilament()?1:0):'?',
  layer:S.layer||0,cool:(S.bed&&S.bed[0]<=35)?1:0};
}

/* ---- tips: stored on this device, retired when dismissed, when the thing they teach is done, or after three showings ---- */
const gGet=(k,d)=>{try{return JSON.parse(localStorage.getItem('paddy.'+k)||'')||d}catch(e){return d}};
const gPut=(k,v)=>{try{localStorage.setItem('paddy.'+k,JSON.stringify(v))}catch(e){}};
const GS={shown:null,until:0,key:'',lastMode:null,loading:false};
function gRetire(id){const r=gGet('tips',[]);if(!r.includes(id)){r.push(id);gPut('tips',r)}}
function gEvent(ev){GD.tips.filter(t=>t.retire===ev).forEach(t=>gRetire(t.id))}
function gWatch(m){ /* called as the printer state arrives, before S.mode changes */
 const old=S.mode;
 if(old!==m){
  if((m==='printing'||m==='heating')&&old!=='printing'&&old!=='heating'&&old!=='paused')gEvent('started');
  if(m==='done'&&old!=='done')gEvent('finished');
 }
}
function gTip(){
 if(S.authed!==true||S.sheet||S.saver||S.clean>Date.now())return '';
 if(S.screen==='home'&&['printing','heating','paused'].includes(S.mode))return ''; // the page of a running print stays clean
 const f=gFacts(),t=gTipFor(f,gGet('tips',[]));
 if(!t){GS.shown=null;return ''}
 const key=t.id+'|'+f.screen+'|'+f.mode;
 if(key!==GS.key){ /* a new place or state: count one showing, and show it for 15 seconds */
  GS.key=key;GS.until=Date.now()+15000;
  const n=gGet('tipn',{});n[t.id]=(n[t.id]||0)+1;gPut('tipn',n);
  if(n[t.id]>3){gRetire(t.id);return ''}
  setTimeout(()=>render(),15100);
 }
 if(Date.now()>GS.until)return '';
 GS.shown=t;
 const top=f.screen==='home'&&f.mode==='idle';
 return `<div class="tip${top?' top':''}" data-r="${esc(t.id)}"><button class="tipbody" data-act="tipgo" data-v="${esc(t.id)}"><span class="ti">i</span><span class="tt">${esc(t.text)}</span><span class="tm">Show me</span></button><button class="tipx" data-act="tipx" data-v="${esc(t.id)}" aria-label="Dismiss">${ic('x',34)}</button></div>`;
}

/* ---- the step bar ---- */
function gBar(){
 const f=gFacts(),r=gStep(f);if(!r)return '';
 const i=GD.steps.findIndex(s=>s.id===r.step);
 return `<div class="gbar"><div class="gseg">${GD.steps.map((s,k)=>`<span class="${k<i?'was':k===i?'on':''}"><i></i><b>${s.label}</b></span>`).join('')}</div><div class="gtxt"><b>${esc(r.do)}</b><span>${esc(r.why)}</span></div></div>`;
}

/* when something is wrong, the screen itself says what to do next and offers a short card */
function gHow(){
 const t=gStuck(gFacts());if(!t)return '';
 return `<div class="ghow"><span>${esc(t.text)}</span><button class="btn sm" data-act="gfixc" data-v="${t.lesson}:${t.card}">Show me how</button></div>`;
}

/* one line of guidance inside a sheet (the plate question) */
function gHint(){const r=gStep(gFacts());return r?`<p class="ghint"><b>${esc(r.do)}</b> ${esc(r.why)}</p>`:''}

/* ---- the front page when nothing is printing ---- */
function gLoad(){
 if(GS.loading||S.authed!==true)return;
 GS.loading=true;
 const done=()=>{GS.loading=false};
 if(S.lib==null||S.pf==null){
  Promise.all([S.lib==null?jget('/api/library').then(x=>{S.lib=x}).catch(()=>{}):0,S.pf==null?jget('/api/printer-files').then(x=>{S.pf=x}).catch(()=>{S.pf=[]}):0]).then(()=>{done();render()});
 }else done();
}
function gIdle(){
 gLoad();
 const f=gFacts(),r=gReady(f);
 const notReady=f.online===0||(f.doorcap===1&&f.door===1)||f.filament===0;
 const cool=coolText();
 const fix=r.fix?`data-act="gfix" data-v="${r.fix}"`:'';
 const main=r.go?`<button class="btn pri f2 gmain" data-act="ggo" data-v="${r.go}">${ic(r.go==='filaments'?'spool':'print',40)}${esc(r.button)}</button>${r.fix?`<button class="btn out f1 gmore" ${fix}>How?</button>`:''}`
  :`<button class="btn pri f1 gmain" ${fix}>${esc(r.button)}</button>`;
 const cards=GD.checks.map(c=>{
  const s=gCheck(c,f);if(s==='hide')return '';
  const txt=(s==='ok'?c.ok:c.no).replace('{filament}',gFilament()).replace('{notices}',f.notices);
  const go=s==='bad'?(c.go?`data-act="ggo" data-v="${c.go}"`:`data-act="gfix" data-v="${c.fix}"`):'';
  return `<${s==='bad'?'button':'div'} class="gchk ${s}" ${go}><span class="gi">${ic(s==='ok'?'check':'warn',34)}</span><span class="gt"><span class="lbl">${c.name}</span><b>${esc(txt)}</b>${s==='bad'?'<small>How do I fix this?</small>':''}</span></${s==='bad'?'button':'div'}>`;
 }).join('');
 return `<div class="scr">${homeTop()}<div class="mid gmid"><div class="breathe artw" style="width:240px;flex:none">${pose('ready',150,'bob')}<div class="apills"><span class="apill n ${tst(S.nozzle)}">${deg(S.nozzle[0])}${tAr(S.nozzle)}</span><span class="apill b ${tst(S.bed)}">${deg(S.bed[0])}${tAr(S.bed)}</span></div></div><div class="grow"><div class="big" style="font-size:84px">${notReady?'Not ready yet':'Ready'}</div><div class="gsay">${esc(r.say)}</div>${heatLine()||hotLine()||`<div class="gwhat">${esc(cool||(notReady?'':GD.what))}</div>`}<div class="row gact">${main}</div></div></div><div class="gchks">${cards}</div><div class="acts"><button class="btn f1" data-act="go" data-v="filaments">${ic('spool',40)}Filaments</button><button class="btn f1" data-act="go" data-v="controls">${ic('fan',40)}Controls</button><button class="btn f1" data-act="go" data-v="move">${ic('move',40)}Move</button></div></div>`;
}

/* the library with nothing in it teaches the three ways to add a file */
function gEmpty(){
 return `<div class="gempty"><div class="ghead">${pose('empty-library',160,'bob')}<div><div class="gh">Nothing to print yet</div><div class="gs">There are four ways to add a file. Tap one to see how.</div></div></div><div class="gways"><button class="gway" data-act="pickfile"><span>${ic('upload',56)}</span><b>Upload in Paddy</b><small>From this screen</small></button><button class="gway" data-act="gfixc" data-v="fix-nofiles:1"><span>${ic('print',56)}</span><b>From Bambu Studio</b><small>Or Orca</small></button><button class="gway" data-act="gfixc" data-v="fix-nofiles:2"><span>${ic('file',56)}</span><b>Copy to the SD card</b><small>Into the printer</small></button><button class="gway" data-act="go" data-v="find"><span>${ic('download',56)}</span><b>Find a model online</b><small>Scan a code</small></button></div></div>`;
}

/* The ? button on overlays: inside a sheet (top right corner), or in the corner of a full-screen overlay (offline, photo, video). */
function gWrap(html){
 if(S.authed===false||html.indexOf('class="welc')>=0)return html;
 const b=`<button class="ibtn helpb sheethelp" data-act="help" aria-label="Help"><span>?</span></button>`;
 if(html.indexOf('<div class="ovl"><div class="sheet')>=0||html.indexOf('<div class="ovl"><div class="sheet wide')>=0)return html.replace(/(<div class="sheet[^"]*">)/,'$1'+b);
 return html.replace(/(<div class="ovl"[^>]*>)/,'$1'+helpFab());
}

function gAct(a,v){
 switch(a){
  case 'ggo':go(v);if(v==='library'){S.libTab='library'}break;
  case 'gfix':hOpen(v,0,false);break;
  case 'gfixc':{const p=v.split(':');hOpen(p[0],+p[1]||0,false);break}
  case 'tipx':gRetire(v);GS.shown=null;GS.until=0;break;
  case 'tipgo':{const t=GD.tips.find(x=>x.id===v);if(t){GS.until=0;hOpen(t.lesson,t.card,false)}break}
 }
}

(()=>{const s=document.createElement('style');s.textContent=`
.gempty{flex:1;min-height:0;display:flex;flex-direction:column;justify-content:center;gap:16px}.ghead{display:flex;align-items:center;gap:26px}
.gh{font-size:56px;font-weight:800;letter-spacing:-1px}
.gs{font-size:32px;color:var(--dim)}
.gways{display:flex;gap:20px;margin-top:12px}
.gway{flex:1;min-width:0;background:var(--card);border-radius:28px;padding:24px 16px;display:flex;flex-direction:column;align-items:center;gap:10px;min-height:220px;justify-content:center;text-align:center}
.gway span{color:var(--acc)}.gway b{font-size:32px}.gway small{font-size:24px;color:var(--dim)}
.pt .gways{flex-direction:column}.pt .gway{min-height:150px}
.ghow{display:flex;align-items:center;gap:20px;margin-top:14px;flex-wrap:wrap}
.ghow span{font-size:30px;font-weight:600;flex:1;min-width:300px}
.offl .ghow{margin-top:6px;gap:16px;flex-wrap:nowrap;justify-content:center}
.offl .ghow span{min-width:0;flex:none;font-size:26px}
.sheet{position:relative}
.sheet h3{padding-right:96px}
.sheethelp{position:absolute;right:20px;top:20px;width:80px;height:80px;border-radius:24px;background:var(--card2)}
.ghint{font-size:26px;color:var(--dim);margin-top:10px}
.ghint b{color:var(--text)}
.gmid{height:auto;flex:1;min-height:0;align-items:center}
.gsay{font-size:36px;font-weight:600;line-height:1.2;margin-top:8px}
.gwhat{font-size:26px;color:var(--dim);margin-top:6px;min-height:34px}
.gact{margin-top:14px;gap:16px;flex-wrap:nowrap}
.gact .btn{height:100px}
.gchks{display:flex;gap:16px;flex:none}
.gchk{flex:1;min-width:0;display:flex;align-items:center;gap:14px;background:var(--card);border-radius:28px;padding:16px 20px;text-align:left;min-height:104px;border:3px solid transparent}
.gchk .gt{display:flex;flex-direction:column;min-width:0}
.gchk .gt b{font-size:30px;line-height:1.15;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.gchk .gt small{font-size:22px;color:var(--warn);font-weight:600;margin-top:2px}
.gchk .gi{color:var(--ok);flex:none}
.gchk.bad{border-color:var(--warn);background:var(--warnbg)}
.gchk.bad .gi{color:var(--warn)}
.gbar{flex:none;background:var(--card);border-radius:28px;padding:12px 24px;display:flex;align-items:center;gap:28px;min-height:84px}
.gseg{display:flex;gap:10px;flex:none}
.gseg span{display:flex;flex-direction:column;align-items:center;gap:4px;width:70px}
.gseg i{display:block;width:100%;height:10px;border-radius:5px;background:var(--line)}
.gseg b{font-size:20px;font-weight:600;color:var(--dim)}
.gseg .was i{background:var(--dim)}
.gseg .on i{background:var(--acc)}.gseg .on b{color:var(--text)}
.gtxt{display:flex;flex-direction:column;min-width:0;flex:1}
.gtxt b{font-size:28px;line-height:1.15}
.gtxt span{font-size:22px;color:var(--dim);line-height:1.2;margin-top:2px}
.tip{position:absolute;left:44px;right:44px;bottom:148px;z-index:6;display:flex;gap:12px;align-items:stretch;animation:tipin .4s ease-out both}
.pt .tip{bottom:170px}
.tip.top{left:330px;right:260px;top:24px;bottom:auto;height:88px}
.tip.top .tipbody{min-height:0;padding:8px 16px;gap:12px}
.tip.top .tt{font-size:24px}.tip.top .tm{display:none}
.tip.top .tipx{width:88px}
.pt .tip.top{left:44px;right:44px;top:auto;bottom:170px;height:auto}
.pt .tip.top .tipbody{min-height:92px}
.pt .tip.top .tt{font-size:26px}
.pt .gbar{flex-direction:column;align-items:stretch;gap:10px;padding:14px 20px}
.pt .gseg{justify-content:space-between}
.pt .gseg span{width:auto;flex:1}
.tipbody{flex:1;min-width:0;display:flex;align-items:center;gap:18px;background:var(--card2);border:3px solid var(--acc);border-radius:28px;padding:12px 24px;min-height:92px;text-align:left;box-shadow:0 8px 30px #0006}
.tipbody .ti{width:44px;height:44px;border-radius:50%;background:var(--acc);color:#fff;display:grid;place-items:center;font-size:28px;font-weight:800;flex:none;font-style:italic}
.tipbody .tt{flex:1;font-size:28px;line-height:1.2}
.tipbody .tm{font-size:26px;font-weight:700;color:var(--acc);flex:none}
.tipx{width:92px;border-radius:28px;background:var(--card2);display:grid;place-items:center;flex:none;border:3px solid var(--line);box-shadow:0 8px 30px #0006}
@keyframes tipin{from{opacity:0;transform:translateY(24px)}to{opacity:1;transform:none}}
#stage.calm .tip{animation:none}
.pt .gchks{flex-wrap:wrap}.pt .gchk{flex:1 1 45%}
.pt .gmid{flex-direction:column;text-align:center}
.pt .gact{flex-wrap:wrap}
`;document.head.appendChild(s)})();
