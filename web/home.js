'use strict';
/* The home screens, built to the working reference design/mockups/home-v26.html.
   Every screen is drawn on a 680 x 382.5 canvas that is scaled to the panel (x1.88 at 1280 x 720; a phone held upright gets a taller canvas
   with the pieces stacked), so every number below is a canvas pixel, the same as in the mock. The words come from web/printstrings.js
   (help/printscreen.json, shared with the Tab5): titles at most 24 characters, subtitles at most 34, one line, never wrapped or cut with dots.
   The plan functions are pure (state in, words and colors out) so tools/web_check.js can test them without a page. */

const HS={W:680,H:382.5,PW:520,PH:650,RED:'red',AMB:'amber',BLU:'blue',GRN:'green',HOT_C:45}; // the colors are tones (red danger or stop, amber caution or tip, blue do this or info, green good); the theme gives them their values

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
 dots:'<circle cx="5" cy="12" r="1"/><circle cx="12" cy="12" r="1"/><circle cx="19" cy="12" r="1"/>',
 refresh:'<path d="M20 11a8.1 8.1 0 0 0-15.5-2m-.5-4v4h4"/><path d="M4 13a8.1 8.1 0 0 0 15.5 2m.5 4v-4h-4"/>',
 info:'<circle cx="12" cy="12" r="9"/><path d="M12 9h.01"/><path d="M11 12h1v4h1"/>',
 adjust:'<circle cx="6" cy="10" r="2"/><path d="M6 4v4"/><path d="M6 12v8"/><circle cx="12" cy="16" r="2"/><path d="M12 4v10"/><path d="M12 18v2"/><circle cx="18" cy="7" r="2"/><path d="M18 4v1"/><path d="M18 9v11"/>',
 x:'<path d="M18 6l-12 12"/><path d="M6 6l12 12"/>',
 skip:'<path d="M4 5v14l12-7z"/><path d="M20 5v14"/>',
 spool:'<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="3"/>',
 bed:'<path d="M3 19h18"/><path d="M6 15c1.5-2-1.5-3 0-5"/><path d="M12 15c1.5-2-1.5-3 0-5"/><path d="M18 15c1.5-2-1.5-3 0-5"/>',
 fan:'<circle cx="12" cy="12" r="2"/><path d="M12 10c0-4 1-7 4-7 2 0 3 2 2 4s-3 3-6 3z"/><path d="M14 12c4 0 7 1 7 4 0 2-2 3-4 2s-3-3-3-6z"/><path d="M12 14c0 4-1 7-4 7-2 0-3-2-2-4s3-3 6-3z"/><path d="M10 12c-4 0-7-1-7-4 0-2 2-3 4-2s3 3 3 6z"/>',
 wave:'<path d="M3 8c3-3 6 3 9 0s6 3 9 0"/><path d="M3 15c3-3 6 3 9 0s6 3 9 0"/>',
 printer:'<rect x="2.5" y="2.5" width="19" height="19" rx="4.5"/><path d="M6.5 8h11" stroke-width="1.6"/><g class="nzs"><rect x="9.5" y="8" width="5" height="3.6" rx="1" fill="currentColor"/><path d="M11.2 11.6v2.6h1.6v-2.6" stroke-width="1.6"/></g><path d="M7 18.2h10" stroke-width="1.8"/>',
 wind:'<path d="M3 8h10a2.5 2.5 0 1 0-2.5-2.5"/><path d="M3 12h15a2.5 2.5 0 1 1-2.5 2.5"/><path d="M3 16h7a2 2 0 1 1-2 2"/>',
 sqin:'<rect x="4" y="4" width="16" height="16" rx="2"/><rect x="8.5" y="8.5" width="7" height="7" rx="1" fill="currentColor"/>',
 'chev-l':'<path d="M15 6l-6 6l6 6"/>',
 'chev-r':'<path d="M9 6l6 6l-6 6"/>'
};
// glyphs the owner's target page draws as type characters: the same characters here, so shape and weight match
const HG={sqin:'\u25A3',door:'\u25AF','hand-stop':'\u2667',pause:'\u2161',square:'\u25FB',dots:'\u2022\u2022\u2022',bulb:'\u263C',gear:'\u2699',eye:'\u25C9'};
const hi=(n,cls='')=>HG[n]?`<span class="hi hg ${cls}" aria-hidden="true">${HG[n]}</span>`:`<svg class="hi ${cls}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${HI[n]||''}</svg>`;

/* ---------- small pure helpers ---------- */
// a dynamic string cut at a word boundary to at most n characters (never an ellipsis); the full text lives in the detail sheet
const hsClamp=(s,n)=>{s=String(s||'');if(s.length<=n)return s;const c=s.slice(0,n+1),i=c.lastIndexOf(' ');return (i>n/2?c.slice(0,i):s.slice(0,n)).replace(/[ ,.;:]+$/,'')};
const hsF=(t,v)=>String(t).replace(/\{(\w+)\}/g,(m,k)=>v&&v[k]!=null?v[k]:m);
const hsFmt=m=>{m=Math.max(0,Math.round(m));const h=Math.floor(m/60),mm=m%60;return h?`${h} h ${mm} m`:`${mm} min`};
const hsAgoMin=m=>m<1?'just now':m<60?m+' min ago':Math.round(m/60)+' h ago';
// the percentage's size by its digits (canvas px; the table's metricSize rows): one digit 98, two 88.5, three 77
const hsPctSize=n=>{const d=String(n).length;return d<=1?98:d===2?88.5:77};
// the door tip comes only from the REPORTED filament: PLA and PETG like cool air, ABS and ASA warm; anything else (or nothing reported) gets none
const HS_WARM=/^(ABS|ASA|PC|PA|PET-?CF|PA-?CF|PAHT|PPS)$/i,HS_FUME=/^(ABS|ASA|PC|PA)$/i,HS_COOL=/^(PLA|PETG)$/i;
const hsDoorTip=type=>HS_COOL.test(type||'')?'tipCool':HS_WARM.test(type||'')?'tipWarm':'';
/* The door and air tips, kept steady (same rules as paddy_tipmem_update on the Tab5): from the job's filament list, else the filament in use; every type
 * seen during the job counts, so a multi-color job passing through "no active tray" or through ABS keeps one tip; a mix gets the enclosure rule for the
 * whole print; a tip that is showing stays 60 s and never goes away because the filament in use is momentarily unknown; ABS, ASA, PC or PA add the
 * ventilation tip. m is the memory (an object kept by the caller); returns it. */
function hsTipMem(m,job,types,active,nowS){
 if(m.job!==job){for(const k of Object.keys(m))delete m[k];m.job=job;m.kind=0;m.mat='';m.at=0;m.vent=false;m.vmat='';m.sw=m.sc=m.sv='';}
 for(const ty of (types||[]).concat(active?[active]:[])){if(!ty)continue;
  if(HS_WARM.test(ty)){if(!m.sw)m.sw=ty}else if(HS_COOL.test(ty)){if(!m.sc)m.sc=ty}
  if(HS_FUME.test(ty)&&!m.sv)m.sv=ty}
 if(m.sv){m.vent=true;m.vmat=m.sv}
 const kind=m.sw?2:m.sc?1:0,mat=kind===2?m.sw:kind===1?m.sc:'';
 if(!kind)return m;
 if(!m.kind){m.kind=kind;m.mat=mat;m.at=nowS}
 else if((kind!==m.kind||mat!==m.mat)&&nowS-m.at>=60){m.kind=kind;m.mat=mat;m.at=nowS}
 return m}

/* The tone each state wears (help/style-table.json "states"; tools/genstyle.py writes this block). Warning and error also fill the top card. */
// tones-by-state begin (generated by tools/genstyle.py from help/style-table.json states; do not edit)
const HS_TONE={"printing":"blue","paused":"amber","warming":"amber","ready":"gray","doneHot":"green","doneCool":"green","failed":"red","warning":"amber","error":"red"};
// tones-by-state end
const HS_TH=Object.fromEntries(Object.entries(HS_TONE).map(([k,t])=>[k,{tone:t,card:k==='warning'||k==='error'}]));
const HS_BTN={printing:'p',paused:'p',warming:'w',ready:'i',doneHot:'d',doneCool:'d',failed:'d',warning:'a',error:'e'};

/* The plan of the main page. in x: {mode, units, pct, remMin, readyBy, bed:[now,target], nozzle:[now,target], warm:{name,now,tgt}|null, stage (the printer's step in words, '' when none),
   ai, safe (psAi, psSafe results), type (the REPORTED filament), tipsOn, door, notices, filamentErr, endedMin (minutes since the print ended, -1 unknown),
   tookMin (-1 unknown), layers, coolMin (-1 unknown), conn}
   out: {key, th, status, icon, big, bigSize, sub, pc:{kind:'pct'|'deg', n, lab}, bar, slots:[s1,s2], btn, top} */
/* The one rule for anything that tells a person to reach into the printer (clear the plate, remove the part, is the plate clear): safe only when online, both
   temperatures are reported (0 means missing) and the bed and the nozzle are both under 45. Mirrors paddy_safe_touch in the Tab5 core. */
function hsBand(prev,bed,noz,online){ // 0 cool (under 40), 1 warm (40 to 45), 2 hot (over 45); the worse of the two decides, a missing reading is hot; 1 degree of hysteresis at each edge. Mirrors paddy_touch_band.
 if(online===false||!(bed>0)||!(noz>0))return 2;
 const w=Math.max(bed,noz);
 if(prev===0)return w>=40?(w>45?2:1):0;
 if(prev===1)return w>45?2:w<39?0:1;
 return w<=44?(w<39?0:1):2}
function hsSafeTouch(bed,noz,online){return hsBand(0,bed,noz,online)===0}
function hsPlan(x){
 const P=psL().panel,T=psL().status,H=psL().home,S_=psL().saver;
 const deg=v=>x.units==='F'?Math.round(v*9/5+32)+'°F':Math.round(v)+'°C';
 const live=['printing','paused','heating'].includes(x.mode),paused=x.mode==='paused',done=x.mode==='done',failed=x.mode==='failed';
 const hotMax=Math.max(x.bed[0],x.nozzle[0]),band=x.band!==undefined?x.band:hsBand(0,x.bed[0],x.nozzle[0],x.mode!=='offline'),hot=band===2,warmT=band===1,nozHot=x.nozzle[0]>x.bed[0];
 const top=live?psTop(x.ai,x.safe):null;
 let key;
 if(top)key=top.k==='er'?'error':'warning';
 else if(x.mode==='heating'||(!live&&x.warm))key='warming';
 else if(paused)key='paused';
 else if(x.mode==='printing')key='printing';
 else if(done)key=hot||warmT?'doneHot':'doneCool';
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
  o.status=T.warming;o.icon='flame';o.tight=!!lead;o.big=lead||(x.mode==='heating'?H.startingSoon:H.preheating);o.sub=x.stage||readyBy||(x.mode==='heating'?'':H.preheatSub);
  o.pc={kind:'deg',n:deg(w.now),lab:hsF(H.heaterLab,{name:String(w.name).toLowerCase(),temp:deg(w.tgt)})};
  o.bar={w:w.tgt>0?Math.max(0,Math.min(100,Math.round(w.now*100/w.tgt))):0};
 }else if(key==='printing'||key==='paused'){
  o.status=paused?T.paused:T.printing;o.icon=paused?'pause':'printer'; /* printing: the printer with its sliding nozzle (still when Animations is off) */o.big=lead||H.almostDone;o.tight=!!lead;o.sub=x.stage||readyBy; /* the printer's own step (Cleaning the nozzle) takes the line while it names one */
  o.pc={kind:'pct',n:x.pct};o.bar={w:x.pct};
 }else if(key==='ready'){
  o.status=T.ready;o.icon='dot';
  const fin24=x.endedMin>=0&&x.endedMin<1440?hsF(S_.finished,{ago:ended}):''; /* a print finished within a day says so; otherwise the page is ready for the next one */
  if(hot||warmT){o.big=fin24||H.readyNext;o.bigSize=fin24?38:34;o.sub=H.plateCooling;o.pc={kind:'deg',n:deg(hotMax),lab:nozHot?H.nozzleLab:H.plateLab,hot:hot,warm:warmT}}
  else{o.big=fin24||H.readyNext;o.bigSize=fin24?40:34;o.sub=H.readySub;o.pc={kind:'deg',n:deg(x.bed[0]),lab:H.plateLab}}
 }else if(key==='failed'){
  o.status=T.failed;o.icon='octagon';o.big=H.failedBig;o.sub=hsF(H.failedSub,{pct:x.pct});o.pc={kind:'pct',n:x.pct};o.bar={w:x.pct};
 }else{ // done
  o.status=T.done;o.icon='check';o.big=ended||'just now';
  o.sub=x.tookMin>0?hsF(H.tookFor,{dur:hsFmt(x.tookMin)}):x.layers>0?hsF(H.layersDone,{n:x.layers}):H.printDone;
  o.pc={kind:'pct',n:100};o.bar={w:100};
 }
 // ---- the two instruction slots ----
 const slot=(i,c,t,s,beat,chips)=>({i,c,t,s,beat:!!beat,chips:chips||[]});
 // the live fan the door tip is about: the aux fan for PLA and PETG, the chamber fan for ABS and ASA; none when the printer has not reported it
 const fanChip=()=>{const t=hsDoorTip(x.type),aux=t==='tipCool';const v=aux?x.fanAux:t==='tipWarm'?x.fanCh:undefined;return typeof v==='number'?[{k:'fan',ic:'fan',lab:aux?H.chipAuxFan:H.chipChamberFan,v:Math.round(v)+'%'}]:[]};
 const heat=[{k:'heat',ic:'flame',lab:H.chipNozzle,v:deg(x.nozzle[0])},{k:'heat',ic:'bed',lab:H.chipBed,v:deg(x.bed[0])}];
 const fromP=(k,v)=>({t:psf(P[k].t,v),s:psf(P[k].s,v)});
 const hotName=nozHot?'Nozzle':'Bed';
 if(live){
  // slot 1: the one thing to do now (or the problem); slot 2: the safety line while anything is above 45
  let s1=null;
  if(x.safe&&x.safe.k==='er'){const p=fromP('lookError');s1=slot('triangle',HS.RED,p.t,x.safe.code?'The printer reported this':p.s)}
  else if(x.ai&&x.ai.k==='failing'){s1=slot('square',HS.RED,P.error.t,psf(x.ai.prob.errorTitle||P.error.s,{What:psCap(x.ai.prob.name)}))}
  else if(x.safe){const p=fromP('issueWarn');s1=slot('triangle',HS.AMB,p.t,p.s)}
  else if(x.ai&&x.ai.k==='possible'){s1=slot('pause',HS.AMB,P.warn.t,psf(P.warn.s,{what:x.ai.prob.name}))}
  else if(paused&&x.filamentErr){const p=fromP('printerError');s1=slot('triangle',HS.AMB,p.t,p.s)}
  else if(x.door){const p=fromP('doorOpen');s1=slot('door',HS.AMB,p.t,p.s,false,fanChip())}
  else if(x.notices>0){const p=fromP(x.notices>1?'noticeN':'notice1',{n:x.notices});s1=slot('triangle',HS.AMB,p.t,p.s)}
  else if(x.mode==='heating'||x.warm){const w=x.warm||{name:'Bed',now:x.bed[0],tgt:x.bed[1]};const p=fromP('warming',{name:w.name,temp:deg(w.now)+(w.tgt>0?' of '+deg(w.tgt):'')});s1=slot('clock',HS.BLU,x.stage||p.t,p.s)} /* the printer's own step in plain words (Leveling the bed) when it says one */
  else if(x.tipsOn&&hsDoorTip(x.type)){const k=hsDoorTip(x.type),p=fromP(k,{material:x.type});s1=slot('door',HS.AMB,p.t,p.s,false,fanChip())}
  o.slots[0]=s1;
  if(hot||x.mode==='printing'||x.mode==='paused'){const p=fromP('safety');o.slots[1]=slot('hand-stop',HS.RED,p.t,p.s,true,heat)}
 }else if(hot){
  // nothing is printing but it is hot: the warning leads and no removal prompt is shown
  const p=fromP('safety');o.slots[0]=slot('hand-stop',HS.RED,p.t,p.s,true,heat); // the warning's own subtitle; the second row never repeats it
  if(done){const w=x.coolMin>0?fromP('coolWait',{min:x.coolMin}):fromP('coolWaitTemp',{name:hotName,temp:deg(hotMax)});o.slots[1]=slot('clock',HS.BLU,w.t,w.s)}
  else if(failed){const w=fromP('failedCheck');o.slots[1]=slot('triangle',HS.AMB,w.t,w.s)}
  else{const w=x.endedMin>=0?(x.coolMin>0?fromP('coolWait',{min:x.coolMin}):fromP('coolWaitTemp',{name:hotName,temp:deg(hotMax)})):fromP('pickPrint');o.slots[1]=slot(x.endedMin>=0?'clock':'books',HS.BLU,w.t,w.s)} /* hot: wait, never clear the plate */
 }else if(warmT){
  // warm (40 to 45): only the wait line, amber; no warning and no reach-in line
  const w=fromP('coolWaitTemp',{name:hotName,temp:deg(hotMax)});o.slots[0]=slot('clock',HS.AMB,w.t,w.s);
  if(!done&&!failed){const b=fromP('pickPrint');o.slots[1]=slot('books',HS.BLU,b.t,b.s)}
 }else if(done){
  const a=fromP('removePart',{deg:deg(x.bed[0])}),b=fromP('clearPlate');
  o.slots=[slot('hand-grab',HS.GRN,a.t,a.s),slot('eraser',HS.BLU,b.t,b.s)];
 }else if(failed){
  const a=fromP('failedCheck'),b=fromP('safeTouch');o.slots=[slot('triangle',HS.AMB,a.t,a.s),slot('check',HS.GRN,b.t,b.s)];
 }else{
  const a=fromP('pickPrint'),b=fromP('safeTouch');o.slots=[slot('books',HS.BLU,a.t,a.s),slot('check',HS.GRN,b.t,b.s)];
 }
 // ---- the 2 by 2 grid (design/mockups/instructions-2x2.html): four text cells, fixed, never reflowing, never empty, never a chip ----
 // top left: the main action (an alert replaces it); top right: an AI Watch notice, else the second tip, else the printer's own step, else the filament in use;
 // bottom left: the safety line (hot, with the live temperature) or the next useful line; bottom right: the AI Watch line, else the filament, else the layer.
 let A=o.slots[0],C=o.slots[1];
 if(hot&&!live){A=o.slots[1];C=o.slots[0]} // hot: the wait line is the action, the warning sits below it
 const hasAlert=live&&(key==='warning'||key==='error');
 if(C&&C.t===P.safety.t)C=Object.assign({},C,{s:psf(P.safetyTemp.s,{name:hotName,deg:deg(hotMax)})}); // the warning names the live temperature: "Nozzle is 270°C"
 if(A&&A.t===P.safety.t)A=Object.assign({},A,{s:psf(P.safetyTemp.s,{name:hotName,deg:deg(hotMax)})});
 const cell=(i,c,p)=>({i,c,t:p.t,s:p.s});
 const fil=x.fil&&x.fil.type?(x.fil.slot?cell('square',HS.BLU,fromP('filSlot',{material:x.fil.type,slot:x.fil.slot})):x.fil.ext?cell('square',HS.BLU,fromP('filExt',{material:x.fil.type})):cell('square',HS.BLU,fromP('filJob',{material:x.fil.type}))):null;
 const aiAgo=x.aiAgo||'';
 const aiW={ago:aiAgo,why:x.aiWhy||''};
 const ai=x.aiOn?(x.ai&&x.ai.k==='down'?cell('octagon','gray',fromP('aiDown')):x.ai&&x.ai.k==='failing'?cell('octagon',HS.RED,fromP('aiFail',aiW)):x.ai&&x.ai.k==='possible'?cell('triangle',HS.AMB,fromP('aiSaw',aiW)):x.aiChecking?cell('eye',HS.GRN,fromP('aiLooking')):cell('check',HS.GRN,fromP('aiFine',aiW))):null;
 const notice=live&&x.aiOn?(x.ai&&x.ai.k==='down'?cell('octagon','gray',fromP('aiDown')):x.aiClass==='camera'?cell('triangle',HS.AMB,fromP('aiCamera')):x.aiClass==='light'?cell('triangle',HS.AMB,fromP('aiLight')):null):null;
 const ventCell=live&&!hasAlert&&x.tipsOn&&x.vent?cell('wind',HS.AMB,fromP('tipVent',{material:x.ventMat||x.type})):null;
 const stepCell=live&&x.stage&&(!A||A.t!==x.stage)?cell('printer',HS.BLU,{t:x.stage,s:P.stepCard.s}):null;
 const layerCell=x.layers>0&&x.layer>0?cell('square',HS.BLU,fromP('layerCard',{n:x.layer,total:x.layers})):null;
 const pool=[notice,ventCell,stepCell,fil].filter(Boolean);
 if(!A)A=pool.shift()||null;
 let B=pool.shift()||null;
 if(!B)B=layerCell||fil||cell('printer',HS.BLU,{t:x.online===false?'Printer is offline':'Printer is online',s:hsClamp(x.name,30)||'Paddy'});
 if(!A)A=B;
 if(!C&&(done||failed))C=fil||(x.stage?cell('printer',HS.BLU,{t:x.stage,s:P.stepCard.s}):cell('clock',HS.BLU,fromP(failed?'finishedFailed':'finishedDone'))); // never a repeat of the status word: the filament that was in use, else the step, else a cooling line
 let D=ai||(fil&&(!B||B.t!==fil.t)&&(!A||A.t!==fil.t)?fil:null)||layerCell||B;
 if(!C)C=D;
 // no two cells say the same thing and none is empty: a repeat is replaced by the next spare (filament, layer, step, cooling line, the printer itself)
 const stepAny=x.stage?cell('printer',HS.BLU,{t:x.stage,s:P.stepCard.s}):null;
 const coolCell=(done||failed)?cell('clock',HS.BLU,fromP(failed?'finishedFailed':'finishedDone')):null;
 const onlineCell=cell('printer',HS.BLU,{t:x.online===false?'Printer is offline':'Printer is online',s:hsClamp(x.name,30)||'Paddy'});
 const spare=[fil,live?layerCell:null,stepAny,coolCell,onlineCell].filter(Boolean);
 const cells=[A,B,C,D];
 for(let i=1;i<4;i++){
  if(cells[i]&&!cells.slice(0,i).some(c=>c&&c.t===cells[i].t))continue;
  const e=spare.find(s=>!cells.some((c,j)=>j!==i&&c&&c.t===s.t));
  if(e)cells[i]=e;
 }
 o.grid=cells;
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

// The far view: the clock screen read from across the room. It answers two questions in one glance: what is the printer doing (a big colored status
// with a dot, and the whole bar in that color) and when will it be done (the finish time is the biggest thing on a running print, then time left and percent).
// Other states (done, failed, cooling, ready) make the status word itself the hero. The block drifts a few pixels each minute against burn-in.
// o: psSaver's answer. ctx: {clock, doneAt:'Done at 10:28 PM' or '', n: the minute number}
const HS_FAR={X:24,Y:14}; // how far the far view drifts, in canvas pixels (the padding is 34 sideways and the block leaves 20 above and below)
function hsFarHtml(o,ctx){
 const kcol={printing:'#5aa0ff',warming:'#ffb347',paused:'#ffb347',cooling:'#7fc4ee',done:'#5fdc94',failed:'#ff6b6b',ready:'#b4bac4',offline:'#b4bac4'}[o.kind]||'#b4bac4';
 const alert=o.level?' al '+o.level:'';
 const a=2*Math.PI*((ctx.n||0)%12)/12,fx=Math.round(Math.cos(a)*HS_FAR.X),fy=Math.round(Math.sin(a)*HS_FAR.Y); // a slow 12-minute loop: the letters never sit on the same pixels for two minutes running
 const at=(ctx.doneAt||'').replace(/^Done at\s*/,'');
 const run=o.kind==='printing'||o.kind==='paused'||o.kind==='warming';
 const word=o.kind==='warming'?o.status:o.status;
 const head=`<div class="fh"><i class="fd"></i><span class="f1 hfl">${esc(word)}</span><span class="fc">${esc(ctx.clock)}</span></div>`;
 const al=o.alert?`<div class="f4 hfl">${esc(o.alert)}</div>`:'';
 const bar=o.bar>=0?`<div class="fb"><i style="width:${o.bar}%"></i></div>`:'';
 let body;
 if(run&&at){
  const m=Math.max(0,Math.round(o.time)),left=o.time>=0?(m>=60?Math.floor(m/60)+'h '+m%60+'m':m+'m')+' left':'';
  body=`<div class="f2 hfl">${o.bar>=0?`<b class="fp">${o.bar}%</b>`:''}${o.bar>=0&&left?' – ':''}${esc(left)}</div><div class="f3 hfl">${o.kind==='warming'?'Ready by':'Done at'} ${esc(at)}</div>`;
 }else if(run){
  body=`<div class="fx hfl">${o.bar>=0?o.bar+'%':''}</div>`;
 }else{
  body=`${o.line1?`<div class="f2 hfl">${esc(o.line1)}</div>`:''}${o.line2?`<div class="f3 hfl">${esc(o.line2)}</div>`:''}`;
 }
 return `<div class="far${alert}${run?' run':' still'}" style="--kc:${kcol};--fx:${fx}px;--fy:${fy}px;--n:${Math.max(6,String(word).length)}">${head}${body}${al}${bar}</div>`;
}

/* ---------- drawing the home ---------- */
// h: {name, wifi:'ok'|'st'|'bad', pg, ai:{k,ic,label,go}|null, spools:[{c,act,dim}], light}
function hsHeader(h){
 const dots=[0,1,2,3].map(k=>`<button class="pgd${k===h.pg?' on':''}" data-act="page" data-v="${k}" aria-label="Page ${k+1} of 4"${k===h.pg?' aria-current="true"':''}><i></i></button>`).join('');
 const ai=h.ai?`<button class="ib aic ${h.ai.k}" ${h.ai.go} aria-label="${esc(h.ai.label)}">${hi(h.ai.ic)}</button>`:'';
 const sp=h.spools&&h.spools.length?`<button class="spl" data-act="go" data-v="filaments" aria-label="Filaments">${h.spools.map(s=>`<i class="hsd${s.act?' act':''}${s.dim?' dim':''}" style="background:${s.c}"></i>`).join('')}</button>`:'';
 return `<div class="hd"><div class="hhl"><span class="hwf ${h.wifi}" aria-label="${h.wifi==='bad'?'Offline':h.wifi==='st'?'Not updated for a while':'Connected'}">${hi('wifi')}</span><span class="hpname hfl">${esc(h.name)}</span></div><nav class="pg" aria-label="Pages">${dots}</nav><div class="hhr">${ai}${sp}<button class="ib hlamp${h.light?' on':''}" data-act="light" aria-label="Chamber light, ${h.light?'on':'off'}" aria-pressed="${h.light?'true':'false'}">${hi('bulb')}</button><button class="ib" data-act="go" data-v="settings" aria-label="Menu">${hi('gear')}</button></div></div>`;
}
// b: {btn, paused, skip (a part can be skipped), more (the More sheet is open)}. The row is flex: Pause 1.05 : Hold to stop 1 : More (at least 20 %).
const hsBtn=(cls,ic,label,attr)=>`<button class="hbt ${cls}" ${attr}>${ic?hi(ic):''}${label}</button>`;
function hsButtons(b){
 const pause=tone=>b.paused?hsBtn('p f1',tone?'play':'','Resume','data-act="resume"'):hsBtn(tone+' f1',tone?'pause':'pause','Pause','data-act="ask" data-v="pause"');
 const hold=`<button class="hbt r hold f1" data-hold>${hi('square')}Hold to stop<i></i><s class="hring"></s></button>`;
 const more=hsBtn('mo','dots','More','data-act="more" aria-haspopup="true" aria-expanded="'+(b.more?'true':'false')+'"');
 let row;
 switch(b.btn){
  case 'p':row=pause('p')+hold+more;break;
  case 'a':row=pause('a')+hold+more;break;
  case 'e':row=pause('')+hold+more;break;
  case 'w':row=hsBtn('f1','x','Cancel','data-act="stopask"')+hsBtn('f1','info','Details','data-act="go" data-v="details"');break;
  case 'i':row=hsBtn('p f1','books','Library','data-act="go" data-v="library"')+hsBtn('f1','spool','Filaments','data-act="go" data-v="filaments"')+hsBtn('mo','adjust','Controls','data-act="go" data-v="controls"');break;
  default:row=hsBtn('p f1','refresh','Print again','data-act="go" data-v="library"')+hsBtn('f1','books','Library','data-act="donelib"');
 }
 return `<div class="hacts">${row}</div>`;
}
// the More sheet over the page: the things the three buttons leave out
function hsMore(b){
 if(!b.more||!['p','a','e'].includes(b.btn))return '';
 const item=(ic,tone,label,attr,off)=>`<button class="hmi${off?' off':''}" ${attr}${off?' disabled aria-label="'+label+', not available"':''}><i class="hic tn-${tone}">${hi(ic)}</i>${label}</button>`;
 return `<button class="hmask" data-act="more" aria-label="Close"></button><div class="hmore" role="menu">${item('skip','amber','Skip part','data-act="go" data-v="objects"',!b.skip)}${item('info','blue','Details','data-act="go" data-v="details"')}${item('adjust','blue','Controls','data-act="go" data-v="controls"')}${item('spool','green','Filaments','data-act="go" data-v="filaments"')}</div>`;
}
// a live chip: a tiny spaced-caps label over a bold value; the heat chips are red, the fan chip is blue and opens the Controls (speed and fans)
const hsChip=c=>c.k==='warm'||c.k==='cool'?`<span class="chp ${c.k==='warm'?'warm':'fan'} st"><i class="ci">${hi(c.ic)}</i><span class="cc"><small>${esc(c.lab)}</small><b class="hfl">${esc(c.v)}</b></span></span>`:c.k==='fan'?`<button class="chp fan" data-act="go" data-v="controls" aria-label="${esc(c.lab)} ${esc(c.v)}, change the speed and fans"><i class="ci">${hi(c.ic)}</i><span class="cc"><small>${esc(c.lab)}</small><b class="hfl">${esc(c.v)}</b></span></button>`:`<span class="chp heat"><i class="ci">${hi(c.ic)}</i><span class="cc"><small>${esc(c.lab)}</small><b class="hfl">${esc(c.v)}</b></span></span>`;
const hsCell=(s,n)=>!s?'':s.temps?`<div class="hrow g${n} gt">${s.chips.map(hsChip).join('')}</div>`:`<div class="hrow g${n}"${s.go?` data-act="go" data-v="${s.go}"`:''}><i class="hic tn-${s.c}">${hi(s.i,s.beat?'hp':'')}</i><div class="rcopy"><b class="hfl">${esc(s.t)}</b><span class="hfl">${esc(s.s)}</span></div></div>`;
const hsRow=(s,top)=>s?`<div class="hrow r${top}"><i class="hic tn-${s.c}">${hi(s.i,s.beat?'hp':'')}</i><div class="rcopy"><b class="hfl">${esc(s.t)}</b><span class="hfl">${esc(s.s)}</span></div>${s.chips&&s.chips.length?`<div class="rextra">${s.chips.map(hsChip).join('')}</div>`:''}</div>`:'';
function hsMain(p,x){
 const pc=p.pc;
 let metric='',sub=p.sub?`<div class="sub hfl">${esc(p.sub)}</div>`:'';
 if(pc&&pc.kind==='pct'){metric=`<div class="pm" style="font-size:${hsPctSize(pc.n)}px"><span>${esc(pc.n)}</span><small>%</small></div>`;if(p.sub)sub=`<div class="pcs hfl">${esc(p.sub)}</div>`}
 else if(pc)metric=`<div class="pm${pc.hot?' hotc':''}" style="font-size:88.5px"><span>${esc(pc.n)}</span><em>${esc(pc.lab)}</em></div>`;
 const left=pc&&pc.kind==='pct'?'':sub;
 const right=pc&&pc.kind==='pct'?sub:'';
 const big=`<div class="hbig hfl${p.bigSize?' txt':''}">${esc(p.big)}</div>`;
 return `<div class="tc"></div><div class="left"><div class="hst"><i class="bdg">${hi(p.icon)}</i><span class="hfl">${esc(p.status)}</span></div><div class="lb">${big}${left}</div></div><div class="pcw">${metric}${right}</div>`
  +`<div class="bar"><i${p.key==='printing'?' class="hshim"':''} style="width:${p.bar.w}%"></i></div>${hsCell(p.grid[0],1)}${hsCell(p.grid[1],2)}${hsCell(p.grid[2],3)}${hsCell(p.grid[3],4)}`;
}

/* Page 2: the printer. d: {nozzle:[lab,cls,deg], bed:[...], light, speed, fan, wifi} */
function hsPrinter(d){
 const chip=(a,k)=>`<button class="chip ${a.cls}" data-act="heat" data-v="${k}" aria-label="${k==='bed'?'Bed':'Nozzle'} ${esc(a.deg)}, ${esc(a.lab)}, change the temperature"><span><i class="ci">${hi(k==='bed'?'bed':'flame')}</i>${k==='bed'?'Bed':'Nozzle'} ${esc(a.deg)}</span><small>${esc(a.lab.toUpperCase())}</small></button>`;
 const draw=`<svg viewBox="0 0 100 100" aria-hidden="true"><defs><radialGradient id="gp" cx="50%" cy="22%" r="85%"><stop offset="0" stop-color="${d.light?'#f1f4fa':'#7a808c'}"/><stop offset=".55" stop-color="${d.light?'#939cac':'#4a505b'}"/><stop offset="1" stop-color="#3b414c"/></radialGradient></defs><rect x="9" y="4" width="82" height="92" rx="7" fill="#33363d" stroke="#5a5e68" stroke-width="2"/><rect x="15" y="20" width="70" height="70" rx="4" fill="url(#gp)"/><rect x="15" y="9" width="70" height="8" rx="2" fill="#242730"/><rect x="22" y="78" width="56" height="6" class="hpb ${d.bed.cls}"/><rect x="44" y="38" width="13" height="11" rx="2" class="hpn ${d.nozzle.cls}"/></svg>`;
 return `<div class="pic pr">${draw}</div>${chip(d.nozzle,'nozzle').replace('class="chip','class="chip c1')}${chip(d.bed,'bed').replace('class="chip','class="chip c2')}<button class="chip c3 hlt${d.light?' on':''}" data-act="light" aria-pressed="${d.light?'true':'false'}" aria-label="Chamber light, ${d.light?'on':'off'}"><span><i class="ci">${hi('bulb')}</i>Light</span><small>${d.light?'ON':'OFF'}</small>${d.light&&d.lightIn>0?`<em class="lin">Light off in ${Math.max(1,Math.ceil(d.lightIn/60))} min</em>`:d.light&&d.lightAuto?'<em class="lin">Auto: AI Watch</em>':''}</button>`
  +`<div class="hcard c4">${d.rows.map(r=>`<div class="dr"><span>${esc(r[0])}</span><b class="hfl">${esc(r[1])}</b></div>`).join('')}</div><div class="fnote hfl">Fans follow the printer's own settings for the material</div>`;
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
 return `<div class="hs s-${p.key} tn-${th.tone}" data-k="${p.key}"><div class="hcv">${hsHeader(h)}${body}${hsButtons(btn)}${hsMore(btn)}</div>${hsChevrons(h.pg)}</div>`;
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
if(typeof module!=='undefined')module.exports={hsPlan,hsSaverPos,HS,hsDoorTip,hsPctSize,hsTipMem};
