'use strict';
/* The home screens, built to the working reference design/mockups/home-v26.html.
   Every screen is drawn on a 680 x 382.5 canvas that is scaled to the panel (x1.88 at 1280 x 720; a phone held upright gets a taller canvas
   with the pieces stacked), so every number below is a canvas pixel, the same as in the mock. The words come from web/printstrings.js
   (help/printscreen.json, shared with the Tab5): titles at most 24 characters, subtitles at most 34, one line, never wrapped or cut with dots.
   The plan functions are pure (state in, words and colors out) so tools/web_check.js can test them without a page. */

const HS={W:680,H:382.5,PW:520,PH:580,RED:'#c0261b',AMB:'#b35c00',BLU:'#0a54d4',GRN:'#14692f',HOT_C:45};

/* ---------- icons (24 x 24 outlines, the Tabler set the mock uses) ---------- */
const HI={
 'hand-stop':'<path d="M8 13v-7.5a1.5 1.5 0 0 1 3 0v6.5"/><path d="M11 5.5v-2a1.5 1.5 0 1 1 3 0v8.5"/><path d="M14 5.5a1.5 1.5 0 0 1 3 0v6.5"/><path d="M17 7.5a1.5 1.5 0 0 1 3 0v8.5a6 6 0 0 1-6 6h-2h.208a6 6 0 0 1-5.012-2.7l-.196-.3c-.312-.479-1.407-2.388-3.286-5.728a1.5 1.5 0 0 1 .536-2.022a1.867 1.867 0 0 1 2.28.28l1.47 1.47"/>',
 'hand-grab':'<path d="M8 11v-3.5a1.5 1.5 0 0 1 3 0v3.5"/><path d="M11 10.5v-4a1.5 1.5 0 0 1 3 0v4"/><path d="M14 10.5v-2.5a1.5 1.5 0 0 1 3 0v6.5a6 6 0 0 1-6 6h-1.5a6 6 0 0 1-5-2.7l-2.6-4.5a1.5 1.5 0 0 1 2.3-1.8l1.8 1.5"/>',
 door:'<path d="M14 12v.01"/><path d="M3 21h18"/><path d="M6 21v-16a2 2 0 0 1 2-2h8a2 2 0 0 1 2 2v16"/>',
 clock:'<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 3"/>',
 eraser:'<path d="M19 20h-10.5l-4.21-4.3a1 1 0 0 1 0-1.41l10-10a1 1 0 0 1 1.41 0l5 5a1 1 0 0 1 0 1.41l-9.2 9.3"/><path d="M18 13.3l-6.3-6.3"/>',
 pause:'<rect x="6" y="5" width="4" height="14" rx="1"/><rect x="14" y="5" width="4" height="14" rx="1"/>',
 square:'<rect x="5" y="5" width="14" height="14" rx="2"/>',
 flame:'<path d="M12 12c2-2.96 0-7-1-8 0 3.038-1.773 4.741-3 6-1.226 1.26-2 3.24-2 5a6 6 0 1 0 12 0c0-1.532-1.056-3.94-2-5-1.786 3-2.791 3-4 2z"/>',
 dot:'<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="1"/>',
 check:'<circle cx="12" cy="12" r="9"/><path d="M9 12l2 2l4-4"/>',
 triangle:'<path d="M12 9v4"/><path d="M10.363 3.591l-8.106 13.534a1.914 1.914 0 0 0 1.636 2.871h16.214a1.914 1.914 0 0 0 1.636-2.87l-8.106-13.536a1.914 1.914 0 0 0-3.274 0z"/><path d="M12 16h.01"/>',
 octagon:'<path d="M12 8v4"/><path d="M12 16h.01"/><path d="M7.86 2h8.28l5.86 5.86v8.28l-5.86 5.86h-8.28l-5.86-5.86v-8.28z"/>',
 books:'<rect x="5" y="4" width="4" height="16" rx="1"/><rect x="9" y="4" width="4" height="16" rx="1"/><path d="M5 8h4M9 16h4"/><path d="M13.8 4.56l2.18-.53c.56-.135 1.13.19 1.28.73l3.7 13.42a1.02 1.02 0 0 1-.63 1.22l-.13.04l-2.18.53c-.56.135-1.13-.19-1.28-.73l-3.7-13.42a1.02 1.02 0 0 1 .63-1.22z"/>',
 eye:'<path d="M10 12a2 2 0 1 0 4 0a2 2 0 0 0-4 0"/><path d="M21 12c-2.4 4-5.4 6-9 6c-3.6 0-6.6-2-9-6c2.4-4 5.4-6 9-6c3.6 0 6.6 2 9 6"/>',
 eyewarn:'<path d="M12 18c-3.6 0-6.6-2-9-6c2.4-4 5.4-6 9-6c3.6 0 6.6 2 9 6"/><path d="M12 9.5v3"/><path d="M12 15.5h.01"/>',
 eyeoff:'<path d="M10.585 10.587a2 2 0 0 0 2.829 2.828"/><path d="M16.681 16.673a8.717 8.717 0 0 1-4.681 1.327c-3.6 0-6.6-2-9-6c1.272-2.12 2.712-3.678 4.32-4.674m2.86-1.146a9.055 9.055 0 0 1 1.82-.18c3.6 0 6.6 2 9 6c-.666 1.11-1.379 2.067-2.138 2.87"/><path d="M3 3l18 18"/>',
 wifi:'<path d="M12 18l.01 0"/><path d="M9.172 15.172a4 4 0 0 1 5.656 0"/><path d="M6.343 12.343a8 8 0 0 1 11.314 0"/><path d="M3.515 9.515c4.686-4.687 12.284-4.687 16.97 0"/>',
 bulb:'<path d="M3 12h1m8-9v1m8 8h1m-15.4-6.4l.7.7m12.1-.7l-.7.7"/><path d="M9 16a5 5 0 1 1 6 0a3.5 3.5 0 0 0-1 3a2 2 0 0 1-4 0a3.5 3.5 0 0 0-1-3"/><path d="M9.7 17h4.6"/>',
 gear:'<path d="M10.325 4.317c.426-1.756 2.924-1.756 3.35 0a1.724 1.724 0 0 0 2.573 1.066c1.543-.94 3.31.826 2.37 2.37a1.724 1.724 0 0 0 1.065 2.572c1.756.426 1.756 2.924 0 3.35a1.724 1.724 0 0 0-1.066 2.573c.94 1.543-.826 3.31-2.37 2.37a1.724 1.724 0 0 0-2.572 1.065c-.426 1.756-2.924 1.756-3.35 0a1.724 1.724 0 0 0-2.573-1.066c-1.543.94-3.31-.826-2.37-2.37a1.724 1.724 0 0 0-1.065-2.572c-1.756-.426-1.756-2.924 0-3.35a1.724 1.724 0 0 0 1.066-2.573c-.94-1.543.826-3.31 2.37-2.37c1 .608 2.296.07 2.572-1.065z"/><circle cx="12" cy="12" r="3"/>',
 play:'<path d="M7 4v16l13-8z"/>',
 'chev-l':'<path d="M15 6l-6 6l6 6"/>',
 'chev-r':'<path d="M9 6l6 6l-6 6"/>'
};
const hi=(n,cls='')=>`<svg class="hi ${cls}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${HI[n]||''}</svg>`;
// the printing icon: a toolhead that slides along the rail while the print runs (still when animations are off)
const HS_NOZZLE='<svg class="hi hbi" viewBox="0 0 44 44" aria-hidden="true"><rect x="3" y="4" width="38" height="36" rx="5" fill="none" stroke="currentColor" stroke-width="3"/><line x1="8" y1="14" x2="36" y2="14" stroke="currentColor" stroke-width="3"/><g class="nz"><rect x="18" y="14" width="8" height="8" rx="2" fill="currentColor"/><polygon points="19,22 25,22 22,28" fill="currentColor"/></g><line x1="9" y1="34" x2="35" y2="34" stroke="currentColor" stroke-width="3"/></svg>';

/* ---------- small pure helpers ---------- */
const hsF=(t,v)=>String(t).replace(/\{(\w+)\}/g,(m,k)=>v&&v[k]!=null?v[k]:m);
const hsFmt=m=>{m=Math.max(0,Math.round(m));const h=Math.floor(m/60),mm=m%60;return h?`${h} h ${mm} m`:`${mm} min`};
const hsAgoMin=m=>m<1?'just now':m<60?m+' min ago':Math.round(m/60)+' h ago';
// the percentage's size by its digits (canvas px): one digit 128, two 116, three 100
const hsPctSize=n=>{const d=String(n).length;return d<=1?128:d===2?116:100};
// the door tip comes only from the REPORTED filament: PLA and PETG like cool air, ABS and ASA warm; anything else (or nothing reported) gets none
const hsDoorTip=type=>/^(PLA|PETG)$/i.test(type||'')?'tipCool':/^(ABS|ASA)$/i.test(type||'')?'tipWarm':'';

/* The colors of each state (the mock's frames 1 to 7; paused and failed use the same family). */
const HS_TH={
 printing:{bg:'#dbe8ff',hc:'#0a6cff',sc:'#0a54d4',subc:'#33405a',pcc:'#0a54d4',bar:'#0a54d4'},
 paused:{bg:'#ffe9c7',hc:'#b35c00',sc:'#a85a00',subc:'#6a4a1a',pcc:'#a85a00',bar:'#d97706'},
 warming:{bg:'#ffe9c7',hc:'#b35c00',sc:'#a85a00',subc:'#6a4a1a',pcc:'#a85a00',bar:'#d97706'},
 ready:{bg:'#e9ecf2',hc:'#44506a',sc:'#44506a',subc:'#44506a',pcc:'#44506a',bar:'#44506a'},
 doneHot:{bg:'#d9f3df',hc:'#16692f',sc:'#14692f',subc:'#2c5a3a',pcc:'#14692f',bar:'#14692f'},
 doneCool:{bg:'#d9f3df',hc:'#16692f',sc:'#14692f',subc:'#2c5a3a',pcc:'#14692f',bar:'#14692f'},
 failed:{bg:'#fde4e1',hc:'#c0261b',sc:'#c0261b',subc:'#6a2a24',pcc:'#c0261b',bar:'#c0261b'},
 warning:{bg:'#e8890c',cls:'warnc',hc:'#fff',tc:'#fff',sc:'#fff',subc:'#fff',pcc:'#fff',bar:'#fff',barBg:'rgba(255,255,255,.35)'},
 error:{bg:'#d3322a',cls:'errc',hc:'#fff',tc:'#fff',sc:'#fff',subc:'#fff',pcc:'#fff',bar:'#fff',barBg:'rgba(255,255,255,.35)'}
};
const HS_BTN={printing:'p',paused:'p',warming:'w',ready:'i',doneHot:'d',doneCool:'d',failed:'d',warning:'a',error:'e'};

/* The plan of the main page. in x: {mode, units, pct, remMin, readyBy, bed:[now,target], nozzle:[now,target], warm:{name,now,tgt}|null,
   ai, safe (psAi, psSafe results), type (the REPORTED filament), tipsOn, door, notices, filamentErr, endedMin (minutes since the print ended, -1 unknown),
   tookMin (-1 unknown), layers, coolMin (-1 unknown), conn}
   out: {key, th, status, icon, big, bigSize, sub, pc:{kind:'pct'|'deg', n, lab}, bar, slots:[s1,s2], btn, top} */
function hsPlan(x){
 const P=psL().panel,T=psL().status,H=psL().home,S_=psL().saver;
 const deg=v=>x.units==='F'?Math.round(v*9/5+32)+'°':Math.round(v)+'°';
 const live=['printing','paused','heating'].includes(x.mode),paused=x.mode==='paused',done=x.mode==='done',failed=x.mode==='failed';
 const hotMax=Math.max(x.bed[0],x.nozzle[0]),hot=hotMax>HS.HOT_C,nozHot=x.nozzle[0]>x.bed[0];
 const top=live?psTop(x.ai,x.safe):null;
 let key;
 if(top)key=top.k==='er'?'error':'warning';
 else if(x.mode==='heating'||(!live&&x.warm))key='warming';
 else if(paused)key='paused';
 else if(x.mode==='printing')key='printing';
 else if(done)key=hot?'doneHot':'doneCool';
 else if(failed)key='failed';
 else key='ready';
 const th=HS_TH[key];
 const ended=x.endedMin>=0?hsAgoMin(x.endedMin):'';
 const o={key,th,btn:HS_BTN[key],top,bigSize:0,pc:null,bar:{w:0},slots:[null,null],hot,live};
 // ---- the words on the left ----
 const lead=x.remMin>0?hsFmt(x.remMin):'';
 const readyBy=x.remMin>0&&x.readyBy?hsF(S_.readyBy,{at:x.readyBy}):'';
 if(key==='warning'||key==='error'){
  o.status=psStatus(x.mode,x.ai,top.word);o.icon=key==='error'?'octagon':'triangle';o.pulse=true;
  o.big=top.t;o.bigSize=40;o.sub=top.s;o.pc={kind:'pct',n:x.pct};o.bar={w:x.pct};
 }else if(key==='warming'){
  const w=x.warm||{name:'Bed',now:x.bed[0],tgt:x.bed[1]};
  o.status=T.warming;o.icon='flame';o.big=lead||(x.mode==='heating'?H.startingSoon:H.preheating);o.sub=readyBy||(x.mode==='heating'?'':H.preheatSub);
  o.pc={kind:'deg',n:deg(w.now),lab:hsF(H.heaterLab,{name:String(w.name).toLowerCase(),temp:deg(w.tgt)})};
  o.bar={w:w.tgt>0?Math.max(0,Math.min(100,Math.round(w.now*100/w.tgt))):0};
 }else if(key==='printing'||key==='paused'){
  o.status=paused?T.paused:T.printing;o.icon=paused?'pause':'nozzle';o.big=lead||H.almostDone;o.sub=readyBy;
  o.pc={kind:'pct',n:x.pct};o.bar={w:x.pct};
 }else if(key==='ready'){
  o.status=T.ready;o.icon='dot';
  if(hot){o.big=ended?hsF(S_.finished,{ago:ended}):H.plateCooling;o.bigSize=38;o.sub=ended?H.plateCooling:H.waitTouch;o.pc={kind:'deg',n:deg(hotMax),lab:nozHot?H.nozzleLab:H.plateLab,hot:true}}
  else{o.big=H.readyToPrint;o.bigSize=40;o.sub=H.readySub;o.pc={kind:'deg',n:deg(x.bed[0]),lab:H.plateLab}}
 }else if(key==='failed'){
  o.status=T.failed;o.icon='octagon';o.big=H.failedBig;o.sub=hsF(H.failedSub,{pct:x.pct});o.pc={kind:'pct',n:x.pct};o.bar={w:x.pct};
 }else{ // done
  o.status=T.done;o.icon='check';o.big=ended||'just now';
  o.sub=x.tookMin>0?hsF(H.tookFor,{dur:hsFmt(x.tookMin)}):x.layers>0?hsF(H.layersDone,{n:x.layers}):H.printDone;
  o.pc={kind:'pct',n:100};o.bar={w:100};
 }
 // ---- the two instruction slots ----
 const slot=(i,c,t,s,beat)=>({i,c,t,s,beat:!!beat});
 const fromP=(k,v)=>({t:psf(P[k].t,v),s:psf(P[k].s,v)});
 const hotName=nozHot?'Nozzle':'Bed';
 if(live){
  // slot 1: the one thing to do now (or the problem); slot 2: the safety line while anything is above 45
  let s1=null;
  if(x.safe&&x.safe.k==='er'){const p=fromP('lookError');s1=slot('triangle',HS.RED,p.t,p.s)}
  else if(x.ai&&x.ai.k==='failing'){s1=slot('square',HS.RED,P.error.t,psf(x.ai.prob.errorTitle||P.error.s,{What:psCap(x.ai.prob.name)}))}
  else if(x.safe){const p=fromP('issueWarn');s1=slot('triangle',HS.AMB,p.t,p.s)}
  else if(x.ai&&x.ai.k==='possible'){s1=slot('pause',HS.AMB,P.warn.t,psf(P.warn.s,{what:x.ai.prob.name}))}
  else if(paused&&x.filamentErr){const p=fromP('printerError');s1=slot('triangle',HS.AMB,p.t,p.s)}
  else if(x.door){const p=fromP('doorOpen');s1=slot('door',HS.AMB,p.t,p.s)}
  else if(x.notices>0){const p=fromP(x.notices>1?'noticeN':'notice1',{n:x.notices});s1=slot('triangle',HS.AMB,p.t,p.s)}
  else if(x.mode==='heating'||x.warm){const w=x.warm||{name:'Bed',now:x.bed[0],tgt:x.bed[1]};const p=fromP('warming',{name:w.name,temp:deg(w.now)+(w.tgt>0?' of '+deg(w.tgt):'')});s1=slot('clock',HS.BLU,p.t,p.s)}
  else if(x.tipsOn&&hsDoorTip(x.type)){const k=hsDoorTip(x.type),p=fromP(k,{material:x.type});s1=slot('door',HS.AMB,p.t,p.s)}
  o.slots[0]=s1;
  if(hot||x.mode==='printing'||x.mode==='paused'){const p=fromP('safety');o.slots[1]=slot('hand-stop',HS.RED,p.t,p.s,true)}
 }else if(hot){
  // nothing is printing but it is hot: the warning leads and no removal prompt is shown
  const p=fromP('safetyTemp',{name:hotName,deg:deg(hotMax)});o.slots[0]=slot('hand-stop',HS.RED,p.t,p.s,true);
  if(done){const w=x.coolMin>0?fromP('coolWait',{min:x.coolMin}):fromP('coolWaitNo');o.slots[1]=slot('clock',HS.BLU,w.t,w.s)}
  else if(failed){const w=fromP('failedCheck');o.slots[1]=slot('triangle',HS.AMB,w.t,w.s)}
  else{const w=x.endedMin>=0?fromP('clearPlateAgo',{ago:ended}):fromP('pickPrint');o.slots[1]=slot(x.endedMin>=0?'eraser':'books',HS.BLU,w.t,w.s)}
 }else if(done){
  const a=fromP('removePart',{deg:deg(x.bed[0])}),b=fromP('clearPlate');
  o.slots=[slot('hand-grab',HS.GRN,a.t,a.s),slot('eraser',HS.BLU,b.t,b.s)];
 }else if(failed){
  const a=fromP('failedCheck'),b=fromP('safeTouch');o.slots=[slot('triangle',HS.AMB,a.t,a.s),slot('check',HS.GRN,b.t,b.s)];
 }else{
  const a=fromP('pickPrint'),b=fromP('safeTouch');o.slots=[slot('books',HS.BLU,a.t,a.s),slot('check',HS.GRN,b.t,b.s)];
 }
 return o;
}

/* ---------- the screensaver: one block (clock, status, time left, percentage, bar, safety line) that moves as a group ---------- */
const HS_SV={W:420,H:206,LOOP:12,M:14};
// Where the block sits in minute n: round a slow loop (an ellipse) that takes LOOP minutes, always fully on the canvas. Nothing stays put.
function hsSaverPos(n,cw,ch,bw,bh){
 const M=HS_SV.M,rx=Math.max(0,cw-bw-2*M),ry=Math.max(0,ch-bh-2*M),a=2*Math.PI*(n%HS_SV.LOOP)/HS_SV.LOOP;
 return{x:Math.round(M+rx*(1+Math.cos(a))/2),y:Math.round(M+ry*(1+Math.sin(a))/2)};
}
// The saver's block, from psSaver's answer o. ctx: {clock:'9:41 PM', hot, pos:{x,y}}
function hsSaverHtml(o,ctx){
 const kcol={printing:'#5aa0ff',warming:'#ffb347',paused:'#ffb347',cooling:'#7fc4ee',done:'#5fdc94',failed:'#ff6b6b',ready:'#b4bac4',offline:'#b4bac4'}[o.kind]||'#b4bac4';
 const alert=o.level?' al '+o.level:'';
 const lead=o.time>=0?hsFmt(o.time):o.line1||'';
 const sub=o.at?o.at:(o.time>=0?'':o.line2)||'';
 const pc=(o.kind==='printing'||o.kind==='paused')&&o.bar>=0?o.bar:-1;
 const safety=ctx.safety?`<div class="n2">${hi('hand-stop','hp')}<span class="hfl">${esc(psL().panel.safety.t)}</span></div>`:'';
 return `<div class="blk${alert}${pc>=0?' hasp':''}" style="left:${ctx.pos.x}px;top:${ctx.pos.y}px;--kc:${kcol}"><div class="clk">${esc(ctx.clock)}</div><div class="st2 hfl">${esc(o.status)}</div>${lead?`<div class="t2 hfl${o.time>=0?'':' txt'}">${esc(lead)}</div>`:''}${sub?`<div class="r2 hfl">${esc(sub)}</div>`:''}${pc>=0?`<div class="hp2">${pc}%</div>`:''}${o.alert?`<div class="r2 al2 hfl">${esc(o.alert)}</div>`:''}${o.bar>=0?`<div class="b2"><i style="width:${o.bar}%"></i></div>`:''}${safety}</div>`;
}

/* ---------- drawing the home ---------- */
// h: {name, wifi:'ok'|'st'|'bad', pg, ai:{k,ic,label,go}|null, spools:[{c,act,dim}], light}
function hsHeader(h,th){
 const dots=[0,1,2,3].map(k=>`<button class="pgd${k===h.pg?' on':''}" data-act="page" data-v="${k}" aria-label="Page ${k+1} of 4"${k===h.pg?' aria-current="true"':''}><i></i></button>`).join('');
 const ai=h.ai?`<button class="ib aic ${h.ai.k}" ${h.ai.go} aria-label="${esc(h.ai.label)}">${hi(h.ai.ic)}</button>`:'';
 const sp=h.spools&&h.spools.length?`<button class="spl" data-act="go" data-v="filaments" aria-label="Filaments">${h.spools.map(s=>`<i class="hsd${s.act?' act':''}${s.dim?' dim':''}" style="background:${s.c}"></i>`).join('')}</button>`:'';
 return `<div class="hd"><div class="hhl"><span class="hwf ${h.wifi}" aria-label="${h.wifi==='bad'?'Offline':h.wifi==='st'?'Not updated for a while':'Connected'}">${hi('wifi')}</span><span class="hpname hfl">${esc(h.name)}</span></div><nav class="pg" style="color:${th.hc}" aria-label="Pages">${dots}</nav><div class="hhr">${ai}${sp}<button class="ib hlamp${h.light?' on':''}" data-act="light" aria-label="Chamber light, ${h.light?'on':'off'}" aria-pressed="${h.light?'true':'false'}">${hi('bulb')}</button><button class="ib" data-act="go" data-v="settings" aria-label="Menu">${hi('gear')}</button></div></div>`;
}
// b: {btn, paused, skip (a part can be skipped)}. Positions are the mock's (left, width in canvas px; all at top 326).
function hsButtons(b){
 const pause=tone=>b.paused?`<button class="hbt ${tone}" style="left:25.294%;width:22.059%" data-act="resume">${tone?hi('play'):''}Resume</button>`:`<button class="hbt ${tone}" style="left:25.294%;width:22.059%" data-act="ask" data-v="pause">${tone?hi('pause'):''}Pause</button>`;
 const skip=b.skip?`<button class="hbt" style="left:2.059%;width:22.059%" data-act="go" data-v="objects">Skip part</button>`:`<button class="hbt off" style="left:2.059%;width:22.059%" disabled aria-label="Skip part, not available">Skip part</button>`;
 const det=`<button class="hbt" style="left:74.706%;width:23.235%" data-act="go" data-v="details">Details</button>`;
 const hold=r=>`<button class="hbt ${r?'r ':''}hold" style="left:48.529%;width:25.0%" data-hold>${r?hi('square'):''}Hold to stop<i></i><s class="hring"></s></button>`;
 switch(b.btn){
  case 'p':return skip+pause('p')+hold(false)+det;
  case 'a':return skip+pause('a')+hold(false)+det;
  case 'e':return skip+pause('')+hold(true)+det;
  case 'w':return `<button class="hbt" style="left:2.059%;width:47.353%" data-act="stopask">Cancel</button><button class="hbt" style="left:50.588%;width:47.353%" data-act="go" data-v="details">Details</button>`;
  case 'i':return `<button class="hbt p lg" style="left:2.059%;width:47.353%" data-act="go" data-v="library">${hi('books')}Library</button><button class="hbt" style="left:50.588%;width:22.941%" data-act="go" data-v="filaments">Filaments</button><button class="hbt" style="left:74.706%;width:23.235%" data-act="go" data-v="controls">Controls</button>`;
  default:return `<button class="hbt p" style="left:2.059%;width:47.353%" data-act="go" data-v="library">Print again</button><button class="hbt" style="left:50.588%;width:47.353%" data-act="donelib">${hi('books')}Library</button>`;
 }
}
const hsRow=(s,top)=>s?`<div class="hrow r${top}"><i class="hic" style="color:${s.c}">${hi(s.i,s.beat?'hp':'')}</i><div><b class="hfl">${esc(s.t)}</b><span class="hfl">${esc(s.s)}</span></div></div>`:'';
function hsMain(p,x){
 const th=p.th,pc=p.pc;
 const pcHtml=!pc?'':pc.kind==='pct'?`<div class="pcw" style="color:${th.pcc}"><span style="font-size:${hsPctSize(pc.n)}px">${esc(pc.n)}</span><small>%</small></div>`
  :`<div class="pcw" style="color:${pc.hot?HS.RED:th.pcc}"><span style="font-size:116px">${esc(pc.n)}</span><em>${esc(pc.lab)}</em></div>`;
 const big=`<div class="hbig hfl" style="${p.bigSize?`font-size:${p.bigSize}px;margin-top:${p.bigSize>=40?10:12}px;`:''}">${esc(p.big)}</div>`;
 const icon=p.icon==='nozzle'?HS_NOZZLE:hi(p.icon,'hbi'+(p.pulse?' hp':''));
 return `<div class="left" style="color:${th.tc||'#10131a'}"><div class="hst" style="color:${th.sc}">${icon}<span class="hfl">${esc(p.status)}</span></div>${big}${p.sub?`<div class="sub hfl" style="color:${th.subc}">${esc(p.sub)}</div>`:''}</div>${pcHtml}`
  +`<div class="bar"${th.barBg?` style="background:${th.barBg}"`:''}><i${p.key==='printing'?' class="hshim"':''} style="width:${p.bar.w}%;background:${th.bar}"></i></div>${hsRow(p.slots[0],1)}${hsRow(p.slots[1],2)}`;
}

/* Page 2: the printer. d: {nozzle:[lab,cls,deg], bed:[...], light, speed, fan, wifi} */
function hsPrinter(d){
 const chip=(a,k)=>`<button class="chip ${a.cls}" data-act="heat" data-v="${k}" aria-label="${k==='bed'?'Bed':'Nozzle'} ${esc(a.deg)}, ${esc(a.lab)}, change the temperature"><span>${k==='bed'?'Bed':'Nozzle'} ${esc(a.deg)}</span><small>${esc(a.lab.toUpperCase())}</small></button>`;
 const draw=`<svg viewBox="0 0 100 100" aria-hidden="true"><defs><radialGradient id="gp" cx="50%" cy="22%" r="85%"><stop offset="0" stop-color="${d.light?'#f1f4fa':'#7a808c'}"/><stop offset=".55" stop-color="${d.light?'#939cac':'#4a505b'}"/><stop offset="1" stop-color="#3b414c"/></radialGradient></defs><rect x="9" y="4" width="82" height="92" rx="7" fill="#33363d" stroke="#5a5e68" stroke-width="2"/><rect x="15" y="20" width="70" height="70" rx="4" fill="url(#gp)"/><rect x="15" y="9" width="70" height="8" rx="2" fill="#242730"/><rect x="22" y="78" width="56" height="6" class="hpb ${d.bed.cls}"/><rect x="44" y="38" width="13" height="11" rx="2" class="hpn ${d.nozzle.cls}"/></svg>`;
 return `<div class="pic pr">${draw}</div>${chip(d.nozzle,'nozzle').replace('class="chip','class="chip c1')}${chip(d.bed,'bed').replace('class="chip','class="chip c2')}<button class="chip c3 hlt${d.light?' on':''}" data-act="light" aria-pressed="${d.light?'true':'false'}" aria-label="Chamber light, ${d.light?'on':'off'}"><span>Light</span><small>${d.light?'ON':'OFF'}</small></button>`
  +`<div class="hcard c4">${d.rows.map(r=>`<div class="dr"><span>${esc(r[0])}</span><b class="hfl">${esc(r[1])}</b></div>`).join('')}</div>`;
}
/* Page 3: the print. d: {pic (html), title, part, rows:[[label,value]]} */
function hsPrint(d){
 return `<div class="pic pl">${d.pic}</div><div class="httl"><div class="t1 hfl">${esc(d.title)}</div>${d.part?`<div class="t2 hfl">${esc(d.part)}</div>`:''}</div><div class="hcard c5">${d.rows.map(r=>`<div class="dr"><span>${esc(r[0])}</span><b class="hfl">${esc(r[1])}</b></div>`).join('')}</div>`;
}
/* Page 4: the camera. d: {cam (html)} */
const hsCamera=d=>`<button class="pic hcm" data-act="go" data-v="camera" aria-label="Open the live camera">${d.cam}</button>`;

// The left and right page buttons at the screen edges (hidden on a narrow phone by the style sheet; the end pages hide the one that has nowhere to go)
const hsChevrons=pg=>`<button class="pgc l" data-act="pagedir" data-v="-1" aria-label="Previous page"${pg<=0?' hidden':''}>${hi('chev-l')}</button><button class="pgc r" data-act="pagedir" data-v="1" aria-label="Next page"${pg>=3?' hidden':''}>${hi('chev-r')}</button>`;

/* One frame: tint, header, the page. x: the plan input; h: the header data; pages: {printer, print, camera} html builders results. */
function hsFrame(p,h,body,btn){
 const th=p.th;
 return `<div class="hs ${p.key}" data-k="${p.key}" style="background:${th.bg};--hc:${th.hc}"><div class="hbg${th.cls?' '+th.cls:''}" style="background:${th.bg}"></div><div class="hcv">${hsHeader(h,th)}${body}${hsButtons(btn)}</div>${hsChevrons(h.pg)}</div>`;
}

// Make every line fit on one line by scaling its type down (never wrapped, never cut with dots). Call after the html is in the page.
function hsFitText(root){
 root.querySelectorAll('.hfl').forEach(el=>{
  el.style.fontSize='';
  const f0=parseFloat(getComputedStyle(el).fontSize)||16;let fs=f0,n=0;
  while(el.scrollWidth>el.clientWidth+.5&&fs>7&&n++<80){fs-=fs>30?1:.5;el.style.fontSize=fs+'px'}
  el.dataset.k=(fs/f0).toFixed(2);
 });
}
if(typeof module!=='undefined')module.exports={hsPlan,hsSaverPos,HS,hsDoorTip,hsPctSize};
