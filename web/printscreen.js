/* The print screen (v21): the top card (plate picture, status word, title, percent and time, progress bar; orange or red when Print watch or
   the printer says there is a problem), the instruction panel, the printer box, and the AI icon with its detail sheet.
   The words come from web/printstrings.js (made from help/printscreen.json, the one source the Tab5 uses too). The plan functions here are
   pure (state in, words out) so tools/web_check.js can test them without a page. */

const PS_SIZE={title:42,sub:26,status:53}; // the real sizes at 1280 px (the mock home-v21); PS.fit has the boxes // the web's sizes for the panel lines; tools/web_check.js checks every line fits its box at these
const psf=(t,v)=>String(t).replace(/\{(\w+)\}/g,(m,k)=>v&&v[k]!=null?v[k]:m);
const psL=()=>PS.langs.en;
const psCap=s=>s?s[0].toUpperCase()+s.slice(1):s;
const psAgo=(at,now)=>{if(!at)return 'a moment ago';const m=Math.max(0,Math.round((now-at)/60));return m<1?'just now':m<60?m+' min ago':Math.round(m/60)+' h ago'};

/* What Print watch says now: null when it is off or the print is not running; else {k: watching|possible|failing|down, pct, prob, ago}.
   An old verdict (older than four looks) is not shown as a problem: the print it was about may be over. */
function psAi(w,now){
 if(!w||!w.on)return null;
 if(w.down)return{k:'down'};
 const p=PS.problems[w.problem]||PS.problems.other,fresh=w.at&&now-w.at<=Math.max(15,(w.every||3)*4)*60;
 const o={k:'watching',pct:w.conf>0?w.conf:50,prob:p,ago:psAgo(w.at,now),at:w.at};
 if(!fresh)return o;
 if(w.status==='failing')o.k=w.alert==='failing'?'failing':'possible'; // a failing look that has not happened twice is still only a possible problem
 else if(w.status==='warning')o.k='possible';
 return o;
}

/* The words of the top card's status line and the two issue lines (the card's title and part lines are replaced when there is an issue).
   A problem may carry its own error lines (smoke and flame are seen once, not twice in a row). */
function psIssue(ai){
 if(!ai||(ai.k!=='possible'&&ai.k!=='failing'))return null;
 const L=psL().issue,v={what:ai.prob.name,What:psCap(ai.prob.name),sees:ai.prob.sees,words:ai.prob.words,pct:ai.pct,ago:ai.ago};
 return ai.k==='possible'?{t:psf(L.warnTitle,v),s:psf(L.warnPart,v)}:{t:psf(ai.prob.errorTitle||L.errorTitle,v),s:psf(ai.prob.errorPart||L.errorPart,v)};
}

/* What the watchdogs (heat, stall, printer faults) say: the server sends the issues worst first, already in words. null when all is well. */
function psSafe(issues){
 const i=(issues||[])[0];
 return i?{k:i.level==='error'?'er':'wa',t:i.title,s:i.sub,word:i.word||'',code:i.code||'',link:i.link||''}:null;
}

/* Which problem owns the top card: a watchdog error, then the AI failing, then a watchdog warning, then the AI's possible problem.
   Returns {k:'er'|'wa', t, s, word, src:'safe'|'ai'} or null. */
function psTop(ai,safe){
 const a=psIssue(ai);
 if(safe&&safe.k==='er')return{k:'er',t:safe.t,s:safe.s,word:safe.word,src:'safe'};
 if(a&&ai.k==='failing')return{k:'er',t:a.t,s:a.s,word:'',src:'ai'};
 if(safe)return{k:'wa',t:safe.t,s:safe.s,word:safe.word,src:'safe'};
 if(a)return{k:'wa',t:a.t,s:a.s,word:'',src:'ai'};
 return null;
}

/* The instruction panel: slot 1 (replaceable) and slot 2 (safety, kept while anything is above 45). Each slot is {t, s, i} (title, subtitle, icon).
   in: {mode, ai, safe, type, tipsOn, hot, filamentErr, warm:{name,temp}, notices, door} */
function psPanel(x){
 const P=psL().panel,live=['printing','paused','heating'].includes(x.mode),v={material:x.type||''};
 let s1=null,cls='';
 if(x.safe&&x.safe.k==='er'){s1={t:'Go and look at the printer',s:'Paddy cannot tell what is wrong',i:'alert'};cls='er'}
 else if(live&&x.ai&&x.ai.k==='failing'){s1={t:P.error.t,s:psf(x.ai.prob.errorTitle||P.error.s,{What:psCap(x.ai.prob.name)}),i:'alert'};cls='er'}
 else if(x.safe){s1={t:P.issueWarn.t,s:P.issueWarn.s,i:'warn'};cls='wa'}
 else if(live&&x.ai&&x.ai.k==='possible'){s1={t:P.warn.t,s:psf(P.warn.s,{pct:x.ai.pct,sees:x.ai.prob.sees}),i:'eyewarn'};cls='wa'}
 else if(x.mode==='paused'&&x.filamentErr){s1={t:P.printerError.t,s:P.printerError.s,i:'warn'};cls='wa'}
 else if(x.door){s1={t:'The door is open',s:'Close it so the print stays warm',i:'warn'};cls='wa'}
 else if(x.notices>0){s1={t:x.notices+(x.notices>1?' printer notices':' printer notice'),s:'Tap Details to read '+(x.notices>1?'them':'it'),i:'warn'}}
 else if(x.mode==='heating'&&x.warm)s1={t:P.warming.t,s:psf(P.warming.s,x.warm),i:'clock'};
 else if(live&&x.tipsOn&&/^(PLA|PETG)$/i.test(x.type||''))s1={t:P.tipCool.t,s:psf(P.tipCool.s,v),i:'list'};
 else if(live&&x.tipsOn&&/^(ABS|ASA)$/i.test(x.type||''))s1={t:P.tipWarm.t,s:psf(P.tipWarm.s,v),i:'list'};
 else if(x.mode==='done')s1={t:'Take your print off',s:x.hot?'Let it cool a little first':'It is cool enough to touch',i:'check'};
 else if(x.mode==='failed')s1={t:'Check the plate and nozzle',s:'Look before you print again',i:'warn'};
 let s2=null;
 if(x.hot||live)s2={t:P.safety.t,s:P.safety.s,i:'warn'};
 else if(x.mode==='done'||x.mode==='failed')s2={t:'Safe to touch',s:'The door can be opened',i:'check'};
 return{s1,s2,cls};
}

/* The status word, all capitals. */
function psStatus(mode,ai,word){
 const T=psL().status;
 if(word)return word;
 if(mode==='heating')return T.warming;
 if(mode==='paused')return ai&&ai.k==='failing'?T.failing:ai&&ai.k==='possible'?T.check:T.paused;
 if(mode==='done')return T.finished;
 if(mode==='failed')return T.failed;
 return ai&&ai.k==='failing'?T.failing:ai&&ai.k==='possible'?T.check:T.printing;
}

/* ---------- the eye (header): Print watch and Health in one round icon ---------- */
const psEye={watching:'eye',possible:'eyewarn',failing:'alert',down:'eyeoff'};
// Which look the eye has, worst first: a failing print or a health problem (red), a possible problem or a health warning (orange or amber),
// an AI that cannot be reached (gray), then green. Returns {k, ic, label} or null before the server has said anything.
function psEyeState(ai,health){
 const hb=health==='bad',hw=health==='warn',L=psL().ai;
 if(ai&&ai.k==='failing')return{k:'failing',ic:'alert',label:L.failing};
 if(hb)return{k:'failing',ic:'alert',label:'Health: something needs fixing'};
 if(ai&&ai.k==='possible')return{k:'possible',ic:'eyewarn',label:L.possible};
 if(hw)return{k:'health',ic:'eyewarn',label:'Health: something needs a look'};
 if(ai&&ai.k==='down')return{k:'down',ic:'eyeoff',label:L.unreachable};
 if(ai)return{k:'watching',ic:'eye',label:L.watching};
 if(health)return{k:'watching',ic:'eye',label:'Health: all good'};
 return null;
}
function aiBtn(){
 const e=psEyeState(psAi(S.watch,Date.now()/1000),S.health);if(!e||S.conn!=='ok')return '';
 const go=S.watch&&S.watch.on?'data-act="aisheet"':'data-act="go" data-v="health"';
 return `<button class="ibtn aib ${e.k}" ${go} aria-label="${esc(e.label)}">${ic(e.ic,44)}</button>`;
}
function aiSheet(){
 const w=S.watch,ai=psAi(w,Date.now()/1000);if(!ai)return '';
 const L=psL().ai,now=Date.now()/1000;
 const head=ai.k==='down'?L.unreachable:ai.k==='failing'?L.failing:ai.k==='possible'?L.possible:L.watching;
 const verdict=w.status?psf(L.verdict,{verdict:w.status==='ok'?'looks fine':w.status==='warning'?'possible problem':'failing',pct:w.conf>0?w.conf:50}):'';
 const pic=w.alertAt?`<img class="wframe" src="/api/watch/frame?t=${w.alertAt}" alt="The camera picture from the last alert">`:'';
 return `<div class="ovl"><div class="sheet wide aish"><h3>${ic(psEye[ai.k],44)} ${esc(head)}</h3>${pic}
 <div class="aiL">${w.reason&&ai.k!=='down'?`<p>${esc(w.reason)}</p>`:''}${verdict&&ai.k!=='down'?`<div>${esc(verdict)}</div>`:''}${w.at?`<div>${esc(psf(L.when,{ago:psAgo(w.at,now)}))}</div>`:''}<div>${esc(psf(L.every,{min:w.every||3}))}</div>${w.model?`<div>${esc(psf(L.who,{model:w.model}))}</div>`:''}</div>
 ${S.health?`<div class="aiH ${S.health}">${S.health==='ok'?'Health: all good':S.health==='warn'?'Health: something needs a look':'Health: something needs fixing'}<button class="btn sm" data-act="go" data-v="health">Open Health</button></div>`:''}
 <div class="row" style="gap:18px;margin-top:14px;flex-wrap:nowrap"><button class="btn" data-act="go" data-v="watch">Print watch settings</button><button class="btn pri" data-act="close">Close</button></div></div></div>`;
}

/* ---------- the print screen (the approved mock design/mockups/home-v21.html, at 1280 x 720) ---------- */
function psPrinter(){
 const nz=tLabel(S.nozzle),bd=tLabel(S.bed);
 const chip=(a,k,t)=>`<button class="pch ${t[1]}" data-act="heat" data-v="${k}" aria-label="${k==='bed'?'Bed':'Nozzle'} ${deg(a[0])}, ${t[0]}, change the temperature"><span>${deg(a[0])}</span><em>${t[0].toUpperCase()}</em></button>`;
 const lc=`<button class="pch lt ${S.light?'on':''}" data-act="light" aria-pressed="${S.light?'true':'false'}" aria-label="Chamber light, ${S.light?'on':'off'}"><span>Light</span><em>${S.light?'ON':'OFF'}</em></button>`;
 const draw=`<svg class="pdraw" viewBox="0 0 100 100" preserveAspectRatio="xMidYMid meet" aria-hidden="true"><rect x="9" y="4" width="82" height="92" rx="7" fill="#33363d" stroke="#5a5e68" stroke-width="2"/><rect class="chm ${S.light?'on':''}" x="15" y="20" width="70" height="70" rx="4"/><rect class="pb ${bd[1]}" x="22" y="78" width="56" height="6"/><rect class="pn ${nz[1]}" x="44" y="38" width="13" height="11" rx="2"/></svg>`;
 return `<div class="pbox"><div class="pbin">${draw}<div class="pchs">${chip(S.nozzle,'nozzle',nz)}${chip(S.bed,'bed',bd)}${lc}</div></div></div>`;
}
function printScreen(){
 const mode=S.mode,heat=mode==='heating',done=mode==='done',failed=mode==='failed',paused=mode==='paused',live=!done&&!failed;
 const ai=live?psAi(S.watch,Date.now()/1000):null,safe=psSafe(S.issues),top0=psTop(ai,safe),issue=top0,pi=pinfo()||{},two=pgMax()===1;
 const hp=Math.min(S.hp||0,two?1:2);
 const hot=S.nozzle[0]>=45||S.bed[0]>=45;
 const p=prep();
 const pl=psPanel({mode,ai,safe,type:tipActiveType(),tipsOn:tipsOn(),hot,filamentErr:paused&&/filament|runout/i.test(S.err||''),
  warm:heat?{name:p.noz?'Nozzle':'Bed',temp:deg(Math.round(p.now))+(p.tgt>0?' of '+deg(Math.round(p.tgt)):'')}:null,notices:S.alerts.length,door:!!(S.door&&S.caps.door&&live)});
 const state=top0?top0.k:'';
 // the top card
 const parts=pi.parts||[],pc=pi.partCount||parts.length;
 let part=parts[0]?'Part: '+parts[0]+(pc>1?' and '+(pc-1)+' more':''):'';
 if(pi.plate)part+=(part?' · ':'')+(pi.plates?(part?'plate ':'Plate ')+pi.plate+' of '+pi.plates:'Plate '+pi.plate);
 const big=heat?deg(Math.round(p.noz?S.nozzle[0]:S.bed[0])):S.pct+'%',bigSub=heat?`${p.noz?'nozzle':'bed'}, target ${deg(Math.round(p.tgt))}`:'';
 const bar=heat?p.pct:S.pct;
 const left=live&&rem()>0?fmt(rem()):'';
 const ready=live&&rem()>0?eta().replace('Done at','Ready by'):'';
 const icon=state?ic(state==='er'?'alert':'eyewarn',46):'';
 const tt=issue?issue.t:pi.title||jn(),ps=issue?issue.s:part;
 const top=`<div class="pcard ${state}${paused?' pa':''}${done?' dn':''}${failed?' fl':''}${heat?' ht':''}" data-act="${issue&&issue.src==='ai'?'aisheet':'go'}" data-v="details"><div class="pcpic">${plateImg()||'<span class="ipn"></span>'}</div>
  <div class="pcr"><div class="pc1"><b class="pcs">${icon}${esc(psStatus(mode,ai,top0&&top0.word))}</b></div>
  <div class="pc2">${esc(tt)}</div><div class="pc3">${esc(ps)}</div>
  <div class="pc4"><div class="pcl"><b class="pct">${esc(left)}</b><span class="pcrb">${esc(ready)}</span></div><div class="pcg"><b class="pcp">${esc(big)}</b>${bigSub?`<span class="pcq">${esc(bigSub)}</span>`:''}</div></div>
  <div class="pbar2${heat?' wm':''}${live&&!paused&&!heat?' shim':''}"><i style="width:${bar}%"></i></div></div></div>`;
 // the buttons: the mock's positions (Hold to stop stays well away from Pause)
 const skip=heat?'':skipOffered()?`<button class="btn b-skip" data-act="go" data-v="objects">Skip part</button>`:'<span class="b-skip"></span>'; // the slot stays so Pause never moves
 const mainBtn=heat?'':paused?`<button class="btn pri b-main ${state==='wa'?'wa':''}" data-act="resume">Resume</button>`:`<button class="btn pri b-main ${state==='wa'?'wa':''}" data-act="ask" data-v="pause">Pause</button>`;
 const stop=heat?`<button class="btn b-stop" data-act="stopask">Cancel</button>`:`<button class="btn b-stop stp hold${state==='er'?' ber':''}" data-hold>Hold to stop<i></i></button>`;
 const acts=done||failed?`<div class="acts v21a"><button class="btn pri b-skip" data-act="go" data-v="library">Print again</button><button class="btn b-main" data-act="done">Clear plate</button><button class="btn b-det" data-act="go" data-v="details">Details</button></div>`
  :`<div class="acts v21a${heat?' warm':''}">${skip}${mainBtn}${stop}<button class="btn b-det" data-act="go" data-v="details">Details</button></div>`;
 const slot=(s,c)=>s?`<div class="islot ${c||''}"><i class="ii">${ic(s.i||'info',52)}</i><div><b>${esc(s.t)}</b><span>${esc(s.s)}</span></div></div>`:'<div class="islot empty"></div>';
 const panel=`<div class="ipanel ${pl.cls}">${slot(pl.s1,'s1')}${slot(pl.s2,'sf')}</div>`;
 const dots=`<span class="hdots">${(two?[0,1]:[0,1,2]).map(i=>`<i class="${i===hp?'on':''}"></i>`).join('')}</span>`;
 const box=hp===1?`<button class="pbox cam" data-act="go" data-v="camera"><div class="pbin">${camBox('sq')}</div>${dots}</button>`:`<div class="pboxw">${psPrinter()}${dots}</div>`;
 return `<div class="scr v21">${homeTop()}${top}<div class="bot">${panel}${box}</div>${acts}</div>`;
}

/* ---------- the clock screen saver (dim stage): same rules as paddy_saver_card in the Tab5 core ---------- */
// in: {mode, conn, pct, remMin, now (unix s), endedAt, bed:[now,target], nozzle:[now,target], stage (heating step), ai, issue, units, hm}
// out: {kind, status, line1, line2, alert, bar (percent or -1), time (minutes left or -1), level: ''|'wa'|'er'}
function psSaver(x){
 const L=psL().saver,T=psL().status,live=['printing','paused','heating'].includes(x.mode);
 const o={kind:'ready',status:L.ready,line1:'',line2:'',alert:'',bar:-1,time:-1,level:''};
 const deg=v=>x.units==='F'?Math.round(v*9/5+32)+'°':Math.round(v)+'°';
 if(x.conn!=='ok'){o.kind='offline';o.status=L.offline;return o}
 const at=x.remMin>0?x.readyBy||'':'';
 const ago=x.endedAt&&x.now>x.endedAt?psAgo(x.endedAt,x.now):'';
 if(x.mode==='heating'){
  const noz=(x.stage||0)>=2,now=noz?x.nozzle[0]:x.bed[0],tgt=noz?x.nozzle[1]:x.bed[1];
  o.kind='warming';o.status=T.warming;o.bar=tgt>0?Math.max(0,Math.min(100,Math.round(now*100/tgt))):0;o.time=x.remMin>0?x.remMin:-1;
  o.line2=at?psf(L.readyByBed,{at,temp:Math.round(now)+' of '+deg(tgt)}):psf(L.readyByBed.replace(/^Ready by \{at\} · /,''),{temp:Math.round(now)+' of '+deg(tgt)});
 }else if(live){
  o.kind=x.mode==='paused'?'paused':'printing';o.status=x.mode==='paused'?T.paused:T.printing;o.bar=x.pct;o.time=x.remMin;
  o.line2=at?psf(L.readyByPct,{at,pct:x.pct}):x.pct+'%';
 }else if(x.mode==='done'){
  const hot=x.bed[0]>40||x.nozzle[0]>40;
  o.kind=hot?'cooling':'done';o.status=hot?T.cooling:L.done;
  if(ago)o.line1=psf(L.finished,{ago});
  o.line2=hot?psf(L.cooling,{temp:deg(x.bed[0])}):L.remove;
 }else if(x.mode==='failed'){
  o.kind='failed';o.status=T.failed;if(ago)o.line1=psf(L.failedAgo,{ago});
 }else if(x.bed[0]>40){o.kind='cooling';o.status=T.cooling;o.line2=psf(L.cooling,{temp:deg(x.bed[0])})}
 if(live&&x.ai&&(x.ai.k==='possible'||x.ai.k==='failing')){
  o.level=x.ai.k==='failing'?'er':'wa';o.status=psStatus(x.mode,x.ai);
  o.alert=x.ai.k==='possible'?psf(L.lookWarn,{what:x.ai.prob.name}):L.look;
 }
 return o;
}
