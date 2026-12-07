/* What the home screens need from the print: AI Watch and the watchdogs (psAi, psSafe, psTop), the issue words, the status word, the eye in the
   header with its detail sheet, and the clock screen saver's words (psSaver). The home screens themselves are in web/home.js.
   The words come from web/printstrings.js (made from help/printscreen.json, the one source the Tab5 uses too). The plan functions here are
   pure (state in, words out) so tools/web_check.js can test them without a page. */

const psf=(t,v)=>String(t).replace(/\{(\w+)\}/g,(m,k)=>v&&v[k]!=null?v[k]:m);
const psL=()=>PS.langs.en;
const psCap=s=>s?s[0].toUpperCase()+s.slice(1):s;
const psAgo=(at,now)=>{if(!at)return 'a moment ago';const m=Math.max(0,Math.round((now-at)/60));return m<1?'just now':m<60?m+' min ago':Math.round(m/60)+' h ago'};

/* What AI Watch says now: null when it is off or the print is not running; else {k: watching|possible|failing|down, pct, prob, ago}.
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

/* The status word, all capitals. */
function psStatus(mode,ai,word){
 const T=psL().status;
 if(word)return word;
 if(mode==='heating')return T.warming;
 if(mode==='paused')return ai&&ai.k==='failing'?T.failing:ai&&ai.k==='possible'?T.check:T.paused;
 if(mode==='done')return T.done;
 if(mode==='failed')return T.failed;
 return ai&&ai.k==='failing'?T.failing:ai&&ai.k==='possible'?T.check:T.printing;
}

/* ---------- the eye (header): AI Watch and Health in one round icon ---------- */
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
// the evidence behind the last look, in plain words: what kind of finding it was, how many looks agree, how many pictures were compared, the light
function psAiEvidence(w,L){
 const o=[],kind={print:L.kindPrint,safety:L.kindSafety,camera:L.kindCamera,light:L.kindLight,unclear:L.kindUnclear}[w.class];
 if(kind)o.push(kind);
 if(w.need>0&&w.votes>0)o.push(psf(L.votes,{votes:w.votes,need:w.need}));
 if(w.frames>1)o.push(psf(L.frames,{frames:w.frames}));
 if(w.lightAuto)o.push(L.lightAuto);
 return o;
}
function aiSheet(){
 const w=S.watch,ai=psAi(w,Date.now()/1000);if(!ai)return '';
 const L=psL().ai,now=Date.now()/1000;
 const head=ai.k==='down'?L.unreachable:ai.k==='failing'?L.failing:ai.k==='possible'?L.possible:L.watching;
 const verdict=w.status?psf(L.verdict,{verdict:w.status==='ok'?'looks fine':w.status==='warning'?'possible problem':'failing',pct:w.conf>0?w.conf:50}):'';
 const pic=w.alertAt?`<img class="wframe" src="/api/watch/frame?t=${w.alertAt}" alt="The camera picture from the last alert">`:'';
 return `<div class="ovl"><div class="sheet wide aish"><button class="x" data-act="close" aria-label="Close">&times;</button><h3>${ic(psEye[ai.k],44)} ${esc(head)}</h3>${pic}
 <div class="aiL">${w.reason&&ai.k!=='down'?`<p>${esc(w.reason)}</p>`:''}${verdict&&ai.k!=='down'?`<div>${esc(verdict)}</div>`:''}${w.at?`<div>${esc(psf(L.when,{ago:psAgo(w.at,now)}))}</div>`:''}<div>${esc(psf(L.every,{min:w.every||3}))}</div>${w.model?`<div>${esc(psf(L.who,{model:w.model}))}</div>`:''}${psAiEvidence(w,L).map(t=>`<div>${esc(t)}</div>`).join('')}</div>
 ${S.health?`<div class="aiH ${S.health}">${esc(healthLine())}<button class="btn sm" data-act="go" data-v="health">Open Health</button></div>`:''}
 <div class="row" style="gap:18px;margin-top:14px;flex-wrap:nowrap"><button class="btn" data-act="go" data-v="watch">AI Watch settings</button><button class="btn pri" data-act="close">Close</button></div></div></div>`;
}

/* ---------- the clock screen saver (dim stage): same rules as paddy_saver_card in the Tab5 core ---------- */
// in: {mode, conn, pct, remMin, now (unix s), endedAt, bed:[now,target], nozzle:[now,target], stage (heating step), ai, issue, units, hm}
// out: {kind, status, line1, line2, alert, bar (percent or -1), time (minutes left or -1), level: ''|'wa'|'er'}
function psSaver(x){
 const L=psL().saver,T=psL().status,live=['printing','paused','heating'].includes(x.mode);
 const o={kind:'ready',status:L.ready,line1:'',line2:'',alert:'',bar:-1,time:-1,level:'',at:''};
 const deg=v=>x.units==='F'?Math.round(v*9/5+32)+'°F':Math.round(v)+'°C';
 if(x.conn!=='ok'){o.kind='offline';o.status=L.offline;return o}
 const at=x.remMin>0?x.readyBy||'':'';
 const ago=x.endedAt&&x.now>x.endedAt?psAgo(x.endedAt,x.now):'';
 // a heater aimed above where it is means warming up, never cooling, whatever the mode word says yet
 const warmUp=(x.mode==='idle'||x.mode==='done')&&(x.bed[1]>x.bed[0]+3||x.nozzle[1]>x.nozzle[0]+3);
 if(x.mode==='heating'||warmUp){
  const noz=(x.stage||0)>=2||(warmUp&&x.nozzle[1]>x.nozzle[0]+3&&!(x.bed[1]>x.bed[0]+3)),now=noz?x.nozzle[0]:x.bed[0],tgt=noz?x.nozzle[1]:x.bed[1];
  o.kind='warming';o.status=T.warming;o.bar=tgt>0?Math.max(0,Math.min(100,Math.round(now*100/tgt))):0;o.time=x.remMin>0?x.remMin:-1;
  o.line2=at?psf(L.readyByBed,{at,temp:deg(now)+' of '+deg(tgt)}):psf(L.readyByBed.replace(/^Ready by \{at\} · /,''),{temp:deg(now)+' of '+deg(tgt)});
  o.at=at?psf(L.readyBy,{at}):'';
 }else if(live){
  o.kind=x.mode==='paused'?'paused':'printing';o.status=x.mode==='paused'?T.paused:T.printing;o.bar=x.pct;o.time=x.remMin;
  o.line2=at?psf(L.readyByPct,{at,pct:x.pct}):x.pct+'%';
  o.at=at?psf(L.readyBy,{at}):'';
 }else if(x.mode==='done'){
  const hot=x.band!==undefined?x.band>0:Math.max(x.bed[0],x.nozzle[0])>=40;
  o.kind=hot?'cooling':'done';o.status=hot?T.cooling:L.done;
  if(ago)o.line1=psf(L.finished,{ago});
  o.line2=hot?psf(L.cooling,{name:x.nozzle[0]>x.bed[0]?'Nozzle':'Plate',temp:deg(Math.max(x.bed[0],x.nozzle[0]))}):L.remove;
 }else if(x.mode==='failed'){
  o.kind='failed';o.status=T.failed;if(ago)o.line1=psf(L.failedAgo,{ago});
 }else if(x.band!==undefined?x.band>0:Math.max(x.bed[0],x.nozzle[0])>=40){o.kind='cooling';o.status=T.cooling;o.line2=psf(L.cooling,{name:x.nozzle[0]>x.bed[0]?'Nozzle':'Plate',temp:deg(Math.max(x.bed[0],x.nozzle[0]))})}
 if(live&&x.ai&&(x.ai.k==='possible'||x.ai.k==='failing')){
  o.level=x.ai.k==='failing'?'er':'wa';o.status=psStatus(x.mode,x.ai);
  o.alert=x.ai.k==='possible'?psf(L.lookWarn,{what:x.ai.prob.name}):L.look;
 }
 return o;
}
