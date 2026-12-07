/* The print screen (v21): the top card (plate picture, status word, title, percent and time, progress bar; orange or red when Print watch or
   the printer says there is a problem), the instruction panel, the printer box, and the AI icon with its detail sheet.
   The words come from web/printstrings.js (made from help/printscreen.json, the one source the Tab5 uses too). The plan functions here are
   pure (state in, words out) so tools/web_check.js can test them without a page. */

const PS_SIZE={title:34,sub:24,status:40}; // the web's sizes for the panel lines; tools/web_check.js checks every line fits its box at these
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

/* The instruction panel: slot 1 (replaceable) and slot 2 (safety, kept while anything is above 45). in: {mode, ai, type, tipsOn, hot, err, filamentErr, cool} */
function psPanel(x){
 const P=psL().panel,live=['printing','paused','heating'].includes(x.mode),v={material:x.type||''};
 let s1=null,cls='';
 if(x.safe&&x.safe.k==='er'){s1={t:'Go and look at the printer',s:'Paddy cannot tell what is wrong'};cls='er'}
 else if(live&&x.ai&&x.ai.k==='failing'){s1={t:P.error.t,s:psf(x.ai.prob.errorTitle||P.error.s,{What:psCap(x.ai.prob.name)})};cls='er'}
 else if(live&&x.ai&&x.ai.k==='possible'){s1={t:P.warn.t,s:psf(P.warn.s,{pct:x.ai.pct,sees:x.ai.prob.sees})};cls='wa'}
 else if(x.mode==='paused'&&x.filamentErr){s1={t:P.printerError.t,s:P.printerError.s};cls='wa'}
 else if(live&&x.tipsOn&&/^(PLA|PETG)$/i.test(x.type||''))s1={t:P.tipCool.t,s:psf(P.tipCool.s,v)};
 else if(live&&x.tipsOn&&/^(ABS|ASA)$/i.test(x.type||''))s1={t:P.tipWarm.t,s:psf(P.tipWarm.s,v)};
 else if(x.mode==='done')s1={t:'Take your print off',s:x.hot?'Let it cool a little first':'It is cool enough to touch'};
 else if(x.mode==='failed')s1={t:'Check the plate and nozzle',s:'Look before you print again'};
 let s2=null;
 if(x.hot||live)s2=P.safety;
 else if(x.mode==='done'||x.mode==='failed')s2={t:'Safe to touch',s:'The door can be opened'};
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

/* ---------- the AI icon (header) and its sheet ---------- */
const psEye={watching:'eye',possible:'eyewarn',failing:'alert',down:'eyeoff'};
function aiBtn(){
 const ai=psAi(S.watch,Date.now()/1000);if(!ai||S.conn!=='ok')return '';
 const lbl=ai.k==='down'?psL().ai.unreachable:ai.k==='failing'?psL().ai.failing:ai.k==='possible'?psL().ai.possible:psL().ai.watching;
 return `<button class="ibtn aib ${ai.k}" data-act="aisheet" aria-label="Print watch: ${esc(lbl)}">${ic(psEye[ai.k],44)}</button>`;
}
function aiSheet(){
 const w=S.watch,ai=psAi(w,Date.now()/1000);if(!ai)return '';
 const L=psL().ai,now=Date.now()/1000;
 const head=ai.k==='down'?L.unreachable:ai.k==='failing'?L.failing:ai.k==='possible'?L.possible:L.watching;
 const verdict=w.status?psf(L.verdict,{verdict:w.status==='ok'?'looks fine':w.status==='warning'?'possible problem':'failing',pct:w.conf>0?w.conf:50}):'';
 const pic=w.alertAt?`<img class="wframe" src="/api/watch/frame?t=${w.alertAt}" alt="The camera picture from the last alert">`:'';
 return `<div class="ovl"><div class="sheet wide aish"><h3>${ic(psEye[ai.k],44)} ${esc(head)}</h3>${pic}
 <div class="aiL">${w.reason&&ai.k!=='down'?`<p>${esc(w.reason)}</p>`:''}${verdict&&ai.k!=='down'?`<div>${esc(verdict)}</div>`:''}${w.at?`<div>${esc(psf(L.when,{ago:psAgo(w.at,now)}))}</div>`:''}<div>${esc(psf(L.every,{min:w.every||3}))}</div>${w.model?`<div>${esc(psf(L.who,{model:w.model}))}</div>`:''}</div>
 <div class="row" style="gap:18px;margin-top:14px;flex-wrap:nowrap"><button class="btn" data-act="go" data-v="watch">Print watch settings</button><button class="btn pri" data-act="close">Close</button></div></div></div>`;
}

/* ---------- the print screen ---------- */
function psPrinter(){
 const nz=tLabel(S.nozzle),bd=tLabel(S.bed);
 const chip=(l,a,k,t)=>`<button class="pch ${t[1]}" data-act="heat" data-v="${k}" aria-label="${l} ${deg(a[0])}, ${t[0]}, change the temperature"><span>${l}</span><b>${deg(a[0])}</b><em>${t[0].toUpperCase()}</em></button>`;
 const lc=`<button class="pch lt ${S.light?'on':''}" data-act="light" aria-pressed="${S.light?'true':'false'}" aria-label="Chamber light, ${S.light?'on':'off'}"><span>Light</span><em>${S.light?'ON':'OFF'}</em></button>`;
 const draw=`<svg class="pdraw" viewBox="0 0 120 120" aria-hidden="true"><rect x="12" y="10" width="96" height="100" rx="8" fill="none" stroke="currentColor" stroke-width="3" opacity=".55"/><rect class="chm ${S.light?'on':''}" x="18" y="16" width="84" height="76" rx="4"/><rect class="pn ${nz[1]}" x="52" y="30" width="16" height="9" rx="2"/><path class="pn ${nz[1]}" d="M57 39h6l-3 8z"/><rect class="pb ${bd[1]}" x="24" y="78" width="72" height="8" rx="2"/><rect x="12" y="96" width="96" height="6" fill="currentColor" opacity=".35"/></svg>`;
 return `<div class="pbox"><div class="pbin">${draw}<div class="pchs">${chip('Nozzle',S.nozzle,'nozzle',nz)}${chip('Bed',S.bed,'bed',bd)}${lc}</div></div></div>`;
}
function printScreen(){
 const mode=S.mode,heat=mode==='heating',done=mode==='done',failed=mode==='failed',paused=mode==='paused',live=!done&&!failed;
 const ai=live?psAi(S.watch,Date.now()/1000):null,safe=psSafe(S.issues),top0=psTop(ai,safe),issue=top0,pi=pinfo()||{},two=pgMax()===1;
 const hp=Math.min(S.hp||0,two?1:2);
 const sf=safety(),hot=S.nozzle[0]>=45||S.bed[0]>=45;
 const pl=psPanel({mode,ai,safe,type:tipActiveType(),tipsOn:tipsOn(),hot,filamentErr:paused&&/filament|runout/i.test(S.err||'')});
 const state=top0?top0.k:'';
 // the top card
 const p=prep(),parts=pi.parts||[],pc=pi.partCount||parts.length;
 let part=parts[0]?'Part: '+parts[0]+(pc>1?' and '+(pc-1)+' more':''):'';
 if(pi.plate)part+=(part?'  ·  ':'')+(pi.plates?(part?'plate ':'Plate ')+pi.plate+' of '+pi.plates:'Plate '+pi.plate);
 const pct=heat?`Bed ${Math.round(p.noz?S.bed[0]:p.now)}° of ${Math.round(p.noz?S.bed[1]:p.tgt)}°`:S.pct+'%';
 const bar=heat?p.pct:S.pct;
 const right=heat?'':done||failed?'':fmt(rem());
 const ready=heat||done||failed?'':eta().replace('Done at','Ready by');
 const icon=state?ic(state==='er'?'alert':'eyewarn',34):'';
 const tt=issue?issue.t:pi.title||jn(),ps=issue?issue.s:part;
 const top=`<div class="pcard ${state}${paused?' pa':''}${done?' dn':''}${failed?' fl':''}${heat?' ht':''}" data-act="${issue&&issue.src==='ai'?'aisheet':'go'}" data-v="details"><div class="pcpic">${plateImg()||'<span class="ipn"></span>'}</div>
  <div class="pcr"><div class="pc1"><b class="pcs">${icon}${esc(psStatus(mode,ai,top0&&top0.word))}</b><span class="pcrb">${esc(ready)}</span></div>
  <div class="pc2">${esc(tt)}</div><div class="pc3">${esc(ps)}</div>
  <div class="pc4"><b class="pcp">${esc(pct)}</b><b class="pct">${esc(right)}</b></div>
  <div class="pbar2${heat?' wm':''}${live&&!paused&&!heat?' shim':''}"><i style="width:${bar}%"></i></div></div></div>`;
 // the buttons
 const stop=heat?`<button class="btn f1 stp" data-act="stopask"><span class="sq"></span>Cancel</button>`:`<button class="btn f1 stp dng hold${state==='er'?' ber':''}" data-hold><span class="sq"></span>Hold to stop<i></i></button>`;
 const acts=done||failed?`<div class="acts a3"><button class="btn pri f1" data-act="go" data-v="library">${ic('play',34)}Print again</button><button class="btn f1" data-act="done">Clear plate</button><button class="btn f1" data-act="go" data-v="details">Details${ic('right',34)}</button></div>`
  :`<div class="acts a3">${heat?'':!skipOffered()?'':`<button class="btn f1" data-act="go" data-v="objects">${ic('skip',34)}Skip part</button>`}${heat?'':paused?`<button class="btn pri f1 ${state==='wa'?'wa':''}" data-act="resume">${ic('play',38)}Resume</button>`:`<button class="btn pri f1 ${state==='wa'?'wa':''}" data-act="ask" data-v="pause">${ic('pause',38)}Pause</button>`}${stop}<button class="btn f1" data-act="go" data-v="details">Details${ic('right',34)}</button></div>`;
 const slot=(s,c)=>s?`<div class="islot ${c||''}"><b>${esc(s.t)}</b><span>${esc(s.s)}</span></div>`:'<div class="islot empty"></div>';
 const panel=`<div class="ipanel ${pl.cls}">${slot(pl.s1,'')}${slot(pl.s2,'sf')}</div>`;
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
