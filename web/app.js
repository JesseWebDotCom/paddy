'use strict';
const $=s=>document.querySelector(s);
const P={
 info:'<circle cx="12" cy="12" r="9"/><path d="M12 11v5"/><path d="M12 8h.01"/>',
 wifi:'<path d="M2 9a15 15 0 0 1 20 0M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0"/><circle cx="12" cy="19.5" r="1" fill="currentColor"/>',
 more:'<circle cx="5" cy="12" r="1.8"/><circle cx="12" cy="12" r="1.8"/><circle cx="19" cy="12" r="1.8"/>',
 gear:'<circle cx="12" cy="12" r="3"/><path d="M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M19.1 4.9L17 7M7 17l-2.1 2.1"/>',
 bulb:'<path d="M9 18h6M10 21h4M12 3a6 6 0 0 0-4 10.5c.8.8 1 1.5 1 2.5h6c0-1 .2-1.7 1-2.5A6 6 0 0 0 12 3z"/>',
 pause:'<path d="M7 4h3.5v16H7zM13.5 4H17v16h-3.5z" fill="currentColor"/>', play:'<path d="M7 4l13 8-13 8z" fill="currentColor"/>',
 stop:'<rect x="5" y="5" width="14" height="14" rx="2.5" fill="currentColor"/>',
 left:'<path d="M15 5l-7 7 7 7"/>', right:'<path d="M9 5l7 7-7 7"/>', check:'<path d="M5 12l5 5 9-10"/>',
 plus:'<path d="M12 5v14M5 12h14"/>', minus:'<path d="M5 12h14"/>', x:'<path d="M6 6l12 12M18 6L6 18"/>',
 camera:'<rect x="3" y="6" width="13" height="12" rx="2.5"/><path d="M16 10l5-3v10l-5-3"/>',
 clock:'<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>', layers:'<path d="M12 3l9 5-9 5-9-5z"/><path d="M3 12l9 5 9-5M3 16l9 5 9-5"/>',
 spool:'<ellipse cx="12" cy="6" rx="8" ry="3"/><path d="M4 6v12c0 1.7 3.6 3 8 3s8-1.3 8-3V6"/><path d="M4 12c0 1.7 3.6 3 8 3s8-1.3 8-3"/>',
 nozzle:'<path d="M5 4h14v7l-5 4v3h-4v-3l-5-4z"/>', heat:'<path d="M4 18h16M8 14c-1.5-2 1.5-3 0-5M12 14c-1.5-2 1.5-3 0-5M16 14c-1.5-2 1.5-3 0-5"/>',
 chamber:'<rect x="4" y="4" width="16" height="16" rx="3"/><path d="M8 15c-1-1.6 1-2.4 0-4M12 15c-1-1.6 1-2.4 0-4M16 15c-1-1.6 1-2.4 0-4"/>',
 fan:'<circle cx="12" cy="12" r="2"/><path d="M12 10c0-4 1-7 4-7 2 0 3 2 2 4s-3 3-6 3zM14 12c4 0 7 1 7 4 0 2-2 3-4 2s-3-3-3-6zM12 14c0 4-1 7-4 7-2 0-3-2-2-4s3-3 6-3zM10 12c-4 0-7-1-7-4 0-2 2-3 4-2s3 3 3 6z"/>',
 expand:'<path d="M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5"/>', warn:'<path d="M12 3l10 18H2z"/><path d="M12 10v5M12 18v.5"/>',
 alert:'<circle cx="12" cy="12" r="9"/><path d="M12 7v6M12 16.5v.5"/>', download:'<path d="M12 4v11M7 11l5 5 5-5M5 20h14"/>',
 printer:'<path d="M7 9V3h10v6M6 17H4V9h16v8h-2"/><rect x="7" y="14" width="10" height="7" rx="1"/>',
 sound:'<path d="M4 10v4h4l5 4V6L8 10zM16 9c1.5 1.5 1.5 4.500 0 6M19 6.500c3 3 3 8 0 11"/>',
 net:'<rect x="9" y="3" width="6" height="5" rx="1"/><rect x="3" y="16" width="6" height="5" rx="1"/><rect x="15" y="16" width="6" height="5" rx="1"/><path d="M12 8v4M6 16v-4h12v4"/>',
 pulse:'<path d="M2 12h5l3-7 4 14 3-7h5"/>', file:'<path d="M6 3h8l4 4v14H6z"/><path d="M14 3v4h4"/>', refresh:'<path d="M20 11a8 8 0 1 0-2.3 5.7M20 4v7h-7"/>',
 drop:'<path d="M12 3s6 6.500 6 11a6 6 0 0 1-12 0c0-4.500 6-11 6-11z"/>',
 eye:'<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/><path d="M4 4l16 16"/>'
};
P.wifioff='<path d="M2 9a15 15 0 0 1 20 0M5 12.500a10 10 0 0 1 14 0M8.500 16a5 5 0 0 1 7 0"/><circle cx="12" cy="19.500" r="1" fill="currentColor"/><path d="M3 3l18 18"/>';
P.up='<path d="M5 15l7-7 7 7"/>';P.down='<path d="M5 9l7 7 7-7"/>';P.home='<path d="M4 11l8-7 8 7M6 10v10h12V10"/>';P.wrench='<path d="M14 6a4 4 0 0 0 5 5l-9 9a2 2 0 0 1-3-3l9-9a4 4 0 0 0-2-2z"/>';P.list='<path d="M8 6h12M8 12h12M8 18h12M4 6h.01M4 12h.01M4 18h.01"/>';P.move='<path d="M12 3v18M3 12h18M12 3l-3 3M12 3l3 3M12 21l-3-3M12 21l3-3M3 12l3-3M3 12l3 3M21 12l-3-3M21 12l-3 3"/>';
P.bell='<path d="M6 16V11a6 6 0 0 1 12 0v5l2 2H4zM10 21h4"/>';
P.camera2='<rect x="3" y="7" width="18" height="13" rx="3"/><circle cx="12" cy="13.5" r="3.5"/><path d="M8 7l1.5-3h5L16 7"/>';P.eye='<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>';P.eyeoff='<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/><path d="M4 4l16 16"/>';P.eyewarn='<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><path d="M12 8.5v4"/><path d="M12 15.5v.1"/>';P.sparkle='<path d="M12 3l2 6 6 2-6 2-2 6-2-6-6-2 6-2z"/>';
P.upload='<path d="M12 16V4M7 9l5-5 5 5M5 20h14"/>';P.film='<rect x="3" y="5" width="18" height="14" rx="2"/><path d="M10 9l5 3-5 3z"/>';P.coin='<circle cx="12" cy="12" r="9"/><path d="M14.5 9.5c-.5-1-1.500-1.500-2.500-1.500-1.500 0-2.500.8-2.500 2s1 1.600 2.500 2 2.500.8 2.500 2-1 2-2.500 2c-1.100 0-2-.5-2.500-1.500M12 6v2M12 16v2"/>';P.skip='<path d="M5 5l14 14M19 5L5 19"/>';P.print='<path d="M7 9V3h10v6M6 17H4V9h16v8h-2"/><rect x="7" y="14" width="10" height="7" rx="1"/>';P.clock2='<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>';
P.dir='<path d="M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/>';P.home='<path d="M4 11l8-7 8 7v9h-5v-6H9v6H4z"/>';
P.help='<circle cx="12" cy="12" r="9"/><path d="M9.500 9.500a2.500 2.500 0 1 1 3.500 2.300c-.7.4-1 1-1 1.700M12 17v.5"/>';P.lock='<rect x="5" y="11" width="14" height="9" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/>';
// safeColor begin
// A filament color comes from the printer and goes into style values: only #rrggbb is kept.
const safeColor=c=>/^#[0-9a-f]{6}$/i.test(c||'')?c:'#555';
// safeColor end
const esc=t=>String(t).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const ago=iso=>{const m=Math.round((Date.now()-new Date(iso))/60000);return m<1?'just now':m<60?m+' min ago':m<1440?Math.round(m/60)+' h ago':Math.round(m/1440)+' days ago'};
const logo=(sz=64)=>`<svg class="logo" width="${sz}" height="${sz}" viewBox="0 0 64 64" fill="none"><circle cx="32" cy="32" r="22" stroke="var(--card2)" stroke-width="7"/><circle cx="32" cy="32" r="22" stroke="var(--acc)" stroke-width="7" stroke-linecap="round" stroke-dasharray="99.5 138.2" transform="rotate(-90 32 32)"/><circle cx="32" cy="32" r="5.4" fill="var(--text)"/></svg>`;
const mascot=(h=120,cls='')=>`<img class="mascot ${cls}" src="icons/mascot.png" height="${h}" alt="" draggable="false">`;
// A mascot pose (brand/poses, built by tools/mkmascot.py): webp with a png fallback, 1x and 2x. The server serves the same set to the Tab5.
const pose=(n,h=150,cls='')=>`<picture class="pose ${cls}"><source type="image/webp" srcset="img/poses/${n}.webp 1x,img/poses/${n}@2x.webp 2x"><img src="img/poses/${n}.png" srcset="img/poses/${n}@2x.png 2x" height="${h}" alt="" draggable="false"></picture>`;
const empty=(t,p='empty-library')=>`<div class="empty">${pose(p,170,'mascot')}<div class="lbl">${t}</div></div>`;
const brand=()=>`<div class="brand">${mascot(96)}<div><b>Paddy</b><span>for Bambu Lab printers</span></div></div>`;
const ic=(n,s=40)=>`<svg class="ic" width="${s}" height="${s}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">${P[n]||''}</svg>`;
// The chamber light as a bulb: filled with a warm glow when on, an outline when off. The label is for screen readers.
const lampBtn=()=>`<button class="ibtn lamp ${S.light?'on':'off'}" data-act="light" aria-label="Chamber light, ${S.light?'on':'off'}" aria-pressed="${S.light?'true':'false'}"><svg class="ic" width="52" height="52" viewBox="0 0 24 24" stroke-linecap="round" stroke-linejoin="round">${S.light?'<path d="M12 2v1.5M4.2 5.2l1 1M19.8 5.2l-1 1M2.5 12h1.5M20 12h1.5" stroke="#ffd23f" stroke-width="1.8" fill="none"/><path d="M9 18h6M10 21h4M12 4.5a6 6 0 0 0-4 10.5c.8.8 1 1.5 1 2.5h6c0-1 .2-1.7 1-2.5A6 6 0 0 0 12 4.5z" fill="#ffd23f" stroke="#ffb300" stroke-width="1.6"/>':'<path d="M9 18h6M10 21h4M12 4.5a6 6 0 0 0-4 10.5c.8.8 1 1.5 1 2.5h6c0-1 .2-1.7 1-2.5A6 6 0 0 0 12 4.5z" fill="none" stroke="currentColor" stroke-width="1.8"/>'}</svg></button>`;
// Temperature icons: nozzle, bed and chamber with the number beside them. The tint says cold, heating or at target; the words are for screen readers.
const tst=a=>a[1]>0?(a[0]>=a[1]-3?'at':'heat'):(a[0]>45?'hot':'cold');
const tAr=a=>{const t=tst(a);return t==='heat'?`<span class="tar t-heat">${ic('up',34)}</span>`:t==='hot'?`<span class="tar t-hot">${ic('down',34)}</span>`:''};
const tIc=(i,sz,a)=>`<span class="tic t-${tst(a)}">${ic(i,sz)}</span>`;
const sr=t=>`<span class="sr">${t}</span>`;
const chA=()=>[S.chamber,S.chT||0];
function org(w='100%'){return `<svg width="${w}" height="${w==='100%'?'100%':w}" viewBox="0 0 200 160" preserveAspectRatio="xMidYMid meet"><rect width="200" height="160" fill="#1a1c1f"/><polygon points="34,86 100,120 100,146 34,112" fill="#8b8e94"/><polygon points="100,120 166,86 166,112 100,146" fill="#6c6f75"/><polygon points="34,86 100,120 166,86 100,52" fill="#aeb1b7"/><polygon points="52,86 100,110 148,86 100,62" fill="#5a5d63"/><polygon points="34,86 34,60 100,26 166,60 166,86 100,52" fill="#9a9da3"/><polygon points="34,60 100,94 100,120 34,86" fill="#8b8e94" opacity="0"/><polygon points="52,62 100,38 148,62 100,86" fill="#55585e"/><line x1="76" y1="74" x2="124" y2="98" stroke="#aeb1b7" stroke-width="6"/><line x1="100" y1="62" x2="100" y2="110" stroke="#aeb1b7" stroke-width="6"/></svg>`}
// A spool from the front: flange, wound filament in its real color, hub, hole. Empty is just the outline.
function spoolSvg(c,empty){return `<svg width="150" height="150" viewBox="0 0 150 150" style="display:block;margin:0 auto"><circle cx="75" cy="75" r="75" fill="#2a2c31"/>${empty?'<circle cx="75" cy="75" r="61" fill="none" stroke="var(--line)" stroke-width="4"/>':`<circle cx="75" cy="75" r="61" fill="${c}"/><circle cx="75" cy="75" r="43" fill="#000" fill-opacity=".25"/>`}<circle cx="75" cy="75" r="25" fill="#15171a"/><circle cx="75" cy="75" r="12" fill="var(--card)"/></svg>`}
function printerArt(){return `<svg width="280" height="280" viewBox="0 0 300 300"><rect x="30" y="40" width="240" height="230" rx="18" fill="var(--card2)" stroke="var(--line)" stroke-width="4"/><rect x="50" y="62" width="200" height="170" rx="10" fill="#15171a"/><rect x="62" y="68" width="176" height="6" rx="3" fill="${S.light?'#cfe6ff':'#3b3e44'}"/><rect x="84" y="86" width="132" height="10" rx="3" fill="#43474e"/><rect x="132" y="96" width="36" height="26" rx="5" fill="#575b63"/><path d="M62 218h176l10 14H52z" fill="#8b9097"/><rect x="88" y="14" width="124" height="30" rx="8" fill="var(--card)" stroke="var(--line)" stroke-width="3"/>${AMS.map((a,i)=>`<circle cx="${112+i*28}" cy="29" r="8" fill="${a.c}" stroke="#7777" stroke-width="1.500"/>`).join('')}</svg>`}
let shownPct=null;
// printName begin
function printName(raw,title){
 let b=String(raw||'');
 for(;;){const t=b.replace(/\.(gcode|3mf)$/i,'');if(t===b)break;b=t}
 let w=b.replace(/[_-]/g,' ').replace(/\s+/g,' ').trim();
 const pl=w.replace(/(^|\s)plate \d+$/i,'').trim();if(pl)w=pl;
 {const nw=w.toLowerCase().replace(/[^a-z0-9\u0080-\uffff]+/g,' ').trim().split(' ');
  for(const [pat,nm] of JOBNAMES){const pre=pat.endsWith('*'),pw=pat.replace(/\*$/,'').split(' ');
   for(let i=0;i+pw.length<=nw.length;i++){let ok=true;for(let k=0;k<pw.length&&ok;k++)ok=(k===pw.length-1&&pre)?nw[i+k].startsWith(pw[k]):nw[i+k]===pw[k];if(ok)return nm}}}
 if(title)return title;
 if(!w)return 'Print';
 if(w===w.toLowerCase())w=w[0].toUpperCase()+w.slice(1);
 return w;
}
// printName end
const jn=()=>printName(S.job,typeof PI!=='undefined'&&PI&&PI.job===S.job?PI.title:'');
const NOPIC=new Map(); // files whose plate picture did not load, with when: not asked again for a while (no flashing), then asked again (the file may only have been slow to read from the printer)
const picKey=()=>[S.job,S.plate||1].join('|');
const plateFail=()=>{NOPIC.set(picKey(),Date.now());render()};
const noPic=()=>{const t=NOPIC.get(picKey());return t!==undefined&&Date.now()-t<45000};
const plateImg=()=>S.job&&!noPic()?`<img class="rpic" src="/api/library/thumb?name=${encodeURIComponent(S.job)}&plate=${S.plate||1}&fmt=jpg&w=256" alt="" draggable="false">`:'';
// The details page shows the same plate picture as the home card (class rpic, so a failed load is remembered); the cube only when the file has none.
const detPic=()=>S.job&&!noPic()?`<img class="rpic dpicimg" src="/api/library/thumb?name=${encodeURIComponent(S.job)}&plate=${S.plate||1}&fmt=jpg&w=256" alt="" style="width:100%;height:100%;object-fit:cover;display:block">`:org();
// A model that came from MakerWorld links to its page (the address is the author's own, read from the file). Nothing is fetched from the site.
const mwLink=()=>{const pi=pinfo();const u=pi&&pi.job===S.job&&pi.makerworld;return u&&/^https:\/\/makerworld\.com\//.test(u)?`<a class="mwl" href="${esc(u)}" target="_blank" rel="noopener noreferrer">View on MakerWorld</a>`:''};
function jobSub(){const a=AMS.find(x=>x.act&&x.t!=='Empty')||AMS.find(x=>x.t!=='Empty');return [S.plate?'Plate '+S.plate:'',a?a.t:'',S.model||''].filter(Boolean).join(', ')}
function ring(np){const r=118,c=2*Math.PI*r,from=shownPct===null?S.pct:shownPct;const pic=np?'':plateImg();return `<div class="ring m-${S.mode}${pic?' haspic':''}"><svg viewBox="0 0 280 280"><circle cx="140" cy="140" r="${r}" fill="none" stroke="var(--card2)" stroke-width="26"/><circle class="arc" cx="140" cy="140" r="${r}" fill="none" stroke="currentColor" stroke-width="26" stroke-linecap="round" stroke-dasharray="${c}" style="stroke-dashoffset:${c*(1-from/100)}" data-off="${c*(1-S.pct/100)}" transform="rotate(-90 140 140)"/></svg>${pic}<b>${S.pct}%</b></div>`}

/* ---------- live state ---------- */
const store=(k,d)=>{try{return localStorage.getItem('paddy.'+k)??d}catch(e){return d}};
const keep=(k,v)=>{try{localStorage.setItem('paddy.'+k,v)}catch(e){}};
let AMS=[],EXT=null;
const SPEEDS=['Silent','Standard','Sport','Ludicrous'];
let S={screen:'home',stack:[],mode:'idle',conn:'offline',theme:store('theme','dark'),tint:store('tint','0')==='1',anim:store('anim','1')==='1',light:false,
 nozzle:[0,0],bed:[0,0],chamber:0,fan:0,speed:2,pct:0,remain:0,layer:0,total:0,job:'',stage:0,sel:0,heat:Object.assign(heatNew(),{from:[undefined,undefined]}),sheet:null,confirm:null,draft:null,overlays:true,dismissed:false,authed:null,lib:null,libTab:'library',pf:null,fs:null,queue:null,cfg:{pricePerKg:0,kwhPrice:0,watts:100,currency:'$',timelapse:false},tls:null,objs:null,objSel:[],sch:null,qdismiss:false,role:'control',clean:0,cool:[],cooled:false,audit:null,snaps:null,al:null,people:[],askOn:false,errCode:'',alerts:[],sinfo:null,join:null,pend:[],srv:true,problem:'',lastSeen:0,open:false,pin:'',pinErr:'',devs:null,model:'',name:'',caps:{chamber:true},sound:store('sound','alerts'),vol:store('vol','2'),units:'C',uOv:store('units',''),cOv:store('clock24',''),srvUnits:'',srvClock24:undefined,region:null,clock24:false,quiet:(()=>{try{return JSON.parse(store('quiet','')||'null')||{on:false,from:22,to:7}}catch(e){return{on:false,from:22,to:7}}})(),idleMin:+store('idle','5'),saver:false,lastTouch:Date.now(),hist:null,jog:10,prev:null,hasState:false,sstage:'full',off:false,hop:0,hopAt:0,sx:0,sy:0,offMin:offClamp(+store('off','30')),dimLv:dimClamp(+store('dim','2')),fw:'',fwNew:'',door:false,ack:'',wifi:'',err:'',cam:true};
const dark=matchMedia('(prefers-color-scheme: light)');
// Auto: with the room-brightness setting on, dark during the dark hours and light otherwise; with it off, this device's own light or dark setting
const roomNight=()=>{const c=S.cfg;if(!c||!c.autoBright)return null;const h=new Date().getHours(),f=c.darkFrom??19,t=c.darkTo??7;return f>t?(h>=f||h<t):(h>=f&&h<t)};
const eff=()=>{if(S.theme!=='auto')return S.theme;const n=roomNight();return n!==null?(n?'dark':'light'):(dark.matches?'light':'dark')};
setInterval(()=>{if(S.theme==='auto'&&roomNight()!==null)render()},60000);
const busy=()=>['printing','heating','paused','lowfil','runout'].includes(S.mode);
const ended=()=>S.mode==='done'||S.mode==='failed';
const R=n=>Math.round(n);
const fmt=m=>{const h=Math.floor(m/60),mm=m%60;return h?`${h} h ${mm} m`:`${mm} min`};
const deg=v=>S.units==='F'?Math.round(v*9/5+32)+'°F':Math.round(v)+'°C'; // always with its unit; all temperatures stay in C until they are shown
// The units: this device's own choice if it made one, else the server's Region and units (detected from the server's time zone), else C and 12 hours.
const applyUnits=()=>{S.units=S.uOv||S.srvUnits||'C';S.clock24=S.cOv!==''?S.cOv==='1':S.srvClock24===true};
const tstr=d=>d.toLocaleTimeString([],{hour:'numeric',minute:'2-digit',hour12:!S.clock24});
/* the printer's own estimate unless "Use my learned finish times" is on: then the server's ratio, from at least 5 long finished prints, never in the last 20 minutes (the server sends ratio 1 when it is off) */
const learnOk=m=>S.hist&&S.hist.samples>=5&&S.hist.ratio>0&&m>=20;
const rem=()=>learnOk(S.remain)?Math.round(S.remain*S.hist.ratio):S.remain;
const eta=()=>rem()?'Done at '+tstr(new Date(Date.now()+rem()*60000)):'';
const isQuiet=()=>{const q=S.quiet;if(!q.on)return false;const h=new Date().getHours();return q.from>q.to?(h>=q.from||h<q.to):(h>=q.from&&h<q.to)};

// Heating on the home view (idle or preparing): a heater whose target is above its temperature shows "Heating the bed 50° of 60°" with a bar.
// At the target (within 2°) the line turns to "Bed ready" for 5 s and the success tone plays once. Cooling text is untouched.
// ---- heating up (web/heat.js: the same rules as paddy_heat_feed in the Tab5 core) ----
// A heater is ready when its rounded reading has reached the rounded target and held for two reports; the message shows the target.
function heatTick(){
 const H=S.heat,was=H.st.slice(),now=Date.now();
 if(heatFeed(H,S.mode,S.bed[0],S.bed[1],S.nozzle[0],S.nozzle[1],now))play('success');
 [S.bed,S.nozzle].forEach((v,k)=>{
  if(H.st[k]===HEAT.WARMING&&was[k]!==HEAT.WARMING)H.from[k]=v[0];
  if((H.st[k]===HEAT.READY||H.st[k]===HEAT.COOLED)&&was[k]!==H.st[k])setTimeout(render,HEAT.READY_MS+50);
 });
}
const heatTgt=k=>(k?S.nozzle:S.bed);
function heatLine(){
 const H=S.heat,o=[];
 [0,1].forEach(k=>{const n=k?'nozzle':'bed',v=heatTgt(k);
  if(H.st[k]===HEAT.WARMING){const f=H.from[k]===undefined?v[0]:Math.min(H.from[k],v[0]),pct=Math.max(2,Math.min(100,Math.round((v[0]-f)/Math.max(1,v[1]-f)*100)));
   o.push(`<div class="heatl"><span>Heating the ${n} ${deg(v[0])} of ${deg(v[1])}</span><div class="pbar"><i style="width:${pct}%"></i></div></div>`)}
  else if(H.st[k]===HEAT.READY)o.push(`<div class="heatl ok"><span>${ic('check',34)}${k?'Nozzle':'Bed'} ready, ${deg(H.shown[k])}</span></div>`)});
 return o.join('');
}
// A hot plate or nozzle with nothing heating or printing: a warning chip from 45 degrees up, kept until it is under 40, then "cool" for 5 s.
function hotTick(){}
function hotLine(){
 const H=S.heat,c=[];
 [0,1].forEach(k=>{const n=k?'Nozzle':'Bed';
  if(H.st[k]===HEAT.HOT)c.push(`<span class="hchip">${ic('heat',34)}${n} hot, ${deg(heatTgt(k)[0])}</span>`);
  else if(H.st[k]===HEAT.COOLED)c.push(`<span class="hchip cool">${ic('check',34)}${n} cool</span>`)});
 return c.length?`<div class="hotc">${c.join('')}</div>`:'';
}
function coolText(){
 if(S.mode!=='done'&&S.mode!=='idle'&&S.mode!=='failed')return '';
 if(S.cooled||(ended()&&S.bed[0]<=35))return ended()?'The plate is cool. Ready to take off.':'';
 const c=S.cool;if(S.bed[0]<=35||c.length<1)return '';
 if(c.length<3||c[c.length-1].t-c[0].t<60000)return 'Plate cooling: '+deg(S.bed[0]);
 const xs=c.map(p=>(p.t-c[0].t)/60000),ys=c.map(p=>Math.log(Math.max(1,p.b-25)));
 const n=xs.length,mx=xs.reduce((a,b)=>a+b)/n,my=ys.reduce((a,b)=>a+b)/n;
 let num=0,den=0;for(let i=0;i<n;i++){num+=(xs[i]-mx)*(ys[i]-my);den+=(xs[i]-mx)**2}
 const k=den?-num/den:0;if(k<=0.002)return 'Plate cooling: '+deg(S.bed[0]);
 const mins=Math.max(1,Math.round(Math.log((S.bed[0]-25)/10)/k));
 return 'Plate cooling: about '+mins+' min until it is safe to take off';
}
function sync(d){
 const wasDoor=S.door;
 S.srv=true;S.hasState=true;S.problem=d.problem||'';S.lastSeen=(d.lastSeen||0)*1000;S.conn=d.online?'ok':'offline';if(d.online)S.up=true;
 S.caps=d.caps||{chamber:true};S.askOn=!!d.askAlerts;S.alertsTo=d.alertsTo||'';S.printId=d.printId||'';
 if(d.askAlerts&&S.authed&&!S.sheet&&(Date.now()/1000-(+d.printId||0))<600){S.sheet='alerts';S.al={step:'ask',intent:'print'}}
 else if(!d.askAlerts&&S.sheet==='alerts'&&S.al&&S.al.intent==='print'&&(S.al.step==='ask'||S.al.step==='pick'))S.sheet=null;
 const wasFree=S.free;S.free=!!d.online&&['idle','done','failed'].includes(d.phase);
 S.errCode=d.errorCode||'';S.alerts=d.alerts||[];S.model=d.model;S.name=d.name||d.model;S.fw=d.firmware||'';S.nozzleMM=d.nozzleMM||0;S.wifi=d.wifi||'';S.err=d.error||'';S.fwNew=d.firmwareNew||'';S.door=!!d.door;tipSync(d);
 let m={printing:'printing',prepare:'heating',paused:'paused',done:'done',failed:'failed'}[d.phase]||'idle';
 // "Done" and "Dismiss" stick until the next print: the printer keeps saying FINISH, so remember which end was answered.
 if((m==='done'||m==='failed')&&S.ack===d.phase+'|'+(d.printId||'')+'|'+(d.job||''))m='idle';
 // A result is news for ten minutes after the server saw it end; older (or already there at server start) it is just Ready.
 if((m==='done'||m==='failed')&&(!d.endedAt||(d.now&&d.now-d.endedAt>600&&hsBand(0,d.bed.now,d.nozzle.now,true)===0)))m='idle'; // a result stays until the plate is cool (under 40 C) and ten minutes have passed
 S.endKey=d.phase+'|'+(d.printId||'')+'|'+(d.job||'');
 AMS=(d.trays||[]).map(t=>({t:t.type||'Empty',n:'',c:safeColor(t.color),r:t.remain,low:t.remain>=0&&t.remain<=12,act:t.active,h:t.humidity||0}));EXT=d.ext||null;
 const low=AMS.findIndex(a=>a.act&&a.low);
 if(m==='paused'&&d.error)m='runout';
 if(m==='printing'&&low>=0&&!S.dismissed){m='lowfil';S.sel=low}
 if(m!=='printing'&&m!=='lowfil')S.dismissed=false;
 if(m==='runout'){const i=AMS.findIndex(a=>a.act);if(i>=0)S.sel=i}
 S.watch=d.watch||null;S.issues=d.issues||[];S.health=d.health||'';cue(d);
 // The plate question belongs to a free printer only. When the printer is busy, preparing, offline or the item left the queue, it goes away by itself.
 const qOk=()=>!!(S.queue&&S.queue.awaitingClear&&S.queue.items.length&&S.free&&S.band===0&&(m==='idle'||m==='done'||m==='failed')); // never asks "is the plate clear?" while it is hot or a reading is missing
 if(S.sheet==='qprompt'&&!qOk()){S.sheet=null;S.qerr=''}
 if(wasFree!==S.free&&S.authed&&S.role==='control')loadQueue();
 if(qOk()&&!S.sheet&&!S.qdismiss&&S.role==='control'){S.sheet='qprompt';play('ask');wakeScreen()}
 if(m==='printing'||m==='heating')S.qdismiss=false;
 if(m==='printing'||m==='heating'){S.cool=[];S.cooled=false}
 else if((m==='done'||m==='idle'||m==='failed')&&d.bed.now>35){const t=Date.now(),c=S.cool;if(!c.length||t-c[c.length-1].t>15000){c.push({t,b:d.bed.now});if(c.length>12)c.shift()}}
 else if(d.bed.now>0&&d.bed.now<=35&&S.cool.length){S.cool=[];S.cooled=true}
 if(S.saver&&(((m==='runout'||m==='failed'||m==='lowfil')&&S.mode!==m)||(d.door&&!wasDoor)))wakeScreen();
 if(!S.lib&&!S.libTried&&S.authed&&['printing','paused','lowfil','runout'].includes(m)){S.libTried=true;loadLib()} // plate grams for the filament chip
 gWatch(m);
 // when this print started (a page opened mid-print estimates it from the progress) and how long it took, for the Done screen and the print page
 {const rk=(d.printId||'')+'|'+(d.job||'');
  if(m==='printing'||m==='heating'||m==='paused'){if(S.runFor!==rk){S.runFor=rk;S.runMin=0;const el=d.percent>2&&d.percent<100&&d.minutes>0?Math.round(d.minutes*d.percent/(100-d.percent)):0;S.runStart=Date.now()-el*60000}}
  else if(m==='done'&&S.runStart&&!S.runMin)S.runMin=Math.max(1,Math.round(((d.endedAt?d.endedAt*1000:Date.now())-S.runStart)/60000))}
 S.ranMin=d.ranMin||0;S.srvUnits=d.tempUnit||'';S.srvClock24=d.clock24;applyUnits();S.mode=m;S.band=hsBand(S.band||0,d.bed.now,d.nozzle.now,!!d.online);S.stageWord=d.stageWord||'';S.light=d.light;S.lightIn=d.lightOffIn||0;S.endedAt=d.endedAt||0;S.nozzle=[R(d.nozzle.now),R(d.nozzle.target)];S.bed=[R(d.bed.now),R(d.bed.target)];
 heatTick();S.chamber=R(d.chamber.now);S.chT=R(d.chamber.target||0);S.plate=d.plate||0;S.fan=d.fanPart;S.fanAux=d.fanAux;S.fanCh=d.fanExhaust;S.speed=d.speed;S.pct=d.percent;S.remain=d.minutes;S.layer=d.layer;S.total=d.layers;
 S.job=d.job||'Print';
 if(S.authed&&(m==='printing'||m==='paused')&&S.objsJob!==S.job){S.objsJob=S.job;S.objs=null;loadObjs()} // ask once per print whether it has objects to skip
 const bedOk=S.bed[1]>0&&S.bed[0]>=S.bed[1]-3,nzOk=S.nozzle[1]>0&&S.nozzle[0]>=S.nozzle[1]-3;
 S.stage=bedOk?(nzOk?3:2):0;
 if(!S.draftTouched&&S.screen==='controls')S.draft={n:S.nozzle[1],b:S.bed[1],f:S.fan,s:S.speed};
 render();
}
let toastT;
function toast(t,info){let e=document.getElementById('toast');if(!e){e=document.createElement('div');e.id='toast';e.className='toast';$('#wrap').appendChild(e)}e.className='toast'+(info?' info':'');e.textContent=t;e.style.opacity=1;clearTimeout(toastT);toastT=setTimeout(()=>e.style.opacity=0,dialogSecs('toast')*1000)}
/* ---------- tones (Web Audio, no files) ---------- */
let AC=null;
function audio(){try{AC=AC||new(window.AudioContext||window.webkitAudioContext)();if(AC.state==='suspended')AC.resume()}catch(e){}return AC}
function play(n){
 if(!allowed(S.sound,n,isQuiet()))return;
 const c=audio();if(!c||c.state!=='running')return;
 const t0=c.currentTime+.02;
 TONES[n].forEach(([f,st,d,g=.18])=>{g*=VOLUMES[S.vol]||.65;{const o=c.createOscillator(),v=c.createGain();o.type='sine';o.frequency.value=f;v.gain.setValueAtTime(0,t0+st);v.gain.linearRampToValueAtTime(g,t0+st+.01);v.gain.exponentialRampToValueAtTime(.0001,t0+st+d);o.connect(v);v.connect(c.destination);o.start(t0+st);o.stop(t0+st+d+.05)}});
}
const toner=makeToner();
function cue(d){const t=toner(d);if(t)play(t)}
const H={'X-Paddy':'1','Content-Type':'application/json'};
async function cmd(o){try{const r=await fetch('/api/cmd',{method:'POST',headers:H,body:JSON.stringify(o)});if(r.status===401){S.authed=false;render();return}if(!r.ok){play('error');toast((await r.text()).trim())}}catch(e){play('error');toast("Can't reach Paddy. Check the server is running.")}}
const deviceName=()=>{const u=navigator.userAgent;return /iPhone/.test(u)?'iPhone':/iPad/.test(u)?'iPad':/Android/.test(u)?'Android':/Mac/.test(u)?'Mac':/Windows/.test(u)?'Windows PC':/Linux/.test(u)?'Linux':'Screen'};
async function login(){try{const r=await fetch('/api/login',{method:'POST',headers:H,body:JSON.stringify({pin:S.pin,name:deviceName()})});if(r.ok){S.authed=true;S.cam=true;S.pin='';S.pinErr='';await loadSession();loadHist();start()}else{S.pinErr=(await r.text()).trim();S.pin='';play('signin')}}catch(e){S.pinErr="Can't reach Paddy. Check the server is running."}render()}
async function askJoin(){try{const r=await fetch('/api/pair/request',{method:'POST',headers:H,body:JSON.stringify({name:deviceName()})});if(!r.ok){S.pinErr=(await r.text()).trim();render();return}const j=await r.json();S.join={id:j.id,code:j.code};S.pinErr='';render();pollJoin()}catch(e){S.pinErr="Can't reach Paddy. Check the server is running.";render()}}
async function pollJoin(){const j=S.join;if(!j)return;try{const r=await (await fetch('/api/pair/poll?id='+j.id)).json();if(S.join!==j)return;if(r.status==='approved'){S.join=null;S.authed=true;S.cam=true;play('pairok');await loadSession();loadHist();start();render();return}if(r.status==='denied'||r.status==='expired'){S.join=null;S.pinErr=r.status==='denied'?'That screen said no.':'The request timed out. Try again.';play('pairno');render();return}}catch(e){}setTimeout(pollJoin,2000)}
async function loadPend(){if(!S.authed||S.open)return;try{const r=await fetch('/api/pair/pending');if(!r.ok)return;const l=await r.json();if(l.length>S.pend.length){toast('A screen wants to join. Open Settings, then Signed-in screens.',true);play('ask')}S.pend=l;render()}catch(e){}}
setInterval(()=>{if(S.clean){if(Date.now()>=S.clean)S.clean=0;render()}},500);
setInterval(()=>{if(!document.hidden)loadPend()},4000);setInterval(()=>{if(!document.hidden&&S.authed&&S.role==='control')loadQueue()},10000);setInterval(()=>{if(!document.hidden&&S.authed)loadHist()},300000);
async function decide(id,yes,role){await fetch('/api/pair/'+(yes?'approve':'deny'),{method:'POST',headers:H,body:JSON.stringify({id,role:role||'control'})});loadPend();loadDevs()}
async function post(path,body){const r=await fetch(path,{method:'POST',headers:H,body:JSON.stringify(body||{})});if(r.status===401){S.authed=false;render();throw new Error('Signed out. Sign in again.')}const t=await r.text();if(!r.ok)throw new Error(t.trim());return t?JSON.parse(t):null}
async function loadPeople(){try{const r=await fetch('/api/people');if(r.ok)S.people=await r.json()}catch(e){}}
const blur=()=>{try{document.activeElement&&document.activeElement.blur()}catch(e){}};
const alTopic=u=>{try{const x=new URL(u);return {host:x.host,topic:x.pathname.replace(/^\//,'')}}catch(e){return {host:'',topic:u}}};
async function alAct(v,k){
 const a=S.al||(S.al={step:'new',intent:'manage'});a.err='';blur();
 try{switch(v){
  case 'no':post('/api/alerts/dismiss').catch(()=>{});S.sheet=null;break;
  case 'cancel':case 'done':S.sheet=null;loadPeople().then(render);break;
  case 'pick':a.step='pick';await loadPeople();if(!S.people.length){a.step='new';a.form={name:'',pin:'',type:'ntfy',target:''}}break;
  case 'who':a.person=S.people.find(p=>p.id===k);a.pin='';a.step='pin';a.next=a.next||'subscribe';break;
  case 'new':a.step='new';a.form={name:'',pin:'',type:'ntfy',target:''};break;
  case 'back':a.step=a.intent==='print'?'pick':'pick';a.next=a.intent==='print'?'subscribe':a.next;break;
  case 'd':if((a.pin||'').length<8)a.pin=(a.pin||'')+k;break;
  case 'del':a.pin=(a.pin||'').slice(0,-1);break;
  case 'always':a.always=!a.always;break;
  case 'mile':a.mile=!a.mile;break;
  case 'type':a.form=a.form||{};a.form.type=k;break;
  case 'go':{
   if(a.next==='subscribe'){const p=await post('/api/people/subscribe',{id:a.person.id,pin:a.pin,always:!!a.always,milestones:!!a.mile});a.person=p;if(!p.methods.length){a.step='method';a.form={type:'ntfy',target:''}}else{S.sheet=null;toast("You'll get alerts about "+jn()+'.',true)}}
   else if(a.next==='test'){await post('/api/people/test',{id:a.person.id,pin:a.pin});S.sheet=null;toast('Test sent. Check your phone.',true)}
   else if(a.next==='remove'){await post('/api/people/remove',{id:a.person.id,pin:a.pin});S.sheet=null;await loadPeople();toast('Removed '+a.person.name+'.',true)}
   else if(a.next==='addway'){a.step='method';a.form={type:'ntfy',target:''}}
   break}
  case 'mk':{const f=a.form||{};const r=await post('/api/people/create',{name:f.name||'',pin:f.pin||'',type:(f.type==='none'||f.type==='push')?'':f.type,target:f.target||''});a.person=r.person;a.pin=f.pin;a.made=r.method;a.pushErr='';a.step='made';
   if(f.type==='push'){const err=await enablePush(r.person.id,f.pin);if(err)a.pushErr=err;else a.made={type:'push'}}
   if(a.intent==='print'){await post('/api/people/subscribe',{id:r.person.id,pin:f.pin,always:false})}
   await loadPeople();break}
  case 'addm':{const f=a.form||{};a.pushErr='';if(f.type==='push'){const err=await enablePush(a.person.id,a.pin);if(err){a.err=err;break}a.made={type:'push'}}else{const r=await post('/api/people/method',{id:a.person.id,pin:a.pin,type:f.type,target:f.target||''});a.made=r.method}a.step='made';await loadPeople();break}
  case 'test2':await post('/api/people/test',{id:a.person.id,pin:a.pin});toast('Test sent. Check your phone.',true);break;
 }}catch(e){a.err=e.message}
 render();
}
async function loadSession(){try{const r=await (await fetch('/api/session')).json();S.role=r.role||'control'}catch(e){}}
async function loadAudit(){try{const r=await fetch('/api/audit');if(r.ok){S.audit=await r.json();render()}}catch(e){}}
async function loadSnaps(){try{const r=await fetch('/api/snapshots');if(r.ok){S.snaps=await r.json();render()}}catch(e){}}
const jget=async p=>{const r=await fetch(p);if(r.status===401){S.authed=false;render();throw new Error('signed out')}if(!r.ok)throw new Error((await r.text()).trim());return r.json()};
async function loadLib(){try{S.lib=await jget('/api/library');render()}catch(e){}}
async function loadPF(){try{S.pf=await jget('/api/printer-files');render()}catch(e){S.pf=[];S.pfErr=e.message;render()}}
async function loadQueue(){if(!S.authed||S.open&&false)return;try{S.queue=await jget('/api/queue');render()}catch(e){}}
async function loadCfg(){try{S.cfg=await jget('/api/settings');if(S.authed&&!S.cfg.zone&&!S.cfg.zoneHint){try{const z=Intl.DateTimeFormat().resolvedOptions().timeZone;if(z){S.cfg.zoneHint=z;await post('/api/settings',{zoneHint:z})}}catch(e){}}render()}catch(e){}}
async function loadTL(){try{S.tls=await jget('/api/timelapse');render()}catch(e){}try{S.tlv=await jget('/api/timelapse/videos');render()}catch(e){}}
async function loadObjs(){try{S.objs=await jget('/api/print/objects');S.objSel=[];render()}catch(e){S.objs={found:false};render()}}
async function saveCfg(){try{await post('/api/settings',S.cfg)}catch(e){toast(e.message)}}
async function fsBody(){const f=S.fs;return {source:'library',name:f.name,plate:f.plate,useAms:f.useAms,ams:f.useAms?f.ams:[],options:f.opts}}
async function fsStart(){S.tipGot=false;S.startc={name:S.fs.name,body:await fsBody(),res:{problems:[],warnings:[]}};S.sheet='startconfirm';render();try{{const r=await post('/api/print/check',S.startc.body);S.startc.res={problems:r.problems||[],warnings:r.warnings||[],issues:r.issues||[],canOverride:!!r.canOverride}}}catch(e){S.startc.err=e.message}render()}
async function fsGo(){const c=S.startc;c.busy=true;c.err='';render();try{await post('/api/print/start',{...c.body,force:c.res.warnings.length>0,override:!!(c.override&&c.res.canOverride)});S.sheet=null;S.startc=null;S.stack=[];S.screen='home';toast('Sent to the printer.',true)}catch(e){c.busy=false;c.err=e.message}render()}
async function fsQueue(){try{await post('/api/queue/add',await fsBody());toast('Added to the queue.',true)}catch(e){toast(e.message)}render()}
async function schGo(){const c=S.sch,t=Math.floor(nextAt(c.h,c.m)/1000);try{const it=await post('/api/queue/add',await fsBody());await post('/api/queue/schedule',c.mode==='finish'?{id:it.id,finishBy:t,plateClear:true}:{id:it.id,startAt:t,plateClear:true});S.sheet=null;S.sch=null;toast('Scheduled. It will start by itself.',true)}catch(e){c.err=e.message}render()}
async function qStart(id,force){S.qerr='';try{await post('/api/queue/start',{id,force});S.sheet=null;S.stack=[];S.screen='home';toast('Sent to the printer.',true);loadQueue()}catch(e){if(S.sheet==='qprompt'&&/busy|offline|already/i.test(e.message)){S.sheet=null;S.qerr='';toast(S.conn==='ok'?'A print is already running. This will wait in the queue.':'The printer is offline. This will wait in the queue.');loadQueue()}else{S.qerr=e.message;if(S.screen==='queue'||S.sheet!=='qprompt'){toast(e.message)}}}render()}
async function pfGo(){const c=S.pfc;try{await post('/api/print/start',{source:'printer',name:c.path,plate:1,useAms:c.useAms,ams:c.useAms?[c.slot]:[],options:{bedLeveling:true,flowCali:true,vibrationCali:true}});S.sheet=null;S.pfc=null;S.stack=[];S.screen='home';toast('Sent to the printer.',true)}catch(e){c.err=e.message}render()}
async function loadHist(){try{const r=await fetch('/api/history');if(r.ok){S.hist=await r.json();render()}}catch(e){}}
async function loadInfo(){try{const r=await fetch('/api/server');if(r.ok){S.sinfo=await r.json();render()}}catch(e){}}
async function loadDevs(){try{const r=await fetch('/api/devices');if(r.ok){S.devs=await r.json();render()}}catch(e){}}

/* ---------- parts ---------- */
// The printer's own state in a colored dot: Ready green, Busy orange, Paused amber, Failed or Offline red.
const homeState=()=>{if(S.conn!=='ok')return [S.hasState?'Offline':'Connecting','var(--err)'];const m=S.mode;return m==='idle'?['Ready','var(--ok)']:m==='done'?['Done','var(--ok)']:m==='paused'||m==='lowfil'||m==='runout'?['Paused','var(--warn)']:m==='failed'?['Failed','var(--err)']:['Busy','var(--heat)']};
const topbar=(right='',wifi=false)=>{const [w,c]=homeState();return `<div class="top"><div class="stat">${wifi?`${ic('wifi',34)}<i class="vdiv"></i><span class="dot" style="background:${S.conn==='ok'?'var(--ok)':'var(--err)'}"></span>${S.conn==='ok'?'Online':'Offline'}`:`<span class="dot" style="background:${c}"></span>${w}`}${S.name?`<span class="pname">${esc(S.name)}</span>`:''}${S.role==='view'?'<span class="viewchip">View only</span>':''}</div><span class="sp"></span>${right}</div>`};
const stale=()=>S.mode==='printing'&&S.conn==='ok'&&S.lastSeen&&Date.now()-S.lastSeen>45000;
// A small row of round spools in their real colors (the AMS slots, and the external one when something is loaded): the one in use ringed in the accent color,
// an empty or nearly empty one dim with a red mark, the amount under it when it is known. One tap opens Filaments. Same as the Tab5's top bar.
const spoolStrip=()=>{const used=filUsed(),sl=AMS.slice(0,4),ex=EXT&&((EXT.type&&EXT.type!=='Empty')||EXT.active)?[{t:EXT.type||'Empty',c:safeColor(EXT.color),r:EXT.remain,low:EXT.remain>=0&&EXT.remain<=12,act:EXT.active}]:[];const a=sl.concat(ex);if(!a.length)return'';
 return `<button class="spools" data-act="go" data-v="filaments" aria-label="Filaments">${a.map(t=>{const e=!t.t||t.t==='Empty';return `<span class="sp1"><i class="sd ${t.act?'act':''} ${used&&a.indexOf(t)<4?(used[a.indexOf(t)]?'use':e?'':'unused'):''} ${e||t.low?'dim':''}" style="background:${e?'var(--card2)':esc(t.c)}">${t.low&&!e?'<u></u>':''}</i><em class="${t.low&&!e?'low':''}">${!e&&t.r>=0?t.r:''}</em></span>`}).join('')}</button>`};
const gearBtn=()=>`<button class="ibtn" data-act="go" data-v="settings" aria-label="Menu">${ic('gear',44)}</button>`;
// The header is a fixed row: left the Wi-Fi mark, a divider and the printer's name; right the eye (AI Watch and Health in one), the spools, the light,
// help and settings. No notice, door, update or health chips: those go in the top card or the first instruction line (psPanel).
const homeTop=()=>`<div class="top v21t"><div class="tl"><span class="wf ${S.conn==='ok'?(stale()?'st':'ok'):'bad'}" aria-label="${S.conn==='ok'?(stale()?'Not updated for a while':'Connected'):'Offline'}">${ic('wifi',40)}</span><i class="vdiv"></i><span class="pname">${esc(S.conn==='ok'?(S.name||''):'Offline')}${S.role==='view'?' · View only':''}</span></div><span class="sp"></span><div class="tr">${aiBtn()}${spoolStrip()}${lampBtn()}${helpBtn()}${gearBtn()}</div></div>`;
const sub=(t,right='')=>`<div class="top"><button class="ibtn" data-act="back">${ic('left',44)}</button><div class="ttl">${t}</div><span class="sp"></span>${right}${t==='Help'?'':helpBtn()}</div>`;
const onl=()=>`<div class="stat" style="font-size:30px"><span class="dot"></span>Online</div>`;
const tileB=(i,l,v,a,hk)=>`<button class="tile" data-act="${hk?'heat':'go'}" data-v="${hk||'controls'}" aria-label="${l} ${deg(v)}${hk?', change the temperature':''}">${tIc(i,56,a)}<div>${sr(l)}<b>${deg(v)}</b></div>${tAr(a)}</button>`;
const tilesRow=()=>`<div class="tiles">${tileB('nozzle','Nozzle',S.nozzle[0],S.nozzle,'nozzle')}${tileB('heat','Bed',S.bed[0],S.bed,'bed')}${S.caps.chamber?tileB('chamber','Chamber',S.chamber,chA()):''}</div>`;
const camBox=cls=>S.cam?`<span data-cam="${cls}"></span>`:`<div class="nocam">${cls==='full'?pose('camera',200,'bob'):''}<div>Camera not available</div></div>`;

/* ---------- screens ---------- */
// The filament chip on the print screen: the spool in use (swatch, material, slot and % left). Red when low, amber when the print needs more than is left; it opens Filaments.
function plateGrams(t){
 if(!S.lib||!S.job)return 0;
 const it=S.lib.find(x=>x.name.replace(/\.gcode\.3mf$|\.3mf$/i,'')===S.job);
 if(!it||!it.plates||!it.plates.length)return 0;
 const p=it.plates.find(q=>q.index===S.plate)||it.plates[0];
 const same=(p.filaments||[]).filter(f=>String(f.type).toLowerCase()===String(t).toLowerCase()).reduce((a,f)=>a+(f.usedG||0),0);
 return same||p.grams||0;
}
function fChip(){
 if(S.authed===false)return '';
 const k=AMS.findIndex(a=>a.act),a=AMS[k];
 if(!AMS.length||!a)return ''; // no AMS, or the spool holder is in use: the printer does not say, so there is nothing to warn about
 const known=a.r>=0,need=plateGrams(a.t),left=known?a.r/100*1000:-1;
 const low=known&&a.low,short=known&&need>0&&need>left;
 if(!low&&!short)return ''; // a calm front page: the chip appears only when the filament is low or will not last the print
 const cls=low?'low':short?'warn':'';
 const slot=AMS.length>1||k>0?`Slot ${k+1} · `:'';
 const amt=known?a.r+'% left':'amount unknown',amtS=known?a.r+'%':'unknown';
 const note=short?` · needs about ${Math.round(need)} g, about ${Math.round(left)} g left`:'';
 return `<button class="fchip ${cls}" data-act="go" data-v="filaments" aria-label="Filament: ${esc(a.t)}, ${slot}${amt}${note}">${low||short?ic('warn',30):''}<i class="sw" style="background:${a.c}"></i>${esc(a.t)}<span>${slot}${amtS}</span></button>`;
}
function skipOffered(){const o=S.objs;return !!(o&&o.found&&(o.objects||[]).filter(x=>!x.skipped).length>=2)}
// The safety bar and the heat colors: the same bands as paddy_core (cool under 40, warm 40 to 45, hot over 45; the worse of nozzle and bed).
function safety(){
 if(S.conn!=='ok')return null;
 if(['printing','heating','paused'].includes(S.mode))return{k:'err',h:'Hot inside',t:'Keep door closed'};
 const b=hsBand(0,S.bed[0],S.nozzle[0],true),hot=b===2,warm=b===1||(S.caps.chamber&&S.chamber>=40),ended=S.mode==='done'||S.mode==='failed';
 if(hot)return{k:'err',h:'Too hot to touch',t:'Wait, it is still cooling'};
 if(warm)return{k:'warn',h:'Warm',t:'Wait for the plate to cool'};
 return ended?{k:'ok',h:'Safe to touch',t:'Door can be opened'}:null}
const tcol=a=>'tc-'+tst(a);
function startsIn(){const gn=S.nozzle[1]-S.nozzle[0],gb=S.bed[1]-S.bed[0],m=Math.ceil(Math.max(gn>0?gn/3:0,gb>0?gb/0.35:0)/60);return m>=1?'Starts in about '+m+' min':'Starting now'}
let PI=null,piJob=null;
function pinfo(){if(S.job&&piJob!==S.job){piJob=S.job;PI=null;fetch('/api/print/info').then(r=>r.ok?r.json():null).then(j=>{PI=j||{};render()}).catch(()=>{PI={}})}return PI}
// ---- print tips (web/tips.js and web/materials.js: the same rule as the server and the Tab5) ----
// The server keeps "Show print tips" and the materials told "don't show again" and sends both with every state. A change made here is held for
// a few seconds: a state already on its way still has the old values. A server that sends nothing shows no tips.
const tipsOn=()=>S.printTips===true;
function tipSync(d){let on=d.printTips,hid=d.tipsHidden||[];if(S.tipHold&&Date.now()-S.tipHold.t<4000&&on!==undefined){on=S.tipHold.on;hid=S.tipHold.hid}S.printTips=on;S.tipsHidden=hid;if(S.cfg&&on!==undefined){S.cfg.printTips=on;S.cfg.tipsHidden=hid}}
function tipSave(on,hid){S.tipHold={t:Date.now(),on,hid};S.printTips=on;S.tipsHidden=hid;if(S.cfg){S.cfg.printTips=on;S.cfg.tipsHidden=hid}post('/api/settings',{printTips:on,tipsHidden:hid}).catch(e=>toast(e.message))}
const TIPM={};
// the AI sheet closes with Esc, a tap outside it, or a swipe down on it (its X is in the sheet)
addEventListener('keydown',e=>{if(e.key==='Escape'&&S.sheet==='ai'){S.sheet=null;render()}});
addEventListener('click',e=>{if(S.sheet==='ai'&&e.target&&e.target.classList&&e.target.classList.contains('ovl')){S.sheet=null;render()}});
let aiTouchY=null;
addEventListener('touchstart',e=>{const s=e.target.closest&&e.target.closest('.aish');aiTouchY=s&&s.scrollTop<=0&&e.touches.length===1?e.touches[0].clientY:null},{passive:true});
addEventListener('touchend',e=>{if(aiTouchY!==null&&S.sheet==='ai'&&e.changedTouches[0].clientY-aiTouchY>90){S.sheet=null;render()}aiTouchY=null},{passive:true});
// the steady door tip: from the job's own filament list, else the filament in use; kept for the whole print (hsTipMem in home.js)
function tipStable(pi,nowS){if(!['printing','paused','heating'].includes(S.mode))return tipActiveType();const types=(pi&&pi.filaments||[]).map(f=>f.type).filter(Boolean);if(!types.length&&!tipActiveType()&&pi&&pi.tipType)types.push(pi.tipType); /* the server inferred it */ const m=hsTipMem(TIPM,S.job||'',types,tipActiveType(),nowS);return m.kind?m.mat:''}
// the filament in use for the grid: the active AMS spool (with its slot), else the external spool, else the job file's own first filament
function filInUse(pi){const i=AMS.findIndex(t=>t.act&&t.t&&t.t!=='Empty');if(i>=0)return{type:AMS[i].t,slot:i+1};if(EXT&&EXT.active&&EXT.type&&EXT.type!=='Empty')return{type:EXT.type,ext:true};const f=pi&&pi.job===S.job&&(pi.filaments||[]).find(f=>f.type);return f?{type:f.type}:null}
function tipActiveType(){const a=AMS.find(t=>t.act&&t.t&&t.t!=='Empty');return a?a.t:EXT&&EXT.active&&EXT.type&&EXT.type!=='Empty'?EXT.type:''}
// the material of the running print: the sliced file's filament types, else the spool in use; with several, the most demanding one
function tipPrint(){const pi=pinfo(),ty=((pi&&pi.job===S.job&&pi.filaments)||[]).map(f=>f.type).filter(Boolean);if(!ty.length&&tipActiveType())ty.push(tipActiveType());return tipPick(ty,S.model)}
// the material a print would use, on the start sheet: the file's types for the chosen plate, else the spool it is mapped to, else the spool in use
function tipStart(){const c=S.startc;if(!c)return null;const item=(S.lib||[]).find(x=>x.name===c.name),pl=item&&item.plates&&(item.plates.find(p=>p.index===c.body.plate)||item.plates[0]);
 const ty=((pl&&pl.filaments)||[]).map(f=>f.type).filter(Boolean);if(!ty.length&&c.body.useAms&&AMS[c.body.ams[0]]&&AMS[c.body.ams[0]].t)ty.push(AMS[c.body.ams[0]].t);if(!ty.length&&tipActiveType())ty.push(tipActiveType());return tipPick(ty,S.model)}
function tipPf(){const c=S.pfc;if(!c)return null;const a=c.useAms?AMS[c.slot]:EXT&&EXT.type?{t:EXT.type}:null,ty=a&&a.t&&a.t!=='Empty'?[a.t]:tipActiveType()?[tipActiveType()]:[];return tipPick(ty,S.model)}
function tipSpool(a){return a&&a.t&&a.t!=='Empty'?tipPick([a.t],S.model):null}
function tipFind(c){return !c?null:c.k==='print'?tipPrint():c.k==='spool'?tipSpool(c.i>=0?AMS[c.i]:EXT&&{t:EXT.type}):null}
// the chip on the printing screen: the one thing to do. Not when the print has ended: the safety bar has its own words then.
function tipChipBtn(){if(!tipsOn()||!['printing','heating','paused'].includes(S.mode))return '';const t=tipPrint();return t?`<button class="tipchip" data-act="tip" data-v="print">${ic('info',30)}<span>${esc(tipChip(t,S.bed[1]))}</span>${ic('right',26)}</button>`:''}
function tipSheet(){const t=tipFind(S.tipc);if(!t)return '';const notes=[['Plate',t.plate],['Nozzle',t.nozzle],['Drying',t.dry],['AMS',t.ams]].filter(x=>x[1]);
 return `<div class="ovl"><div class="sheet wide"><h3>${esc(t.name)} tips</h3><p class="tiph">${esc(t.headline)}</p><ul class="tipl">${t.details.map(l=>`<li>${esc(l)}</li>`).join('')}</ul><div class="tipn">${notes.map(n=>`<div><b>${n[0]}</b><span>${esc(n[1])}</span></div>`).join('')}</div><p class="dim tipsrc">From Bambu Lab's own guidance. Paddy is unofficial.</p><div class="row"><button class="btn pri" data-act="close">Close</button></div></div></div>`}
// the short card on a start sheet: not when tips are off, the material is unknown or hidden, or Got it was tapped
function tipCard(t,crowded){if(!tipsOn()||S.tipGot||!t||(S.tipsHidden||[]).includes(t.key))return ''; // crowded: two or more findings above, so one short line
 return `<div class="tipcard${crowded?' cmp':''}">${ic('info',38)}<div><b>${esc(t.headline)}</b>${t.details[0]&&!crowded?`<span>${esc(t.details[0])}</span>`:''}<div class="row"><button class="btn sm pri" data-act="tipgot">Got it</button>${crowded?'':`<button class="btn sm" data-act="tiphide" data-v="${esc(t.key)}">Don't show again for this material</button>`}</div></div></div>`}
function tipsScr(){const known=S.printTips!==undefined,hid=(S.tipsHidden||[]).length;
 return `<div class="scr" style="gap:14px">${sub('Print tips')}${card('Show print tips',known?tog('tipsw',tipsOn()):'<span class="lbl">Not available</span>',"Advice for the filament you print: door or lid, plate, nozzle, drying. It comes from Bambu Lab's own guidance. The Tab5 follows this switch.")}${card(hid?`Start cards are hidden for ${hid} material${hid>1?'s':''}`:'No start card is hidden',`<button class="btn sm" data-act="tipsreset" ${hid?'':'disabled'}>Show them again</button>`)}${known?'':'<div class="lbl">This server is too old to keep the setting, so no tips are shown. Update the server.</div>'}</div>`}
/* The home screens (web/home.js, built to design/mockups/home-v26.html): page 1 the print, page 2 the printer, page 3 the job, page 4 the camera.
   Swipe sideways to turn the page (web/gesture.js decides tap or swipe); the dots are in the header. */
const HS_PAGES=4;
// minutes until the plate is safe, from the cooling trend (0 when there is no estimate yet)
const coolMins=()=>{const m=/about (\d+) min/.exec(coolText());return m?+m[1]:0};
// the heater a preheat or the start of a print is waiting for: {name, now, tgt} or null
function warmNow(){
 if(S.mode==='heating'){const p=prep();return{name:p.noz?'Nozzle':'Bed',now:p.now,tgt:p.tgt}}
 if(S.mode!=='idle')return null;
 const lag=a=>a[1]>0&&a[0]<a[1]-3;
 if(lag(S.bed))return{name:'Bed',now:S.bed[0],tgt:S.bed[1]};
 if(lag(S.nozzle))return{name:'Nozzle',now:S.nozzle[0],tgt:S.nozzle[1]};
 return null;
}
const wifiWord=w=>{const n=parseInt(String(w||'').replace(/[^\-\d]/g,''),10);return !w?'-':isNaN(n)?String(w):n>=-60?'Strong':n>=-72?'Good':'Weak'};
const eyeIc={eye:'eye',eyewarn:'eyewarn',alert:'triangle',eyeoff:'eyeoff'};
function hsHead(pg){
 const e=psEyeState(psAi(S.watch,Date.now()/1000),S.health),on=S.conn==='ok';
 const used=filUsed(),sl=AMS.slice(0,4),ex=EXT&&((EXT.type&&EXT.type!=='Empty')||EXT.active)?[{t:EXT.type||'Empty',c:safeColor(EXT.color),act:EXT.active}]:[];
 const sp=sl.concat(ex).map((t,k)=>{const emp=!t.t||t.t==='Empty';return{c:emp?'#ffffff':esc(t.c),act:!!t.act,dim:emp||(used&&k<4&&!used[k])}});
 return{name:(on?(S.name||''):'Offline')+(S.role==='view'?' · View only':''),wifi:on?(stale()?'st':'ok'):'bad',pg,spools:sp,light:S.light,
  ai:e&&on?{k:e.k,ic:eyeIc[e.ic]||'eye',label:e.label,go:S.watch&&S.watch.on?'data-act="aisheet"':'data-act="go" data-v="health"'}:null};
}
function home(){
 if(S.mode==='lowfil'||S.mode==='runout')return alertScr();
 const nowS=Date.now()/1000,live=['printing','paused','heating'].includes(S.mode);
 const ai=live?psAi(S.watch,nowS):null,safe=psSafe(S.issues),pi=pinfo()||{},pg=Math.max(0,Math.min(HS_PAGES-1,S.hp||0));
 const x={mode:S.mode,units:S.units,pct:S.pct,remMin:live?rem():0,readyBy:live&&rem()?eta().replace('Done at ',''):'',bed:S.bed,nozzle:S.nozzle,warm:warmNow(),band:S.band,stage:S.stageWord||'',ai,safe,
  aiOn:!!(S.watch&&S.watch.on),aiAgo:ai&&ai.ago||'',aiWhy:(ai&&ai.prob&&ai.prob.name)||'',aiChecking:!!(S.watch&&S.watch.checking),aiClass:(S.watch&&S.watch.class)||'',fil:filInUse(pi),online:S.conn==='ok',name:S.name||'',
  type:tipStable(pi,nowS),vent:!!(TIPM&&TIPM.vent&&['printing','paused','heating'].includes(S.mode)),ventMat:(TIPM&&TIPM.vmat)||'',layer:S.layer,tipsOn:tipsOn(),fanAux:S.fanAux,fanCh:S.fanCh,door:!!(S.door&&S.caps.door&&live),notices:S.alerts.length,filamentErr:S.mode==='paused'&&/filament|runout/i.test(S.err||''),
  endedMin:S.endedAt&&nowS>=S.endedAt&&!live?Math.floor((nowS-S.endedAt)/60):-1,tookMin:S.ranMin||S.runMin||-1,layers:S.total,coolMin:coolMins()};
 const p=hsPlan(x),h=hsHead(pg);
 let body;
 if(pg===0)body=hsMain(p,x);
 else if(pg===1){
  const nz=tLabel(S.nozzle),bd=tLabel(S.bed);
  body=hsPrinter({nozzle:{lab:nz[0],cls:nz[1],deg:deg(S.nozzle[0])},bed:{lab:bd[0],cls:bd[1],deg:deg(S.bed[0])},light:S.light,lightIn:S.lightIn,lightAuto:!!(S.watch&&S.watch.lightAuto),rows:[['Speed',SPEEDS[S.speed-1]||'-'],['Part fan',(S.fan||0)+'%'],['Wi-Fi',wifiWord(S.wifi)]]});
 }else if(pg===2){
  const fl=pi.filaments||[],names=fl.map(f=>((f.name?f.name+' ':'')+(f.type||'')).trim()).filter(Boolean).join(', ')||(live||S.mode==='done'?tipActiveType():''),parts=pi.parts||[],pc=pi.partCount||parts.length;
  let part=parts[0]?'Part: '+parts[0]+(pc>1?' and '+(pc-1)+' more':''):'';
  if(pi.plate)part+=(part?' · ':'')+(pi.plates?(part?'plate ':'Plate ')+pi.plate+' of '+pi.plates:'Plate '+pi.plate);
  const rows=[];
  if(names)rows.push(['Filament',names+(pi.grams?' · '+Math.round(pi.grams)+' g':'')]);
  if(S.total)rows.push(['Layers',S.layer+' of '+S.total]);
  if(S.nozzleMM)rows.push(['Nozzle',S.nozzleMM+' mm']);
  if(S.runStart&&S.mode!=='idle')rows.push(['Started',tstr(new Date(S.runStart))]);
  body=hsPrint({pic:plateImg()||'<span class="nopic">No picture</span>',title:S.mode==='idle'?'Nothing is printing':(pi.title||jn()),part:S.mode==='idle'?'':part,rows});
 }else body=hsCamera({cam:camBox('full')});
 return hsFrame(p,h,body,{btn:p.btn,paused:S.mode==='paused',skip:['printing','paused'].includes(S.mode)&&skipOffered(),more:!!S.more});
}
// Preparing: the heater the printer is waiting for, how far along it is, shown in the ring instead of a misleading percent
// The temperature indicators (top right of the print screen): Heating, Hot, Cooling, Cool; same rules as paddy_temp_label in the Tab5's core.
const tLabel=a=>{const n=Math.round(a[0]),t=a[1];return t>0&&n<t-3?['Heating','heat']:t>0?['Hot','hot']:n>=40?['Cooling','cooling']:['Cool','cool']};
// Which of the AMS slots this print uses: the plate's filaments matched by material and color, and the spool in use (paddy_fil_used)
function filUsed(){if(!['printing','paused','heating'].includes(S.mode)||!PI||PI.job!==S.job)return null;const sl=AMS.slice(0,4),u=sl.map(()=>false),tk=sl.map(()=>false);let any=false;
 for(const f of PI.filaments||[]){if(!f.type)continue;let h=sl.findIndex((t,k)=>!tk[k]&&(t.t||'').toLowerCase()===f.type.toLowerCase()&&(t.c||'').toLowerCase()===(f.color||'').toLowerCase());if(h<0)h=sl.findIndex((t,k)=>!tk[k]&&(t.t||'').toLowerCase()===f.type.toLowerCase());if(h>=0){tk[h]=u[h]=true;any=true}}
 sl.forEach((t,k)=>{if(t.act){u[k]=true;any=true}});return any?u:null}
function prep(){const st=S.stage||0,noz=st>=2,now=noz?S.nozzle[0]:S.bed[0],tgt=noz?S.nozzle[1]:S.bed[1];return{now,tgt,noz,pct:tgt>0?Math.max(0,Math.min(100,Math.round(now*100/tgt))):0}}
function ringPrep(p){const r=118,c=2*Math.PI*r;return `<div class="ring m-heating"><svg viewBox="0 0 280 280"><circle cx="140" cy="140" r="${r}" fill="none" stroke="var(--card2)" stroke-width="26"/><circle class="arc" cx="140" cy="140" r="${r}" fill="none" stroke="currentColor" stroke-width="26" stroke-linecap="round" stroke-dasharray="${c}" style="stroke-dashoffset:${c*(1-p.pct/100)}" transform="rotate(-90 140 140)"/></svg><b style="font-size:72px">${deg(Math.round(p.now))}</b></div>`}
// The item details card, the same words as the Tab5 (paddy_pinfo_card): title, part and plate, a short summary, material and layer, the Watching and safety chips
function itemCard(heat,sf){
 const pi=pinfo()||{},fl=pi.filaments||[],parts=pi.parts||[],pc=pi.partCount||parts.length;
 let part=parts[0]?'Part: '+parts[0]+(pc>1?' and '+(pc-1)+' more':''):'';
 if(pi.plate)part+=(part?'  ·  ':'')+(pi.plates?(part?'plate ':'Plate ')+pi.plate+' of '+pi.plates:'Plate '+pi.plate);
 const mat=[fl.map(f=>f.type).filter(Boolean).join(' + '),pi.grams?Math.round(pi.grams)+' g':''].filter(Boolean).join('  ·  ');
 const sw=fl.filter(f=>f.color&&f.color[0]==='#').map(f=>`<i class="sw" style="background:${esc(f.color)}"></i>`).join('');
 return `<div class="icard" data-act="go" data-v="details"><div class="ipic">${plateImg()||'<span class="ipn"></span>'}</div><div class="itx"><div class="it">${esc(pi.title||jn())}</div>${part?`<div class="ip">${esc(part)}</div>`:''}<div class="im">${sw}${mat?`<span>${esc(mat)}</span>`:''}${tipChipBtn()}</div><div class="ichips">${wChip()}</div></div></div>`}
function alertScr(){
 const low=S.mode==='lowfil',c=low?'warn':'err',a=AMS[S.sel],rem=a&&a.r>=0?`Slot ${S.sel+1} (${esc(a.t)}) has ${a.r}% left.`:'Check the spool.';
 const jr=`<div class="jrow"><div class="th">${org()}</div><div class="grow"><b>${esc(jn())} · ${S.pct}%</b><div class="pbar"><i style="width:${S.pct}%"></i></div></div></div>`;
 const btns=low?`<button class="btn pri f1" data-act="dismiss">Continue</button><button class="btn f1" data-act="go" data-v="filaments">Filaments</button>`:`<button class="btn pri f1" data-act="resume">Resume print</button><button class="btn f1" data-act="ask" data-v="cancel">Cancel print</button>`;
 return `<div class="scr">${helpFab()}<div class="alert ${c}"><h1>${ic(low?'warn':'alert',64)}${low?'Filament is running low':'Print paused'}</h1>${low?`<p>${rem}</p>`:`<p class="${(S.err||'').length>110?'long':''}">${esc(S.err||'The printer needs attention.')}</p><p class="s">${S.errCode?'Code '+esc(S.errCode)+'. ':''}${S.door?'Close the door, then resume.':'The print is paused safely. Fix the problem, then resume.'}</p>${S.alerts.length?`<button class="btn sm out" style="align-self:flex-start" data-act="go" data-v="notices">${ic('warn',34)}${S.alerts.length} printer ${S.alerts.length>1?'notices':'notice'}</button>`:''}`}<div style="align-self:flex-start">${fChip()}</div>${gHow()}<span class="sp"></span>${jr}<div class="row" style="gap:28px;margin-top:6px">${btns}</div></div></div>`}
const confetti=()=>Array.from({length:10},(_,i)=>{const a=i*36*Math.PI/180,c=['var(--acc)','var(--ok)','var(--warn)','var(--err)'][i%4];return `<i class="cf" style="--x:${Math.round(Math.cos(a)*118)}px;--y:${Math.round(Math.sin(a)*118)}px;background:${c}"></i>`}).join('');
function doneScr(){return `<div class="scr" style="align-items:stretch">${helpFab()}<div style="display:flex;align-items:center;justify-content:center;gap:24px;height:96px;flex:none;color:var(--ok)"><span class="okpulse">${ic('check',84)}${confetti()}</span><div class="big2" style="color:var(--text)">Print complete</div></div><div style="flex:1;min-height:0;display:flex;justify-content:center"><div style="width:440px;height:100%;border-radius:28px;overflow:hidden">${org()}</div></div><div class="dim" style="text-align:center;font-size:38px">${esc(jn())}</div><div class="dim" style="text-align:center;font-size:32px;min-height:40px">${hotLine()||esc(coolText())}</div>${gBar()}<div class="acts"><button class="btn pri f1" data-act="done">Done</button><span class="gapx"></span><button class="btn out f1" data-act="go" data-v="details">View details${ic('right',34)}</button></div></div>`}
function failScr(){
 const cool=coolText();
 return `<div class="scr" style="align-items:stretch">${helpFab()}<div class="failhd">${ic('alert',84)}<div class="big2">Print failed</div></div><div class="failbody"><div class="jn">${esc(jn())}${S.pct?` <span class="dim">· stopped at ${S.pct}%</span>`:''}</div><p class="${(S.err||'').length>110?'long':''}">${esc(S.err||'The printer stopped this print.')}</p><p class="s">${S.errCode?'Code '+esc(S.errCode)+'. ':''}${esc(cool||'Check the plate and the nozzle before you print again.')}</p>${gHow()}${S.alerts.length?`<button class="btn sm out" data-act="go" data-v="notices">${ic('warn',34)}${S.alerts.length} printer ${S.alerts.length>1?'notices':'notice'}</button>`:''}</div>${gBar()}<div class="acts"><button class="btn pri f1" data-act="done">Dismiss</button><span class="gapx"></span><button class="btn out f1" data-act="go" data-v="details">View details${ic('right',34)}</button></div></div>`}
function details(){
 const done=S.mode==='done',failed=S.mode==='failed',el=S.pct>0&&S.pct<100?Math.round(rem()*S.pct/(100-S.pct)):0;
 const cell=(i,l,v)=>`<div class="dc"><span class="dim">${ic(i,40)}</span><span class="lbl">${l}</span><b>${v}</b></div>`;const tcell=(i,l,a,hk)=>`<div class="dc"${hk?` data-act="heat" data-v="${hk}" role="button" tabindex="0" aria-label="${l}, change the temperature"`:''}>${tIc(i,40,a)}${sr(l)}<b>${deg(a[0])}</b></div>`;
 return `<div class="scr">${sub('Print details',onl())}<div class="card row" style="padding:14px 22px;gap:26px"><div class="dpic" style="width:130px;height:130px;border-radius:20px;overflow:hidden;flex:none;background:#15171a">${detPic()}</div><div class="grow"><div class="jn" style="font-size:46px">${esc(jn())}</div><div class="row" style="gap:18px;margin-top:6px"><span class="pill ${S.mode==='paused'||failed?'warn':done?'ok':''}" style="margin:0">${done?'Complete':failed?'Failed':S.mode==='paused'?'Paused':busy()?'Printing':'Idle'}</span><span style="font-size:34px" class="dim">${done||failed||!busy()?'':fmt(rem())+' remaining'}</span></div>${mwLink()}${wChip()}</div></div>
 <div class="dg">${cell('clock','Elapsed',el?fmt(el):'-')}${cell('pulse','Progress',S.pct+'%')}${cell('layers','Layers',S.layer+' / '+S.total)}${S.caps.chamber?tcell('chamber','Chamber',chA()):cell('spool','Filament',AMS.length?AMS.map(a=>esc(a.t)).join(' '):'-')}${tcell('nozzle','Nozzle',S.nozzle,'nozzle')}${tcell('heat','Bed',S.bed,'bed')}</div>
 <div class="row" style="gap:16px;flex-wrap:nowrap;margin-top:auto;flex:none"><button class="btn out f1" style="height:96px" data-act="go" data-v="camera">${ic('camera',40)}View camera</button>${S.mode==='printing'||S.mode==='paused'?`<button class="btn out f1" style="height:96px" data-act="go" data-v="objects">${ic('skip',40)}Skip objects</button>`:''}</div></div>`}
function camHud(){
 if(S.hudOff)return `<div class="hud off glass" data-act="noop"><b>${S.pct}%</b><button class="ibtn" data-act="hud" aria-label="Show the side panel">${ic('left',30)}</button></div>`;
 return `<div class="hud glass" data-act="noop"><button class="ibtn hb" data-act="hud" aria-label="Hide the side panel">${ic('right',30)}</button>${ring()}<div class="hr">${tIc('nozzle',44,S.nozzle)}${sr('Nozzle')}<b>${deg(S.nozzle[0])}</b>${tAr(S.nozzle)}</div><div class="hr">${tIc('heat',44,S.bed)}${sr('Bed')}<b>${deg(S.bed[0])}</b>${tAr(S.bed)}</div></div>`}
function camera(){
 const o=S.overlays,run=S.mode==='paused'||S.mode==='runout';
 return `<div class="cam" data-act="ovt">${camBox('full')}${o?`<div class="ov t"><div class="glass row" style="flex:1;height:96px;padding:0 12px;gap:20px"><button class="ibtn" style="background:transparent" data-act="back">${ic('left',44)}</button><div style="font-size:40px;font-weight:700">Live camera</div><span class="sp"></span><div class="stat" style="font-size:30px"><span class="dot"></span>${S.conn==='ok'?'Online':'Offline'}</div></div>${lampBtn()}${helpBtn()}</div>
 ${camHud()}<div class="ov b"><div class="glass row" style="flex:1;height:112px;padding:0 20px 0 36px;gap:24px"><div class="grow"><div style="font-size:34px;margin-bottom:12px">${busy()?esc(jn())+' · '+S.pct+'%':'Idle'}</div><div class="pbar"><i style="width:${S.pct}%"></i></div></div>${busy()?`<button class="ibtn" style="background:rgba(255,255,255,.12)" data-act="${run?'resume':'ask'}" data-v="pause">${ic(run?'play':'pause',44)}</button>`:''}<button class="ibtn" style="background:rgba(255,255,255,.12)" data-act="camfs" aria-label="Full screen">${ic('expand',44)}</button><button class="ibtn" style="background:rgba(255,255,255,.12)" data-act="ovt" aria-label="Hide the controls">${ic('eye',44)}</button></div></div>`:''}</div>`}
function filaments(){
 if(!AMS.length&&!(EXT&&((EXT.type&&EXT.type!=='Empty')||EXT.active)))return `<div class="scr">${sub('Filaments',onl())}<div class="nocam" style="position:static;flex:1;color:var(--dim)">${pose('filaments',200,'bob')}<div>No AMS found.<br>Filament shows here when the printer reports one.</div></div></div>`;
 const hum=(AMS.find(a=>a.h)||{}).h||0;
 const card=(a,label,i)=>{const empty=!a.t||a.t==='Empty';const low=!empty&&a.r>=0&&a.r<=12;const inner=`${low?'<span class="badge">Low</span>':a.act&&!empty?'<span class="badge use">In use</span>':''}${spoolSvg(a.c,empty)}<span class="lbl">${label}</span><span class="nm"${empty?' style="color:var(--dim)"':''}>${empty?'Empty':esc(a.t)}</span>${empty?'':`${a.r>=0?`<div class="mini"><i style="width:${a.r}%;${low?'background:var(--err)':''}"></i></div>`:''}${a.r>=0?`<span class="lbl">${a.r}% left</span>`:''}`}`;
  const tb=tipsOn()&&tipSpool(a)?`<button class="btn sm tipbtn" data-act="tip" data-v="spool${i<0?'x':i}">Print tips</button>`:'';
  return `<div class="slotc">${i>=0?`<button class="slot ${S.sel===i?'sel':''}" data-act="slot" data-v="${i}">${inner}</button>`:`<div class="slot">${inner}</div>`}${tb}</div>`};
 const extOn=EXT&&((EXT.type&&EXT.type!=='Empty')||EXT.active); // the external spool is a card only when something is loaded or it is in use
 const ext=extOn?[{t:EXT.type||'Empty',c:safeColor(EXT.color),r:EXT.remain==null?-1:EXT.remain,act:!!EXT.active}]:[];
 return `<div class="scr">${sub('Filaments',onl())}${hum&&hum<=2?`<div class="row" style="flex:none;align-items:center"><span class="hum wet">${ic('drop',30)}Humid</span></div>`:''}<div class="slots${AMS.length+ext.length>5?' many':''}">${AMS.map((a,i)=>card(a,'Slot '+(i+1),i)).join('')}${ext.map(a=>card(a,'External',-1)).join('')}</div></div>`}
function controls(){
 const d=S.draft||{n:S.nozzle[1],b:S.bed[1],f:S.fan,s:S.speed};
 const chg=d.n!==S.nozzle[1]||d.b!==S.bed[1]||d.f!==S.fan||d.s!==S.speed;
 const pn=(k,t,i,cur,arr)=>`<div class="card ct"><div class="ch">${tIc(i,40,arr)}<span class="lbl">${t}</span></div><div class="cn">${deg(cur)}${tAr(arr)}</div><div class="lbl">Target ${deg(d[k])}</div><div class="row" style="gap:16px;margin-top:auto"><button class="btn f1" data-act="step" data-k="${k}" data-v="-5">${ic('minus',40)}</button><button class="btn f1" data-act="step" data-k="${k}" data-v="5">${ic('plus',40)}</button></div></div>`;
 const sp=d.s>=1&&d.s<=4?d.s:2;
 return `<div class="scr ctl">${sub('Device control',`<button class="btn sm" data-act="tab" data-v="settings">More${ic('right',34)}</button>`)}
 <div class="cgrid">${pn('n','Nozzle','nozzle',S.nozzle[0],S.nozzle)}${pn('b','Heatbed','heat',S.bed[0],S.bed)}
 <div class="card ct"><div class="ch">${ic('fan',40)}<span class="lbl">Fan</span></div><div class="cn" data-fl>${d.f}%</div><input type="range" min="0" max="100" step="10" value="${d.f}" data-fan style="margin-top:auto"></div>
 <div class="card cs"><span class="lbl">Speed</span><div class="row" style="flex-wrap:nowrap;gap:10px;justify-content:space-between"><button class="btn sm" data-act="spd" data-v="${Math.max(1,sp-1)}" style="min-width:72px;padding:0">${ic('left',34)}</button><b style="font-size:32px">${SPEEDS[sp-1]}</b><button class="btn sm" data-act="spd" data-v="${Math.min(4,sp+1)}" style="min-width:72px;padding:0">${ic('right',34)}</button></div></div>
 <button class="card cs" data-act="light" aria-pressed="${S.light?'true':'false'}" style="text-align:left"><span class="lbl">Light</span><div class="row" style="flex-wrap:nowrap;justify-content:space-between"><b style="font-size:40px">${S.light?'On':'Off'}</b><span class="tg ${S.light?'on':''}"></span></div></button>
 <button class="card cs" data-act="go" data-v="move" style="text-align:left"><span class="lbl">Motion</span><div class="row" style="flex-wrap:nowrap;justify-content:space-between;font-size:30px"><b>${ic('move',34)} Move &amp; extrude</b>${ic('right',34)}</div></button></div>
 <div class="row" style="gap:20px"><button class="btn sm ${d.n===215&&d.b===60?'sel':''}" data-act="pre" data-v="pla">PLA</button><button class="btn sm ${d.n===250&&d.b===70?'sel':''}" data-act="pre" data-v="petg">PETG</button><button class="btn sm" data-act="pre" data-v="cool">Cooldown</button><span class="sp"></span><button class="btn sm pri" data-act="apply" ${chg?'':'disabled'}>Apply changes</button></div></div>`}
function joinScr(){return `<div class="scr" style="align-items:center;justify-content:center">${helpFab()}<div class="pinwrap"><div class="pintxt">${brand()}<div class="big2">Approve this screen</div><div class="dim" style="font-size:30px;margin-top:8px;line-height:1.35">On a screen that is already signed in, open Settings, then Signed-in screens, and tap Approve.</div><div class="pcode">${esc(S.join.code)}</div><div class="dim" style="font-size:28px">Check that the code matches.</div><div class="retry" style="margin-top:22px">Waiting<span class="dots"><i></i><i></i><i></i></span></div></div><div style="display:flex;flex-direction:column;gap:20px;min-width:300px"><button class="btn" data-act="canceljoin">Cancel</button></div></div></div>`}
// The clock screen (the mock's frames 10 to 12): one block of clock, status, time left, percentage, bar and safety line that moves as a group
// each minute along a slow loop (nothing stays put). An alert fills the whole screen orange or red and pulses. A touch wakes straight to the app.
function saverScr(){
 if(S.sstage==='off')return `<div class="scr saver off"></div>`;
 const d=new Date(),hm=S.clock24?d.toLocaleTimeString([],{hour:'2-digit',minute:'2-digit',hour12:false}):d.toLocaleTimeString([],{hour:'numeric',minute:'2-digit',hour12:true});
 const live=['printing','paused','heating'].includes(S.mode),rm=live?rem():0;
 const o=psSaver({band:S.band,mode:S.mode,conn:S.conn,pct:S.pct,remMin:rm,readyBy:rm?eta().replace('Done at ',''):'',now:Date.now()/1000,endedAt:S.endedAt,bed:S.bed,nozzle:S.nozzle,stage:S.stage,ai:live?psAi(S.watch,Date.now()/1000):null,units:S.units});
 const cw=PT?HS.PW:HS.W,ch=PT?HS.PH:HS.H,pos=hsSaverPos(Math.floor(Date.now()/60000),cw,ch,HS_SV.W,HS_SV.H);
 const hot=S.band===2;
 return `<div class="hs sv ${o.level}${o.kind==='offline'?'':' k-'+o.kind}" style="--dim:${{1:.65,2:.85,3:1}[dimClamp(S.dimLv)]}"><div class="hcv">${hsFarHtml(o,{clock:hm,doneAt:live&&rm?eta():'',n:Math.floor(Date.now()/60000)})}</div></div>`}
// ---------- the saver stages: full, dim (a clock that roams), off ----------
const aiBad=()=>{const a=psAi(S.watch,Date.now()/1000);return !!(a&&(a.k==='possible'||a.k==='failing'))};
const anyAlert=()=>S.alerts.length>0||aiBad()||['runout','lowfil','failed'].includes(S.mode)||S.sheet==='qprompt';
const keepDim=()=>busy()||S.alerts.length>0||!!(psAi(S.watch,Date.now()/1000)&&['possible','failing'].includes(psAi(S.watch,Date.now()/1000).k))||S.mode==='failed'||S.sheet==='qprompt';
function setStage(next){
 const was=S.sstage;if(next===was)return;S.sstage=next;
 if(next==='full'){S.saver=false;S.off=false;wake();paddyGesture.notifyWake()}
 else{
  if(was==='full')S.saverAt=Date.now();
  S.saver=true;S.off=next==='off';
  if(S.off){try{if(wl){wl.release();wl=null}}catch(e){}}else if(was==='off')wake();
 }
 render();
}
// Something that needs a person woke the screen: the saver goes away without a touch.
function wakeScreen(){S.lastTouch=Date.now();if(S.saver)setStage('full');paddyGesture.notifyWake()}
// Timed dialogs close themselves after a quiet spell and show a thin bar with the seconds left.
// The plate question, a failed card and a runout never close by themselves.
function dialogNow(){
 if(S.sheet==='alerts'&&S.al)return 'alert';
 if(S.sheet==='stop'||S.sheet==='confirm')return 'sheet';
 return '';
}
let dlgKind='',dlgAt=0;
function dialogTick(){
 let k=S.saver?'':dialogNow();
 if(k!==dlgKind){dlgKind=k;dlgAt=Date.now()}
 let el=document.getElementById('dlgto');
 if(!k){if(el)el.style.display='none';return}
 const now=Date.now(),quiet=Math.min(now-dlgAt,now-S.lastTouch),left=dialogLeft(k,quiet);
 if(left<=0){dlgKind='';if(el)el.style.display='none';if(k==='alert')alAct(S.al&&S.al.intent==='print'?'no':'cancel').then(render);else if(k==='sheet')act('close');else act('done');return}
 if(!el){el=document.createElement('div');el.id='dlgto';el.className='dlgto';el.innerHTML='<span></span><i><b></b></i>';document.body.appendChild(el)}
 el.style.display='';el.className='dlgto '+k;el.firstChild.textContent='Closes in '+left+' s';el.querySelector('b').style.width=dialogPct(k,quiet)+'%'}
function screenTick(){
 if(!S.authed||S.clean>Date.now())return;
 dialogTick();
 const blocked=!S.saver&&saverHeld(S.screen==='camera',!!(S.sheet||S.confirm),S.screen==='help'||!!S.helpOpen,anyAlert(),!!(document.activeElement&&/^(INPUT|TEXTAREA)$/.test(document.activeElement.tagName)));
 let st=stageFor(saverDelayMin(idleClamp(S.idleMin),busy()),S.offMin,Date.now()-S.lastTouch,blocked,keepDim());
 if(S.saver&&st==='full')st='dim'; // only a touch ends the saver
 setStage(st);
 if(S.sstage==='dim')render();
}
function loginScr(){
 if(S.join)return joinScr();
 const dots=Array.from({length:Math.max(6,S.pin.length)},(_,i)=>`<i class="${i<S.pin.length?'on':i===S.pin.length?'cur':''}"></i>`).join('');
 const keys=[1,2,3,4,5,6,7,8,9].map(n=>`<button class="btn" data-act="pin" data-v="${n}">${n}</button>`).join('')+`<button class="btn" data-act="pinx">${ic('left',40)}</button><button class="btn" data-act="pin" data-v="0">0</button><button class="btn pri" data-act="pingo" ${S.pin.length<6?'disabled':''}>${ic('check',40)}</button>`;
 return `<div class="scr" style="align-items:center;justify-content:center">${helpFab()}<div class="pinwrap"><div class="pintxt">${brand()}<div class="big2">Enter your PIN</div><div class="dim" style="font-size:30px;margin-top:8px">The PIN you were shown when Paddy first started.</div><div class="pdots">${dots}</div><div class="pinerr">${esc(S.pinErr)}</div><button class="btn out" style="margin-top:6px" data-act="askjoin">Ask a signed-in screen</button></div><div class="pad">${keys}</div></div></div>`}
function notices(){return `<div class="scr">${sub('Printer notices')}<div class="list">${S.alerts.map(a=>`<div class="li" style="height:auto;min-height:92px;padding:14px 26px;gap:18px;align-items:flex-start"><span style="color:var(--warn);margin-top:4px">${ic('warn',40)}</span><div class="grow"><div style="font-size:32px;line-height:1.3">${esc(a.text)}</div><div class="lbl">Code ${esc(a.code)}</div></div></div>`).join('')||empty('No notices.','ready')}</div></div>`}
const money=x=>(S.cfg.currency||(S.region&&S.region.currency)||'$')+x.toFixed(2);
const durStr=sec=>{const m=Math.round(sec/60);return m<60?m+' min':Math.floor(m/60)+' h '+String(m%60).padStart(2,'0')+' m'};
const adjSecs=sec=>learnOk(sec/60)&&sec>=1200?Math.round(sec*S.hist.ratio):sec;
function cost(plate){const c=S.cfg,out=[];if(c.pricePerKg>0&&plate.grams>0)out.push('Filament '+money(plate.grams*c.pricePerKg/1000));if(c.kwhPrice>0&&plate.seconds>0)out.push('Power '+money(adjSecs(plate.seconds)/3600*c.watts/1000*c.kwhPrice));return out.join(' · ')}
const dot=c=>`<i class="cdot" style="background:${esc(c||'#888')}"></i>`;
function thumb(name,plate,cls=''){return `<img class="thumb ${cls}" loading="lazy" src="/api/library/thumb?name=${encodeURIComponent(name)}&plate=${plate||1}" alt="">`}
const PGS={};
const pgOf=(k,n,per)=>{const pages=Math.max(1,Math.ceil(n/per)),p=Math.min(PGS[k]||0,pages-1);PGS[k]=p;return {p,pages,from:p*per,to:p*per+per}};
const pager=(g,k)=>g.pages<2?'':`<span class="pager"><button class="ibtn sm" data-act="pg" data-k="${k}" data-v="-1" ${g.p?'':'disabled'}>${ic('left',34)}</button><span>${g.p+1} / ${g.pages}</span><button class="ibtn sm" data-act="pg" data-k="${k}" data-v="1" ${g.p<g.pages-1?'':'disabled'}>${ic('right',34)}</button></span>`;
function library(){
 const tabs=`<div class="tabsrow"><div class="seg" style="gap:12px">${[['library','Library'],['printer','On the printer']].map(t=>`<button class="btn sm ${S.libTab===t[0]?'sel':''}" data-act="libtab" data-v="${t[0]}">${t[1]}</button>`).join('')}</div><span class="sp"></span><button class="btn sm" data-act="fetchopen">${ic('download',30)}Paste a link</button><button class="btn sm" data-act="go" data-v="find">${ic('print',30)}Find something to print</button></div>`;
 let body;const gp=pgOf('pf',S.pf?S.pf.length:0,PT?9:4),gl=pgOf('lib',S.lib?S.lib.length:0,PT?8:6);
 if(S.libTab==='library'){
  const l=S.lib;
  if(!l)body='<div class="lbl">Loading...</div>';else if(!l.length)body=gEmpty();else body=`<div class="pgrid">${l.slice(gl.from,gl.to).map(f=>{const p=f.plates&&f.plates[0];return `<button class="ph file" data-act="openfile" data-v="${esc(f.name)}">${p?thumb(f.name,p.index):`<span class="nopic">${ic('file',56)}<small>Not sliced. Export it as .gcode.3mf.</small></span>`}<span class="cap"><b>${esc(f.name.replace(/\.gcode\.3mf$|\.3mf$/i,''))}</b><small>${f.error?'Not sliced':p?durStr(adjSecs(p.seconds))+' · '+Math.round(p.grams)+' g'+(f.plates.length>1?' · '+f.plates.length+' plates':''):''}</small></span></button>`}).join('')||empty('No files yet. Tap Upload and choose a .gcode.3mf file from Bambu Studio.')}</div>`;
 }else{
  const l=S.pf;
  body=!l?'<div class="lbl">Loading...</div>':!l.length?gEmpty():`<div class="list" style="gap:12px">${l.slice(gp.from,gp.to).map(f=>`<div class="li" style="height:auto;min-height:84px;padding:10px 26px;gap:16px"><div class="grow" style="min-width:0"><b style="display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(f.name)}</b><div class="lbl">${Math.round(f.size/1048576*10)/10} MB</div></div><button class="btn sm pri" data-act="pfstart" data-v="${esc(f.path)}">Print</button></div>`).join('')||`<div class="lbl">${esc(S.pfErr||'No .3mf files on the printer.')}</div>`}</div>`;
 }
 return `<div class="scr" style="gap:14px">${sub('Print',S.libTab==='library'?pager(gl,'lib')+`<button class="btn sm pri" data-act="pickfile">${ic('upload',34)}Upload</button>`:pager(gp,'pf'))}${gBar()}${tabs}${body}<input id="up" type="file" accept=".3mf" hidden></div>`}
function fileDetail(){
 const f=S.fs;if(!f)return `<div class="scr">${sub('Print')}<div class="lbl">Loading...</div></div>`;
 const item=(S.lib||[]).find(x=>x.name===f.name);if(!item||!item.plates||!item.plates.length)return `<div class="scr">${sub('Print')}<div class="lbl">${esc(item&&item.error||'That file is not in the library.')}</div></div>`;
 const plate=item.plates.find(p=>p.index===f.plate)||item.plates[0];
 const trays=AMS;
 const maps=plate.filaments.map((fl,i)=>`<div class="row" style="gap:12px;flex-wrap:nowrap;align-items:center">${dot(fl.color)}<span class="fmt">${esc(fl.type||'?')} · ${Math.round(fl.usedG)} g</span><div class="seg" style="gap:8px;flex-wrap:wrap;margin-left:auto">${trays.map((t,k)=>`<button class="btn sm ${f.useAms&&f.ams[i]===k?'sel':''}" style="padding:0 16px" data-act="fsmap" data-k="${i}" data-v="${k}">${dot(t.c)}${k+1}</button>`).join('')}${plate.filaments.length===1?`<button class="btn sm ${!f.useAms?'sel':''}" style="padding:0 16px" data-act="fsmap" data-k="${i}" data-v="ext">Spool holder</button>`:''}</div></div>`).join('');
 const opt=(k,l)=>`<button class="btn sm ${f.opts[k]?'sel':''}" data-act="fsopt" data-v="${k}">${l}</button>`;
 const platesel=item.plates.length>1?`<div class="seg" style="gap:8px">${item.plates.map(p=>`<button class="btn sm ${p.index===plate.index?'sel':''}" data-act="fsplate" data-v="${p.index}">Plate ${p.index}</button>`).join('')}</div>`:'';
 return `<div class="scr" style="gap:12px">${sub(esc(f.name.replace(/\.gcode\.3mf$|\.3mf$/i,'')))}${gBar()}<div class="row fd" style="gap:22px;flex-wrap:nowrap;align-items:flex-start;flex:1;min-height:0"><div class="fdl">${plate.hasThumb?thumb(f.name,plate.index,'big'):''}</div><div class="col grow" style="gap:10px;min-width:0"><div style="font-size:36px;font-weight:700">${durStr(adjSecs(plate.seconds))} <span class="dim" style="font-size:28px;font-weight:500">· ${Math.round(plate.grams)} g</span></div>${cost(plate)?`<div class="lbl">${esc(cost(plate))}</div>`:''}${platesel}<div class="col" style="gap:8px">${maps}</div>${(ckLoad(),ckRow())}<div class="row" style="gap:8px;flex-wrap:wrap">${opt('bedLeveling','Level bed')}${opt('flowCali','Flow cal.')}${opt('vibrationCali','Vibration')}${opt('timelapse','Timelapse')}</div></div></div><div class="row" style="gap:14px;flex-wrap:nowrap"><button class="btn pri f2" data-act="fsstart">${ic('play',34)}Start print</button><button class="btn f1" data-act="fsqueue">Queue</button><button class="btn f1" data-act="fssched">${ic('clock2',34)}Schedule</button><button class="btn dng" style="flex:none" data-act="fsdel">${ic('x',34)}</button></div></div>`}
function queueScr(){
 const q=S.queue;if(!q)return `<div class="scr">${sub('Queue')}<div class="lbl">Loading...</div></div>`;
 const gq=pgOf('q',q.items.length,PT?8:4);
 const rows=q.items.slice(gq.from,gq.to).map(it=>`<div class="li" style="height:auto;min-height:88px;padding:10px 26px;gap:14px"><div class="grow" style="min-width:0"><b style="display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(it.req.name.replace(/\.gcode\.3mf$|\.3mf$/i,''))}</b><div class="lbl">${it.startAt?'Starts '+new Date(it.startAt*1000).toLocaleString([],{weekday:'short',hour:'numeric',minute:'2-digit',hour12:!S.clock24}):'Waiting'}${it.addedBy?' · '+esc(it.addedBy):''}</div></div><button class="btn sm pri" data-act="qstart" data-v="${it.id}">Start</button><button class="btn sm" data-act="qremove" data-v="${it.id}">${ic('x',30)}</button></div>`).join('');
 return `<div class="scr" style="gap:12px">${sub('Queue',pager(gq,'q'))}<div class="list" style="gap:12px">${rows||empty('Nothing waiting. Open a file in the library and tap Queue.')}</div><div class="lbl">Nothing starts by itself. Paddy asks if the plate is clear.</div></div>`}
function costsScr(){
 const c=S.cfg;
 const stp=(label,val,k,d,fmtv)=>`<div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">${label}</span><div class="seg"><button class="btn sm" data-act="cfg" data-k="${k}" data-v="${-d}">${ic('minus',32)}</button><b class="hrs">${fmtv(val)}</b><button class="btn sm" data-act="cfg" data-k="${k}" data-v="${d}">${ic('plus',32)}</button></div></div></div>`;
 return `<div class="scr" style="gap:12px">${sub('Costs & timelapse')}${stp('Filament per kg',c.pricePerKg,'pricePerKg',1,v=>v?money(v):'Off')}${stp('Power per kWh',c.kwhPrice,'kwhPrice',0.01,v=>v?money(v):'Off')}${stp('Printer watts',c.watts,'watts',10,v=>v+' W')}<div class="row hv" style="gap:14px;flex-wrap:nowrap"><div class="card grow"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">Currency</span>${seg('cur',c.currency,[['$','$'],['€','€'],['£','£']])}</div></div><div class="card grow"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">Timelapse</span>${tog('tlon',c.timelapse)}</div></div></div><div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">Turn the light off after (no printing)</span>${seg('lightoff',c.lightOff?c.lightOffMin:0,[[1,'1 min'],[5,'5 min'],[10,'10 min'],[15,'15 min'],[30,'30 min'],[0,'Never']])}</div><div class="lbl" style="margin-top:6px">Paddy cannot see motion inside the printer, so it counts the time since the printer stopped printing, heating or moving the toolhead.</div></div><div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">Time zone</span>${(()=>{let l=[];try{l=Intl.supportedValuesOf('timeZone')}catch(e){}if(!l.length)l=['America/New_York','America/Chicago','America/Denver','America/Los_Angeles','Europe/London','Europe/Paris','Europe/Berlin','Asia/Tokyo','Australia/Sydney','UTC'];const cur=c.zone||'';return `<select id="zonesel" class="btn sm"><option value="" ${cur?'':'selected'}>Automatic${c.zoneHint?' ('+esc(c.zoneHint)+')':''}</option>${l.map(z=>`<option ${z===cur?'selected':''}>${esc(z)}</option>`).join('')}</select>`})()}</div></div></div>`}
const mb=n=>n>=1073741824?(n/1073741824).toFixed(1)+' GB':Math.max(1,Math.round(n/1048576))+' MB';
const vidName=n=>n.replace(/\.(mp4|avi)$/i,'').replace(/^video_/,'').replace(/_/g,' ').replace(/-/g,(m,i,t)=>m);
function tlsetScr(){
 const c=S.cfg;if(!c)return `<div class="scr">${sub('Video settings')}<div class="lbl">Loading...</div></div>`;
 const row=(l,r)=>`<div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">${l}</span>${r}</div></div>`;
 return `<div class="scr" style="gap:12px">${sub('Video settings')}${row('Download printer videos',tog('tlfetch',c.tlFetch))}${row('Delete the printer\'s copy',tog('tldelp',c.tlDeleteOnPrn))}${row('Keep videos for',seg('tlkeep',c.tlKeepDays,[[7,'7 days'],[30,'30 days'],[90,'90 days'],[0,'Forever']]))}${row('Size limit',seg('tlcap',c.tlMaxMB,[[2048,'2 GB'],[10240,'10 GB'],[51200,'50 GB'],[0,'None']]))}<div class="lbl">Old videos are removed once a day and after each download. The printer's own copy is only deleted if you turn that on.</div></div>`}
function timelapseScr(){
 const l=S.tls;if(!l)return `<div class="scr">${sub('Timelapse')}<div class="lbl">Loading...</div></div>`;
 const tab=S.tltab||'pics',tabs=seg('tltab',tab,[['pics','Pictures'],['vids','Printer videos']]);
 if(tab==='vids'){
  const d=S.tlv||{videos:[],status:{state:'idle',message:'Loading...'}},st=d.status||{},vs=d.videos||[];
  const g=pgOf('tv',vs.length,PT?6:4);
  const bad=st.state==='nosd'||st.state==='error'||st.state==='off';
  return `<div class="scr" style="gap:12px">${sub('Timelapse',pager(g,'tv'))}<div class="row" style="gap:14px;flex-wrap:nowrap;flex:none">${tabs}<span class="sp"></span><button class="btn sm" data-act="go" data-v="tlset">${ic('gear',32)}Settings</button><button class="btn sm" data-act="tlsync">${ic('refresh',32)}Fetch now</button></div><div class="tlst ${bad?'bad':''}">${esc(st.message||'')}${d.fetch?'':' Automatic download is off. Turn it on in Settings.'}</div><div class="col" style="gap:10px">${vs.slice(g.from,g.to).map(v=>`<div class="card row tlv" style="flex-wrap:nowrap;gap:14px;padding:12px 18px"><div class="grow" style="min-width:0"><div style="font-size:32px;font-weight:600;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">${esc(vidName(v.name))}</div><div class="lbl">${mb(v.size)} · saved ${new Date(v.when).toLocaleDateString()}</div></div><button class="btn sm pri" data-act="tlvplay" data-v="${esc(v.name)}">${ic('play',32)}Play</button><a class="btn sm" href="/api/timelapse/video?name=${encodeURIComponent(v.name)}&dl=1" download>${ic('download',32)}Save</a><button class="btn sm dng" data-act="tlvdel" data-v="${esc(v.name)}" aria-label="Delete">${ic('x',32)}</button></div>`).join('')||empty('No saved videos yet. They appear here after a print ends.')}</div></div>`;
 }
 const g=pgOf('tl',l.length,PT?8:6);
 return `<div class="scr">${sub('Timelapse',pager(g,'tl'))}<div class="row" style="flex:none">${tabs}</div><div class="pgrid">${l.slice(g.from,g.to).map(t=>`<button class="ph" data-act="tlplay" data-v="${esc(t.id)}"><img src="/api/timelapse/thumb?id=${encodeURIComponent(t.id)}&n=0" alt=""><span>${esc(t.name.replace(/-/g,' '))}${t.live?' (recording)':''}<small>${t.frames} pictures</small></span></button>`).join('')||empty('No timelapses yet. Turn on Record timelapses in Costs &amp; timelapse.','camera')}</div></div>`}
function objectsScr(){
 const o=S.objs;if(!o)return `<div class="scr">${sub('Skip objects')}<div class="lbl">Loading...</div></div>`;
 if(!o.found)return `<div class="scr">${sub('Skip objects')}<div class="lbl" style="font-size:32px;line-height:1.4">Paddy does not have this print's file, so it cannot show what is on the plate. Add the file to the library (Settings, Print) before you start a print to skip objects.</div></div>`;
 const boxes=o.objects.filter(x=>x.bbox).map(x=>{const [a,b,c2,d]=x.bbox,sel=S.objSel.includes(x.id);return `<g data-act="objtoggle" data-v="${x.id}" style="cursor:pointer"><rect x="${a}" y="${b}" width="${c2-a}" height="${d-b}" fill="${x.skipped?'rgba(255,93,82,.45)':sel?'rgba(246,183,60,.5)':'rgba(31,116,255,.18)'}" stroke="${x.skipped?'#ff5d52':sel?'#f6b73c':'#1f74ff'}" stroke-width="3"/>${x.skipped?`<path d="M${a} ${b}L${c2} ${d}M${c2} ${b}L${a} ${d}" stroke="#ff5d52" stroke-width="4"/>`:''}</g>`}).join('');
 const list=o.objects.map(x=>`<button class="btn ${x.skipped?'dng':S.objSel.includes(x.id)?'sel':''}" style="justify-content:flex-start;height:72px;font-size:30px;padding:0 22px" data-act="objtoggle" data-v="${x.id}" ${x.skipped?'disabled':''}>${esc(x.name||('Object '+x.id))}${x.skipped?' (skipped)':''}</button>`).join('');
 return `<div class="scr" style="gap:12px">${sub('Skip objects')}<div class="row objrow" style="gap:22px;flex-wrap:nowrap;flex:1;min-height:0;align-items:flex-start"><div class="objpic">${thumb(o.name,o.plate,'big')}<svg viewBox="0 0 ${o.imageW||512} ${o.imageH||384}" preserveAspectRatio="xMidYMid meet">${boxes}</svg></div><div class="col grow objlist" style="gap:8px;min-width:0">${list}</div></div><button class="btn dng" ${S.objSel.length?'':'disabled'} data-act="objskip" style="flex:none">${ic('skip',34)}Skip ${S.objSel.length||''} selected</button></div>`}
function activity(){
 const l=S.audit;if(!l)return `<div class="scr">${sub('Activity')}<div class="lbl">Loading...</div></div>`;
 const g=pgOf('act',l.length,PT?10:5);
 return `<div class="scr">${sub('Activity',pager(g,'act'))}<div class="list" style="gap:12px">${l.slice(g.from,g.to).map(e=>`<div class="li" style="height:auto;min-height:84px;padding:10px 26px"><div class="grow"><b>${esc(e.who)}</b> ${esc(e.what)}<div class="lbl">${ago(e.at)}</div></div></div>`).join('')||empty('Nothing yet. Pauses, stops and other changes show up here.')}</div></div>`}
const snapDate=w=>{const m=/^(\d{4})(\d\d)(\d\d)-(\d\d)(\d\d)(\d\d)$/.exec(w||'');return m?new Date(+m[1],+m[2]-1,+m[3],+m[4],+m[5],+m[6]):new Date()};
function photos(){
 const l=S.snaps;if(!l)return `<div class="scr">${sub('Photos')}<div class="lbl">Loading...</div></div>`;
 const word={done:'finished',failed:'failed',runout:'ran out of filament'};
 const g=pgOf('ph',l.length,PT?8:6);
 return `<div class="scr">${sub('Photos',pager(g,'ph'))}<div class="pgrid">${l.slice(g.from,g.to).map(p=>`<button class="ph" data-act="photo" data-v="${esc(p.name)}"><img src="/api/snapshots/get?name=${encodeURIComponent(p.name)}" alt=""><span>${esc((p.job||'Print').replace(/-/g,' '))} ${word[p.label]||p.label}<small>${ago(snapDate(p.when))}</small></span></button>`).join('')||empty('No photos yet. Paddy takes one when a print finishes or fails.','camera')}</div></div>`}
function cleanScr(){const left=Math.max(0,Math.ceil((S.clean-Date.now())/1000));return `<div class="scr" style="align-items:center;justify-content:center;text-align:center"><div class="big2">Cleaning mode</div><div class="cnt">${left}</div><div class="dim" style="font-size:34px">Touch is off. Wipe the screen.</div></div>`}
function devices(){
 const pend=S.pend.map(p=>`<div class="li" style="height:auto;min-height:92px;padding:14px 30px;gap:18px;background:var(--warnbg)"><div class="grow"><b>${esc(p.name)} wants to join</b><div class="lbl">Code <b style="color:var(--text);font-size:38px;letter-spacing:4px">${esc(p.code)}</b> · from ${esc(p.ip)}</div></div><button class="btn sm" data-act="deny" data-v="${p.id}">Deny</button><button class="btn sm" data-act="approve" data-v="${p.id}" data-k="view">View only</button><button class="btn sm pri" data-act="approve" data-v="${p.id}" data-k="control">Approve</button></div>`).join('');
 return `<div class="scr">${sub('Signed-in screens')}<div class="list">${pend}${(S.devs||[]).map(d=>`<div class="li" style="height:auto;min-height:92px;padding:14px 30px;gap:18px"><div class="grow"><b>${esc(d.name)}</b>${d.current?' <span class="pill" style="margin:0 0 0 10px;font-size:24px;padding:4px 14px">This screen</span>':''}<div class="lbl">${d.role==='view'?'View only · ':''}Last used ${ago(d.lastSeen)}</div></div>${d.current||S.role!=='control'?'':`<button class="btn sm" data-act="setrole" data-v="${d.id}" data-k="${d.role==='view'?'control':'view'}">${d.role==='view'?'Give control':'View only'}</button>`}<button class="btn sm ${d.current?'':'dng'}" data-act="rmdev" data-v="${d.id}" data-k="${d.current?1:0}">${d.current?'Sign out':'Remove'}</button></div>`).join('')||'<div class="lbl">Loading...</div>'}</div></div>`}
// The bottom tab bar on the three root screens: Models (find and print), Devices (home), Me (everything else). Same as the Tab5.
function tabBar(){
 return '';
 const home=S.screen==='home'&&!['lowfil','runout','done','failed'].includes(S.mode);
 if(S.authed===false||!(home||S.screen==='settings'||S.screen==='find'))return '';
 const on=home?'home':S.screen;
 return `<nav class="tabs">${[['find','dir','Models'],['home','home','Devices'],['settings','gear','Me']].map(t=>`<button class="${t[0]===on?'on':''}" data-act="tab" data-v="${t[0]}">${ic(t[1],34)}${t[2]}</button>`).join('')}</nav>`}
function settings(){
 const rows=[['help','Help','help'],['download','Find something to print','find'],['net','Model sites','sites'],['printer','Device control','controls'],['move','Move & extrude','move'],['spool','Filaments','filaments'],['list','History','history'],['bell',S.alertsTo?'Alerts':'Alert people','alertppl'],['print','Print','library'],['list','Queue','queue'],['film','Timelapse','timelapse'],['coin','Costs & timelapse','costs'],['info','Print tips','tips'],['eye','AI Watch','watch'],['pulse','Health','health'],['info','About','about'],['pulse','Activity','activity'],['camera2','Photos','photos'],['sparkle','Clean screen','clean'],['wrench','Maintenance','maint'],['sound','Display','display'],['sound','Sounds & units','sounds'],['net','Printer & server'+(S.fwNew?' (update available)':''),'network']].concat(S.open?[]:[['lock','Signed-in screens'+(S.pend.length?' ('+S.pend.length+' waiting)':''),'devices']]);
 return `<div class="scr">${sub('Menu')}<div class="list grid">${rows.map(r=>`<button class="li" data-act="go" data-v="${r[2]}">${ic(r[0],44)}<span class="grow">${r[1]}</span>${ic('right',34)}</button>`).join('')}</div></div>`}
const seg=(act,cur,opts)=>`<div class="seg">${opts.map(o=>`<button class="btn sm ${String(cur)===String(o[0])?'sel':''}" data-act="${act}" data-v="${o[0]}">${o[1]}</button>`).join('')}</div>`;
const card=(label,ctl,note)=>`<div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:16px"><span style="font-size:34px">${label}</span>${ctl}</div>${note?`<div class="lbl" style="margin-top:10px">${note}</div>`:''}</div>`;
const tog=(act,on)=>`<button class="tg ${on?'on':''}" data-act="${act}"></button>`;
// "Wake when someone is near": the server keeps it and the Tab5 follows it. The camera, and every picture it sees, stay on the Tab5.
const PRES_OPTIN=`Uses the Tab5's front camera on the Tab5 only. Pictures are never saved or sent.`;
function learnCards(){const c=S.cfg;if(!c||c.learnedFinish===undefined)return '';if(!S.hist&&!S.histAsk){S.histAsk=1;loadHist()}const n=S.hist?S.hist.samples:0;
 return card('Use my learned finish times',tog('learned',c.learnedFinish),'Adjusts the printer\'s estimate by how long your prints really take.'+(n<5?` Needs 5 long finished prints (you have ${n}).`:''))}
async function loadRegion(){try{const r=await fetch('/api/region');if(r.ok){S.reg=await r.json();render()}}catch(e){}}
const saveRegion=()=>Promise.resolve(saveCfg()).then(loadRegion);
// Region and units: the server keeps them; the web app, the Tab5, the saver, the alerts and the messages all follow
function regionCards(){const c=S.cfg;if(!c||c.tempUnit===undefined)return '';
 if(!S.reg&&!S.regAsk){S.regAsk=1;loadRegion()}
 const r=S.reg;if(!r)return '';
 const g=r.resolved.region,rs=r.resolved;
 const where=g.code?`${esc(g.name)} (${g.source==='chosen'?'chosen by you':'detected from your '+esc(g.source)})`:'Not detected: Paddy uses metric units and a 24 hour clock until you pick a country.';
 const sel=`<select id="regionsel" class="btn sm"><option value="" ${c.region?'':'selected'}>Detect from the server</option>${r.countries.map(x=>`<option value="${esc(x.code)}" ${c.region===x.code?'selected':''}>${esc(x.name)}</option>`).join('')}</select>`;
 const auto=(v,label)=>v?label:'Auto';
 return card('Region',sel,'Region: '+where)+card('Temperature unit',seg('rtemp',c.tempUnit||'auto',[['auto','Auto ('+(rs.temp==='F'?'°F':'°C')+')'],['C','°C'],['F','°F']]),'Paddy treats under 40°C / 104°F as safe to reach in.')+card('Clock',seg('rclock',c.clock||'auto',[['auto','Auto ('+(rs.clock24?'24':'12')+' h)'],['12','12 h'],['24','24 h']]))+card('Date order',seg('rdate',c.dateOrder||'auto',[['auto','Auto ('+(rs.dateOrder==='mdy'?'month first':'day first')+')'],['mdy','Month first'],['dmy','Day first']]))+card('Show weights in ounces',tog('rwoz',!!c.weightOz),'Lengths stay in millimeters and filament in grams, the printing standard. Cost estimates use '+esc(rs.currency)+' unless you set a currency under Costs.')}
function mwCards(){const c=S.cfg;if(!c||c.mwPics===undefined)return ''; // the server keeps it; it applies to every screen, the Tab5 included
 return card('Look up pictures on MakerWorld',tog('mwpics',c.mwPics),'A print file with no picture of its own, from a MakerWorld model, gets that model\'s cover picture. Paddy asks Bambu\'s public design service once per model and keeps the picture. It sends no account and no cookie. Off: Paddy never contacts it, and draws a picture from the file instead.')}
function presenceCards(){const c=S.cfg;if(!c||c.presenceLevel===undefined)return ''; // only once the server's own settings are in: saving posts them all back
 return card('Wake the Tab5 when someone is near',tog('presence',c.presence),`${PRES_OPTIN} This applies to the Tab5. It changes nothing on this screen.`)+(c.presence?card('Sensitivity',seg('preslv',c.presenceLevel||2,[[1,'Low'],[2,'Medium'],[3,'High']]),'Low needs a big change in front of the Tab5. High notices a wave of the hand.'):'')}
function ambientCards(){const c=S.cfg;if(!c||c.autoBright===undefined)return ''; // the Tab5's Auto appearance: the server keeps these, the Tab5 follows
 const pad=h=>String(h).padStart(2,'0')+':00',f=c.darkFrom??19,t=c.darkTo??7;
 const step=(k,l,v)=>`<span style="font-size:30px">${l}</span><div class="seg"><button class="btn sm" data-act="adh" data-k="${k}" data-v="-1">${ic('minus',34)}</button><b class="hrs">${pad(v)}</b><button class="btn sm" data-act="adh" data-k="${k}" data-v="1">${ic('plus',34)}</button></div>`;
 return card('Tab5 auto brightness',tog('autobright',c.autoBright),`When the Tab5's Theme is Auto, its backlight follows the room too, and its theme turns dark in a dark room. ${PRES_OPTIN} With Wake when someone is near off, it takes one short look about every 45 seconds, only while Theme is Auto. This applies to the Tab5. It changes nothing on this screen.`)
  +`<div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:16px"><span style="font-size:34px">Tab5 dark hours</span></div><div class="row hr" style="justify-content:space-between;flex-wrap:nowrap;gap:16px;margin-top:12px">${step('from','From',f)}${step('to','To',t)}</div><div class="lbl" style="margin-top:8px">The Tab5 is dark in this window when its Theme is Auto and its front camera cannot be used.</div></div>`}
function display(){const half=(label,ctl)=>`<div class="card grow"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">${label}</span>${ctl}</div></div>`;
 return `<div class="scr tight" style="gap:10px">${sub('Display')}${card('Theme',seg('theme',S.theme,[['dark','Dark'],['light','Light'],['auto','Auto']]),S.theme==='auto'?`Follows the room: dark in the Tab5 dark hours while its auto brightness is on, otherwise this device's own light or dark setting. Using ${eff()} now.`:'')}${card('Start the clock screen after',seg('idle',idleClamp(S.idleMin),[[1,'1 min'],[2,'2 min'],[5,'5 min'],[10,'10 min'],[15,'15 min'],[30,'30 min'],[0,'Never']]),'While a print runs it waits at least 10 minutes. It never starts over the camera, a message, help or an alert. The first touch wakes it and presses nothing.')}${card('Screen off after',seg('offmin',S.offMin,[[0,'Never'],[10,'10 min'],[30,'30 min'],[60,'60 min']]))}${card('Saver brightness',seg('dimlv',S.dimLv,[[1,'Low'],[2,'Medium'],[3,'High']]))}${regionCards()}${presenceCards()}${ambientCards()}${learnCards()}${mwCards()}<div class="row hv" style="gap:14px;flex-wrap:nowrap">${half('Glow by status',tog('tint',S.tint))}${half('Animations',tog('anim',S.anim))}</div><div class="lbl">A touch wakes the saver. During a print it stays dim and never goes black.</div></div>`}
function sounds(){const q=S.quiet,pad=h=>String(h).padStart(2,'0')+':00';
 const step=(k,l)=>`<span style="font-size:30px">${l}</span><div class="seg"><button class="btn sm" data-act="qh" data-k="${k}" data-v="-1">${ic('minus',34)}</button><b class="hrs">${pad(q[k])}</b><button class="btn sm" data-act="qh" data-k="${k}" data-v="1">${ic('plus',34)}</button></div>`;
 const quiet=`<div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:16px"><span style="font-size:34px">Quiet hours</span>${tog('quiet',q.on)}</div>${q.on?`<div class="row hr" style="justify-content:space-between;flex-wrap:nowrap;gap:16px;margin-top:12px">${step('from','From')}${step('to','To')}</div><div class="lbl" style="margin-top:8px">Only error tones play in this window.</div>`:''}</div>`;
 const half=(label,ctl)=>`<div class="card grow"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">${label}</span>${ctl}</div></div>`;
 return `<div class="scr tight" style="gap:12px">${sub('Sounds & units')}<div class="row hv" style="gap:14px;flex-wrap:nowrap">${half('Sounds',seg('sound',S.sound,[['off','Off'],['alerts','Alerts'],['all','All taps']]))}${half('Volume',seg('vol',S.vol,[['1','Low'],['2','Mid'],['3','High']]))}</div>${quiet}<div class="row hv" style="gap:14px;flex-wrap:nowrap">${half('Temperature',seg('units',S.uOv||'auto',[['auto','Auto'],['C','°C'],['F','°F']]))}${half('Clock',seg('clock',S.cOv===''?'auto':S.cOv==='1'?'24':'12',[['auto','Auto'],['12','12 h'],['24','24 h']]))}</div><div class="lbl">Off is mute. Alerts: every printer event. All taps: a tick on every button. Changing the volume plays a sample.</div></div>`}
function history(){
 const h=S.hist;if(!h)return `<div class="scr">${sub('History')}<div class="lbl">Loading...</div></div>`;
 const t=h.totals,fmtH=x=>x<10?x.toFixed(1)+' h':Math.round(x)+' h';
 const stat=(l,v)=>`<div class="card grow" style="text-align:center"><span class="lbl">${l}</span><div style="font-size:56px;font-weight:700">${v}</div></div>`;
 const dur=sec=>{const m=Math.round(sec/60);return m<60?m+' min':Math.floor(m/60)+' h '+m%60+' m'};
 const g=pgOf('hist',h.prints.length,PT?9:3);
 const rows=h.prints.slice(g.from,g.to).map(p=>`<div class="li" style="height:auto;min-height:84px;padding:10px 26px;gap:16px"><div class="grow" style="min-width:0"><b style="display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(p.name)}</b><div class="lbl">${ago(p.end)} &middot; ${dur(p.seconds)}</div></div><span class="pill ${p.result==='done'?'ok':'warn'}" style="margin:0">${p.result==='done'?'Done':p.result==='failed'?'Failed':'Stopped'}</span></div>`).join('');
 return `<div class="scr" style="gap:14px">${sub('History',pager(g,'hist'))}<div class="row" style="gap:16px;flex-wrap:nowrap">${stat('Prints',t.prints)}${stat('Print time',fmtH(t.hours))}${stat('Succeeded',t.prints?t.successPct+'%':'-')}</div>${h.week?`<div class="lbl">Last 7 days: ${h.week.prints} ${h.week.prints===1?'print':'prints'}, ${fmtH(h.week.hours)} · Last 30 days: ${h.month.prints} ${h.month.prints===1?'print':'prints'}, ${fmtH(h.month.hours)}</div>`:''}<div class="list">${rows||empty('No prints yet. Finished prints show up here.')}</div></div>`}
function maint(){
 const h=S.hist;if(!h)return `<div class="scr">${sub('Maintenance')}<div class="lbl">Loading...</div></div>`;
 const rows=h.maintenance.map(m=>{const pct=Math.min(100,Math.round(m.sinceHours/m.hours*100)),left=Math.max(0,m.hours-m.sinceHours),c=m.due?'var(--err)':m.soon?'var(--warn)':'var(--acc)';return `<div class="li" style="height:auto;min-height:92px;padding:10px 26px;gap:18px"><div class="grow" style="min-width:0"><b style="display:block">${esc(m.name)}</b><div class="mini" style="margin:8px 0 4px"><i style="width:${pct}%;background:${c}"></i></div><div class="lbl">${m.due?'Due now':Math.round(left)+' print hours left'}</div></div><button class="btn sm ${m.due?'pri':''}" data-act="mdone" data-v="${m.id}">Done</button></div>`}).join('');
 return `<div class="scr" style="gap:12px">${sub('Maintenance')}<div class="list grid" style="gap:12px">${rows}</div><div class="lbl">Based on print hours. Intervals are suggestions: check Bambu's maintenance guide.</div></div>`}
function move(){
 const idle=S.conn==='ok'&&(S.mode==='idle'||ended()),dis=idle?'':'disabled',st=S.jog;
 const j=(a,v,lab)=>`<button class="btn jog" ${dis} data-act="jog" data-k="${a}" data-v="${v}">${lab}</button>`;
 return `<div class="scr" style="gap:14px">${sub('Move & extrude',onl())}${idle?'':'<div class="lbl" style="color:var(--warn)">Wait until the printer is idle to move it.</div>'}<div class="mv"><div class="pad3"><span></span>${j('Y',st,'Y+')}<span></span>${j('X',-st,'X−')}<button class="btn jog" ${dis} data-act="homeall">${ic('home',44)}</button>${j('X',st,'X+')}<span></span>${j('Y',-st,'Y−')}<span></span></div><div class="zcol">${j('Z',st,'Z+')}${j('Z',-st,'Z−')}</div><div class="zcol"><button class="btn jog" ${dis} data-act="ext" data-v="${Math.min(st,50)}">Extrude</button><button class="btn jog" ${dis} data-act="ext" data-v="${-Math.min(st,50)}">Retract</button></div></div><div class="row" style="gap:14px;flex-wrap:nowrap;align-items:center"><span class="lbl" style="font-size:30px">Step</span>${[1,10,50].map(n=>`<button class="btn sm ${S.jog===n?'sel':''}" data-act="jogstep" data-v="${n}">${n} mm</button>`).join('')}</div></div>`}
function network(){
 const up=t=>{const m=Math.floor(t/60);return m<60?m+' min':m<1440?Math.floor(m/60)+' h '+m%60+' min':Math.floor(m/1440)+' days'};
 const I=S.sinfo,yes=(v)=>v?'Yes':'No';
 const printer=`<div class="card grow"><h3 class="ch">Printer</h3><div class="kv"><span>Name</span><span>${esc(S.name)}</span></div><div class="kv"><span>Model</span><span>${esc(S.model)}</span></div><div class="kv"><span>Status</span><span style="color:var(--${S.conn==='ok'?'ok':'err'})">${S.conn==='ok'?'Connected':'Not connected'}</span></div><div class="kv"><span>Firmware</span><span>${esc(S.fw||'-')}${S.fwNew?` <b style="color:var(--warn)">· update ${esc(S.fwNew)}</b>`:''}</span></div><div class="kv"><span>Wi-Fi signal</span><span>${esc(S.wifi||'-')}</span></div></div>`;
 const server=`<div class="card grow"><h3 class="ch">Server</h3><div class="kv"><span>Version</span><span>${I?esc(I.version):'-'}</span></div><div class="kv"><span>Running for</span><span>${I?up(I.uptime):'-'}</span></div><div class="kv"><span>Address</span><span>${esc(I&&I.urls&&I.urls[0]?I.urls[0].replace(/^https?:\/\//,''):location.host)}</span></div><div class="kv"><span>Secure (https)</span><span>${I?yes(I.https):'-'}</span></div><div class="kv"><span>Signed-in screens</span><span>${I?I.devices:'-'}</span></div></div>`;
 return `<div class="scr">${sub('Printer & server')}<div class="row sv" style="gap:24px;align-items:stretch;flex:none">${printer}${server}</div><div class="foot">${logo(44)}<span>Paddy ${I?esc(I.version):''} &middot; Unofficial. Not affiliated with or endorsed by Bambu Lab.</span></div></div>`}

/* ---------- overlays ---------- */
const CONF={pause:{t:'Pause the print?',b:'The toolhead parks and the heaters stay on. You can resume any time.',ok:'Pause',a:'dopause'},
 cancel:{t:'Cancel this print?',b:'The print stops for good and cannot be resumed.',ok:'Cancel print',a:'docancel',d:1},
 cool:{t:'Turn the heaters off?',b:'The print will fail if the nozzle or bed cools down.',ok:'Turn off',a:'docool',d:1}};
/* tap the Nozzle or Bed: steps of 5, the usual materials, Set (the same as the Tab5's temperature sheet) */
function heatSheet(){
 const h=S.hs,bed=h.k==='bed';
 // one row of large chips above the stepper: Off and the materials (help/presets.json, the same on the Tab5), and Job when the loaded print asks for its own
 const jt=PI&&PI.job===S.job?(bed?PI.jobBedC:PI.jobNozzleC):0;
 const pre=((typeof PS!=='undefined'&&PS.presets&&PS.presets[bed?'bed':'nozzle'])||[]).map(p=>[p.name,p.t]);
 if(jt>0)pre.push([PS.presets.job||'Job',jt]);
 return `<div class="ovl"><div class="sheet heats"><h3>${bed?'Bed':'Nozzle'} temperature</h3>
 <div class="row hpre">${pre.map(([n,t])=>`<button class="btn chp ${h.v===t?'pri':''}" data-act="hpre" data-v="${t}">${t?`<small>${esc(n)}</small>`:''}<b>${t?deg(t):esc(n)}</b></button>`).join('')}</div>
 <div class="hrow"><button class="btn" data-act="hstep" data-v="-5" aria-label="Down 5">${ic('minus',48)}</button><b class="hbig">${h.v===0?'Off':deg(h.v)}</b><button class="btn" data-act="hstep" data-v="5" aria-label="Up 5">${ic('plus',48)}</button></div>
 <p class="dim">${deg(0)} to ${deg(bed?110:300)}</p>
 <div class="row"><button class="btn" data-act="close">Cancel</button><button class="btn pri" data-act="hset">Set</button></div></div></div>`}
function sheet(){
 const s=S.sheet;if(!s)return '';
 if(s==='fetch')return fetchSheet();
 if(s==='tip')return tipSheet();
 if(s==='ai')return aiSheet();
 {const x=startSheets(s);if(x!==null)return x}
 if(s==='photo'&&S.photo)return `<div class="ovl" data-act="close"><img class="bigphoto" src="/api/snapshots/get?name=${encodeURIComponent(S.photo)}" alt=""></div>`;
 if(s==='alerts'&&S.al)return alertSheet();
 if(s==='stop')return `<div class="ovl"><div class="sheet"><h3>Stop this print?</h3><p>${esc(jn())} will stop at layer ${S.layer}. This cannot be undone. Hold Stop to confirm.</p><div class="row" style="gap:64px"><button class="btn pri" data-act="close">Keep printing</button><button class="btn dng hold" data-hold>Hold to stop<i></i><s class="hring"></s></button></div></div></div>`;
 if(s==='heat'&&S.hs)return heatSheet();
 if(s==='confirm'){const c=S.confirm;return `<div class="ovl"><div class="sheet"><h3>${c.t}</h3><p>${c.b}</p><div class="row" style="gap:64px"><button class="btn" data-act="close">Not now</button><button class="btn ${c.d?'dng':'pri'}" data-act="okconf">${c.ok}</button></div></div></div>`}
 return ''}
function startSheets(s){
 if(s==='startconfirm'&&S.startc){const c=S.startc,r=c.res||{problems:[],warnings:[]},nm=esc(c.name.replace(/\.gcode\.3mf$|\.3mf$/i,''));
  return `<div class="ovl"><div class="sheet wide"><h3>${ic('print',44)} Start ${nm}?</h3><p>${S.band===0?'Make sure the plate is clear.':'The plate is still hot. Wait for it to cool before you check it.'}</p>${ckSheetBody(c)}${c.err?`<div class="alerr">${esc(c.err)}</div>`:''}${tipCard(tipStart(),r.problems.length+r.warnings.length>1)}<p class="dim" style="font-size:26px;margin-top:12px">New and untested on real printers. Watch the first layer.</p><div class="row" style="gap:18px;margin-top:16px;flex-wrap:nowrap"><button class="btn" data-act="close">Cancel</button><button class="btn pri" data-act="startgo" ${(r.problems.length&&!(r.canOverride&&c.override))||c.busy?'disabled':''}>${c.busy?'Sending...':(r.warnings.length||r.problems.length)?'Start anyway':'Start print'}</button></div></div></div>`}
 if(s==='sched'&&S.sch){const c=S.sch,pad=n=>String(n).padStart(2,'0'),when=nextAt(c.h,c.m);
  const step=(k,l,v)=>`<div class="seg"><button class="btn sm" data-act="schstep" data-k="${k}" data-v="-1">${ic('minus',32)}</button><b class="hrs" style="min-width:90px">${pad(v)}</b><button class="btn sm" data-act="schstep" data-k="${k}" data-v="1">${ic('plus',32)}</button></div>`;
  return `<div class="ovl"><div class="sheet wide"><h3>${ic('clock2',44)} Schedule</h3><div class="seg" style="gap:12px;margin:6px 0 12px"><button class="btn sm ${c.mode==='finish'?'sel':''}" data-act="schmode" data-v="finish">Finish by</button><button class="btn sm ${c.mode==='start'?'sel':''}" data-act="schmode" data-v="start">Start at</button></div><div class="row" style="gap:16px;flex-wrap:nowrap;align-items:center;justify-content:center">${step('h','h',c.h)}<b style="font-size:44px">:</b>${step('m','m',c.m)}</div><p class="dim" style="font-size:28px;margin-top:10px;text-align:center">${c.mode==='finish'?'Done by':'Starts'} ${new Date(when).toLocaleString([],{weekday:'short',hour:'numeric',minute:'2-digit',hour12:!S.clock24})}${c.mode==='finish'&&c.secs?` · starts about ${new Date(when-c.secs*1000).toLocaleTimeString([],{hour:'numeric',minute:'2-digit',hour12:!S.clock24})}`:''}</p><button class="btn sm ${c.clear?'sel':''}" style="margin-top:10px" data-act="schclear">The plate is clear and I want it to start by itself</button>${c.err?`<div class="alerr">${esc(c.err)}</div>`:''}<div class="row" style="gap:18px;margin-top:16px;flex-wrap:nowrap"><button class="btn" data-act="close">Cancel</button><button class="btn pri" data-act="schgo" ${c.clear?'':'disabled'}>Schedule</button></div></div></div>`}
 if(s==='tlvplay'&&S.tlvn)return `<div class="ovl" data-act="close"><video class="bigphoto" src="/api/timelapse/video?name=${encodeURIComponent(S.tlvn)}" controls autoplay playsinline data-act="noop"></video></div>`;
 if(s==='tlplay'&&S.tlid)return `<div class="ovl" data-act="close"><img class="bigphoto" src="/api/timelapse/play?id=${encodeURIComponent(S.tlid)}&fps=12" alt=""></div>`;
 if(s==='qprompt'&&S.queue&&S.queue.items.length){const it=S.queue.items.find(x=>!x.startAt)||S.queue.items[0];
  return `<div class="ovl"><div class="sheet wide"><h3>${ic('check',44)} Print finished</h3><p>Is the plate clear? Next in the queue: <b>${esc(it.req.name.replace(/\.gcode\.3mf$|\.3mf$/i,''))}</b>.</p>${gHint()}${S.qerr?`<div class="alerr">${esc(S.qerr)}</div>`:''}${S.free?'':`<p class="dim">${S.conn==='ok'?'A print is already running.':'The printer is offline.'} This will wait in the queue.</p>`}<div class="row" style="gap:18px;margin-top:16px;flex-wrap:nowrap"><button class="btn" data-act="qnot">Not yet</button><button class="btn pri" data-act="qgo" data-v="${it.id}" ${S.free?'':'disabled'}>Plate is clear, start it</button></div></div></div>`}
 if(s==='pfpick'&&S.pfc)return `<div class="ovl"><div class="sheet wide"><h3>${ic('print',44)} Print ${esc(S.pfc.path.split('/').pop().replace(/\.gcode\.3mf$|\.3mf$/i,''))}?</h3><p>Which spool? Make sure the plate is clear.</p><div class="row" style="gap:10px;flex-wrap:wrap"><button class="btn sm ${!S.pfc.useAms?'sel':''}" data-act="pfspool" data-v="ext">Spool holder</button>${AMS.map((t,k)=>`<button class="btn sm ${S.pfc.useAms&&S.pfc.slot===k?'sel':''}" data-act="pfspool" data-v="${k}">${dot(t.c)}Slot ${k+1}</button>`).join('')}</div>${S.pfc.err?`<div class="alerr">${esc(S.pfc.err)}</div>`:''}${tipCard(tipPf())}<p class="dim" style="font-size:26px;margin-top:12px">Paddy cannot read files stored on the printer, so it cannot check filament for you.</p><div class="row" style="gap:18px;margin-top:16px;flex-wrap:nowrap"><button class="btn" data-act="close">Cancel</button><button class="btn pri" data-act="pfgo">Start print</button></div></div></div>`;
 return null}
function nextAt(h,m){const d=new Date();d.setHours(h,m,0,0);if(d.getTime()<Date.now()+60000)d.setDate(d.getDate()+1);return d.getTime()}
function autoMap(){const f=S.fs;if(!f||!S.lib)return;const item=S.lib.find(x=>x.name===f.name);if(!item||!item.plates)return;const plate=item.plates.find(p=>p.index===f.plate)||item.plates[0];const used=new Set();f.ams=plate.filaments.map(fl=>{let k=AMS.findIndex((t,i)=>!used.has(i)&&String(t.t).toLowerCase()===String(fl.type).toLowerCase());if(k<0)k=AMS.findIndex((t,i)=>!used.has(i)&&t.t!=='Empty');if(k<0)k=0;used.add(k);return k});f.useAms=AMS.length>0}
const formOk=(f,needName)=>{f=f||{};if(needName&&!(String(f.name||'').trim()&&/^[0-9]{4,8}$/.test(f.pin||'')))return false;if(f.type==='webhook'&&!/^https?:\/\/\S+/.test(f.target||''))return false;return true};
function alertSheet(){
 const a=S.al,err=a.err?`<div class="alerr">${esc(a.err)}</div>`:'';
 const wrap=(h,body,btns)=>`<div class="ovl"><div class="sheet wide">${h}${body}${err}<div class="row" style="gap:18px;margin-top:20px;flex-wrap:nowrap">${btns}</div></div></div>`;
 const b=(label,v,cls='',k='',dis='')=>`<button class="btn ${cls}" data-act="al" data-v="${v}" data-k="${k}" ${dis}>${label}</button>`;
 const seg3=(cur,opts)=>`<div class="seg" style="gap:12px;flex-wrap:wrap">${opts.map(o=>`<button class="btn sm ${cur===o[0]?'sel':''}" data-act="al" data-v="type" data-k="${o[0]}">${o[1]}</button>`).join('')}</div>`;
 const f=a.form||{type:'ntfy'};
 const urlBox=f.type==='webhook'?`<input class="fld" data-f="target" placeholder="https://..." value="${esc(f.target||'')}" autocapitalize="off" autocorrect="off" spellcheck="false">`:'';
 switch(a.step){
  case 'ask':return wrap(`<h3>${ic('bell',44)} ${esc(jn())} started</h3>`,`<p>Want alerts about this print? You will hear when it finishes or has a problem.</p>`,b('No thanks','no','')+b('Yes, alert me','pick','pri'));
  case 'pick':return wrap(`<h3>Who should get alerts?</h3>`,`<div class="row" style="gap:14px;flex-wrap:wrap;margin-top:6px">${S.people.map(p=>`<button class="btn" data-act="al" data-v="who" data-k="${p.id}">${esc(p.name)}</button>`).join('')}<button class="btn out" data-act="al" data-v="new">${ic('plus',34)}Someone new</button></div>`,b(a.intent==='print'?'No thanks':'Close',a.intent==='print'?'no':'cancel'));
  case 'pin':{const dots=Array.from({length:Math.max(4,(a.pin||'').length)},(_,i)=>`<i class="${i<(a.pin||'').length?'on':i===(a.pin||'').length?'cur':''}"></i>`).join('');
   const label={subscribe:'Alert me',test:'Send test',remove:'Remove',addway:'Continue'}[a.next]||'Continue';
   const keys=[1,2,3,4,5,6,7,8,9,0].map(n=>`<button class="btn" data-act="al" data-v="d" data-k="${n}">${n}</button>`).join('')+`<button class="btn" data-act="al" data-v="del">${ic('left',36)}</button>`;
   return wrap(`<h3>${esc(a.person.name)}, enter your PIN</h3>`,`<div class="pdots" style="margin:10px 0 14px">${dots}</div><div class="padh">${keys}</div>${a.next==='subscribe'?`<div class="row" style="margin-top:14px"><button class="btn sm ${a.always?'sel':''}" data-act="al" data-v="always">Every print</button><button class="btn sm ${a.mile?'sel':''}" data-act="al" data-v="mile" style="margin-left:12px">Also first layer and almost done</button></div>`:''}`,b('Back','back')+b(label,'go','pri','',(a.pin||'').length<4?'disabled':''))}
  case 'new':return wrap(`<h3>Someone new</h3>`,`<div class="col" style="gap:12px;margin-top:6px"><input class="fld" data-f="name" placeholder="Name" maxlength="24" value="${esc(f.name||'')}" autocomplete="off"><input class="fld" data-f="pin" placeholder="Choose a PIN (4 to 8 digits)" type="password" inputmode="numeric" maxlength="8" value="${esc(f.pin||'')}" autocomplete="off"><div class="lbl">How should we reach you?</div>${seg3(f.type||'ntfy',[['push','This device'],['ntfy','ntfy app'],['webhook','Web address'],['none','Later']])}${urlBox}</div>`,b('Cancel','cancel')+b('Create','mk','pri','',formOk(f,true)?'':'disabled'));
  case 'method':return wrap(`<h3>${esc(a.person.name)}, how should we reach you?</h3>`,`<div class="col" style="gap:12px;margin-top:6px">${seg3(f.type||'ntfy',[['push','This device'],['ntfy','ntfy app'],['webhook','Web address']])}${urlBox}</div>`,b('Skip','done')+b('Add','addm','pri','',formOk(f,false)?'':'disabled'));
  case 'made':{const m=a.made,t=m&&m.type==='ntfy'?alTopic(m.target):null;
   const link=t?'ntfy://'+t.host+'/'+t.topic:'';
   const body=a.pushErr?`<p>${esc(a.pushErr)}</p><p class="dim" style="font-size:26px">You can try again later with Add way.</p>`:t?`<div class="row" style="gap:22px;flex-wrap:nowrap;align-items:center"><div class="qr">${typeof qrSvg==='function'?qrSvg(link,200):''}</div><div class="grow" style="min-width:0"><p>Scan this with your phone, or open the free <b>ntfy</b> app, tap +, and type this topic:</p><div class="topic">${esc(t.topic)}</div><p class="dim" style="font-size:24px">${t.host!=='ntfy.sh'?'Server: '+esc(t.host)+'. ':''}Keep it private.</p></div></div>`:m&&m.type==='push'?`<p>Alerts will pop up on this device, even when Paddy is closed.</p>`:m?`<p>Alerts will be sent to your web address.</p>`:`<p>You will hear tones on screens. Add phone alerts any time in Settings, Alert people.</p>`;
   return wrap(`<h3>${ic('check',44)} ${esc(a.person.name)} is set up</h3>`,body,(m&&!a.pushErr?b('Send a test','test2'):'')+b('Done','done','pri'))}
 }return ''}
function barkCard(){if(!S.cfg&&!S.cfgAsk){S.cfgAsk=1;loadCfg().then(render)}
 return `<div class="card" style="flex:none"><div style="font-size:30px;font-weight:700">Bark address (one place for every alert)</div><input class="fld" id="barkurl" placeholder="http://192.168.1.5:8081/notify" value="${esc((S.cfg&&S.cfg.barkUrl)||'')}" autocapitalize="off" autocorrect="off" spellcheck="false" style="margin-top:10px"><div class="row" style="gap:12px;margin-top:10px"><button class="btn sm pri" data-act="barksave">Save</button>${S.alertsTo?'<button class="btn sm" data-act="barkclear">Clear</button>':''}</div>${S.barkMsg?`<div class="lbl" style="margin-top:8px">${esc(S.barkMsg)}</div>`:''}<div class="lbl" style="margin-top:8px">A Bark router or Bark server address. Leave it empty to let each person pick their own alerts. Saving it stops Paddy asking about alerts for each print.</div></div>`}
function alertppl(){if(S.alertsTo)return `<div class="scr">${sub('Alerts')}<div class="card"><div style="font-size:38px;font-weight:700">Every alert goes to ${esc(S.alertsTo)}</div><div class="lbl" style="margin-top:10px">One address for the whole house, set on the server. Nobody is asked per print. You get: a print that failed, filament that ran out, an AI Watch alert or pause, a safety alert and the printer going offline. A finished print sends nothing.</div></div>${barkCard()}<button class="btn pri" style="flex:none" data-act="alsharedtest">${S.alTest==='busy'?'Sending...':'Send a test alert'}</button>${S.alTest&&S.alTest!=='busy'?`<div class="lbl">${esc(S.alTest)}</div>`:''}</div>`;
 return `<div class="scr">${sub('Alert people')}<div class="list">${S.people.map(p=>`<div class="li" style="height:auto;min-height:92px;padding:12px 26px;gap:12px"><div class="grow" style="min-width:0"><b>${esc(p.name)}</b>${p.always?' <span class="pill" style="margin:0 0 0 8px;font-size:24px;padding:2px 12px">every print</span>':''}<div class="lbl">${p.methods.length?esc(p.methods.join(', ')):'No phone alerts yet'}</div></div><button class="btn sm" data-act="alp" data-v="test" data-k="${p.id}">Test</button><button class="btn sm" data-act="alp" data-v="addway" data-k="${p.id}">Add way</button><button class="btn sm dng" data-act="alp" data-v="remove" data-k="${p.id}">Remove</button></div>`).join('')||'<div class="lbl">Nobody yet. Add a person to get alerts about prints.</div>'}</div>${barkCard()}<button class="btn pri" style="flex:none" data-act="alp" data-v="new">${ic('plus',36)}Add a person</button></div>`}
// What shows for the moment before the server has said whether this screen is signed in.
// ONE steady loading screen until the app has been up once: the mascot and one status line (Starting, Joining Wi-Fi, Reaching your printer).
// "Reconnecting" is only for a link lost after the app was up, as a small banner over the last state (reconnectBanner).
function loadWord(){return navigator.onLine===false?'Joining Wi-Fi':!S.srv?'Starting':'Reaching your printer'}
function splash(){return `<div class="splash">${pose('connecting',260,'bob')}<b>Paddy</b><span>${loadWord()}<span class="dots"><i></i><i></i><i></i></span></span></div>`}
const T0=Date.now();setTimeout(()=>{try{render()}catch(e){}},20500); // after 20 s a printer that never answered gets the plain offline card
const loading=()=>S.authed!==false&&!S.up&&!(S.hasState&&S.problem==='code')&&(S.authed===null||Date.now()-T0<20000);
function reconnectBanner(){
 const nm=esc(S.name||'Printer'),w=navigator.onLine===false?'Joining Wi-Fi':!S.srv?'Reconnecting':S.lastSeen?nm+' is offline · last seen '+ago(new Date(S.lastSeen)):nm+' is offline';
 return `<div class="rcb" role="status">${w}${S.srv&&navigator.onLine!==false?'':'<span class="dots"><i></i><i></i><i></i></span>'}</div>`}
function offline(){
 const nm=esc(S.name||'Printer');
 let h,p,art,tone='err',busyDots=true;
 if(navigator.onLine===false){h='Connecting to Wi-Fi';p='Just a moment';art=pose('connecting',250,'bob')}
 else if(!S.srv){h='Can\'t connect';p='Trying the Paddy server again';art=pose('offline',250,'bob')}
 else if(S.problem==='code'){h='Wrong access code';p='Update it on the Paddy server.';busyDots=false;tone='warn';art=pose('failed',250)}
 else{h=nm+' is offline';p=S.lastSeen?'Last seen '+ago(new Date(S.lastSeen)):'Waiting for it to answer';art=pose('connecting',250,'bob')}
 return `<div class="ovl"><div class="offl ${tone}"><div class="offart">${busyDots?'<i class="pulse"></i><i class="pulse p2"></i>':''}<div class="artbox">${art}</div></div><h3>${h}</h3><p>${p}</p>${gHow()}${busyDots?'<div class="retry">Reconnecting<span class="dots"><i></i><i></i><i></i></span></div>':''}</div></div>`}

/* ---------- render ---------- */
const GLOW={printing:'var(--acc)',heating:'var(--acc)',paused:'var(--warn)',lowfil:'var(--warn)',runout:'var(--err)',done:'var(--ok)',idle:'var(--acc)'};
const camEl=document.createElement('img');camEl.className='live';camEl.alt='';camEl.draggable=false;
camEl.onerror=()=>{if(S.cam){S.cam=false;camEl.removeAttribute('src');render()}};
let last='',dragging=false,lastSk='';
// a11y begin
// Buttons that hold only a picture get a spoken name from what they do (data-act) and which way (data-v); toggles say what they switch.
function a11yName(b){
 const act=b.dataset.act,v=Number(b.dataset.v);
 const fixed={back:'Back',pinx:'Delete the last digit',pingo:'Sign in',fsdel:'Remove',qremove:'Remove from the queue',homeall:'Home all axes',ask:'Pause',resume:'Resume',stopask:'Stop'};
 if(fixed[act])return fixed[act];
 if(act==='pg')return v<0?'Previous page':'Next page';
 if(act==='spd')return v<S.speed?'Slower':'Faster';
 if(['step','cfg','qh','schstep'].includes(act))return v<0?'Decrease':'Increase';
 if(b.classList.contains('tg')){const c=b.closest('.card,.li,.row');return c?String(c.textContent).trim().slice(0,60):'Switch'}
 return '';
}
function a11y(root){
 root.querySelectorAll('button').forEach(b=>{
  if(b.classList.contains('tg')){b.setAttribute('role','switch');b.setAttribute('aria-checked',b.classList.contains('on')?'true':'false')}
  if(b.hasAttribute('aria-label')||b.textContent.trim())return;
  const n=a11yName(b);if(n)b.setAttribute('aria-label',n)})
}
// a11y end
function render(){
 if(dragging)return;
 {const ae=document.activeElement;if(S.sheet==='alerts'&&ae&&/^(INPUT|TEXTAREA)$/.test(ae.tagName))return}
 if(gTyping())return;
 const T=eff(),st=$('#stage');
 const fn=(S.authed===false&&S.screen!=='lesson'?loginScr:{...helpScreens,...findScreens,...watchScreens,...healthScreens,tlset:tlsetScr,home,camera,details,filaments,controls,settings,display,sounds,history,maint,move,notices,alertppl,activity,photos,library,filedetail:fileDetail,queue:queueScr,costs:costsScr,tips:tipsScr,timelapse:timelapseScr,objects:objectsScr,network,devices}[S.screen])||home;
 const tint=T==='light'?'#f4f6f9':'#101114',live=S.tint&&S.authed!==false&&S.conn==='ok',glow=live?(GLOW[S.mode]||GLOW.idle):'var(--bg)';
 const html0=loading()?splash():S.clean>Date.now()&&S.authed?cleanScr():S.saver&&S.authed?saverScr():fn()+tabBar()+(S.authed===false?'':sheet()+helpWelcome()+gTip()+(S.conn==='offline'&&(S.hasState||!S.srv||navigator.onLine===false)?(S.up?reconnectBanner():offline()):''));
 const html=gWrap(html0);
 const key=T+glow+PT+S.anim+html;if(key===last)return;last=key;
 st.className=(T==='light'?'light':'')+(PT?' pt':'')+(S.anim?'':' calm');st.style.setProperty('--tint',tint);st.style.setProperty('--glow',glow);st.style.setProperty('--gmix',live?(S.mode==='idle'?(T==='light'?'9%':'12%'):(T==='light'?'16%':'24%')):'0%');
 st.innerHTML=html;a11y(st);if(st.querySelector('.hs'))hsFitText(st);
 const sk=[S.screen,S.mode,S.sheet,S.authed,S.conn,S.srv,S.problem,S.saver].join('|');
 if(sk!==lastSk){lastSk=sk;st.querySelector('.scr,.cam')?.classList.add('enter');st.querySelector('.sheet')?.classList.add('pop');st.querySelector('.offl')?.classList.add('enter')}

 if(S.sheet==='alerts'){const fld=st.querySelector('.fld');if(fld&&document.activeElement!==fld)try{fld.focus({preventScroll:true})}catch(e){}}
 st.querySelectorAll('.arc').forEach(a=>setTimeout(()=>{a.style.strokeDashoffset=a.dataset.off},40));shownPct=S.pct;
 const ph=st.querySelector('[data-cam]');
 if(ph&&S.cam){camEl.style.borderRadius='';ph.replaceWith(camEl);if(!camEl.getAttribute('src'))camEl.src='/api/camera?'+Date.now()}
 else if(camEl.getAttribute('src')){camEl.removeAttribute('src')}
}
let PT=false;
// The stage keeps a 720 pixel short side and stretches the long side to match
// the window, so there are no black bars: a wide screen gets a wider layout and
// a tall phone gets a taller one. Only extreme shapes letterbox.
function fit(){
 const iw=innerWidth,ih=innerHeight,a=iw/ih;let W,H;
 if(a>=1.05){PT=false;if(a>=16/9){H=720;W=Math.min(H*a,1700)}else{W=1280;H=W/a}}
 else{PT=true;W=720;H=Math.min(Math.max(W/a,1100),1800)}
 const w=$('#wrap'),st=$('#stage');
 w.style.width=st.style.width=W+'px';w.style.height=st.style.height=H+'px';
 w.style.transform=`translate(-50%,-50%) scale(${Math.min(iw/W,ih/H)})`;
 st.classList.toggle('pt',PT);st.style.setProperty('--extra',Math.max(0,H-1100)+'px');
 st.style.setProperty('--ws',String(Math.min(iw/W,ih/H)));
 st.style.setProperty('--hk',String(PT?W/HS.PW:Math.min(W/HS.W,H/HS.H)));
 if(PT!==lastPT){lastPT=PT;render()}
}
let lastPT=null;

/* ---------- actions ---------- */
function go(s){if(S.sheet||S.confirm){S.sheet=null;S.confirm=null} /* a link inside a sheet closes the sheet first, so the page it opens is not hidden behind it */
 for(const k in PGS)PGS[k]=0;if(s==='clean'){S.clean=Date.now()+30000;render();return}S.stack.push(S.screen);S.screen=s;S.draftTouched=false;if(s==='find'){S.sinfo||loadInfo();loadSites()}if(s==='sites')loadSites();if(s==='watch'){WD.msg=WD.err='';wLoad()}if(s==='health'){hLoad()}if(s==='controls')S.draft={n:S.nozzle[1],b:S.bed[1],f:S.fan,s:S.speed};if(s==='camera')S.overlays=true;if(s==='devices'){S.devs=null;loadDevs()}if(s==='network'){S.sinfo=null;loadInfo()}if(s==='history'||s==='maint'){S.hist=null;loadHist()}if(s==='activity'){S.audit=null;loadAudit()}if(s==='library'){S.lib=null;S.pf=null;loadLib();loadCfg()}if(s==='display')loadCfg();if(s==='queue'){S.queue=null;loadQueue()}if(s==='timelapse'){S.tls=null;loadTL()}if(s==='costs'||s==='tlset')loadCfg();if(s==='objects'){S.objs=null;loadObjs()}if(s==='photos'){S.snaps=null;loadSnaps()}if(s==='alertppl')loadPeople().then(render)}
const CTRL=new Set(['wsave','wtest','wtog','wauto','wprov','wmin','wthr','wrot','mwpics','fetchgo','siteadd','siterm','sitereset','fsstart','fsqueue','fssched','fsdel','pfstart','qstart','qremove','cfg','tlon','cur','presence','preslv','tlfetch','tldelp','tlkeep','tlcap','tlsync','tlvdel','objskip','schgo','startgo','pickfile','qgo','ask','stopask','resume','light','apply','jog','homeall','ext','mdone','rmdev','approve','deny','okconf','setrole','viewok','tiphide','tipsw','tipsreset','heat','hstep','hpre','hset']);
function act(a,v,k){
 if(a!=='more')S.more=false;
 if(S.role==='view'&&CTRL.has(a)){toast('This screen is view only. Sign in with the full PIN to control the printer.',true);return}
 switch(a){
  case 'go':go(v);break;
  case 'tab':if(v!==S.screen||v==='home'){const sk=S.stack;go(v);S.stack=[];if(v==='home'){S.screen='home'}}S.sheet=null;break;
  case 'pg':PGS[k]=(PGS[k]||0)+ +v;break;
  case 'back':S.screen=S.stack.pop()||'home';S.sheet=null;break;
  case 'findgo':case 'sitesgo':case 'fetchopen':case 'fetchgo':case 'fetchview':case 'siteadd':case 'siterm':case 'sitereset':case 'ckopen':case 'ovr':fAct(a,v);break;
  case 'wsave':case 'wtest':case 'wtog':case 'wauto':case 'wprov':case 'wmin':case 'wthr':case 'wtok':case 'wrot':wAct(a,v);return;
  case 'ggo':case 'gfix':case 'gfixc':case 'tipx':case 'tipgo':gAct(a,v);break;
  case 'help':case 'lesson':case 'hnext':case 'hprev':case 'hagain':case 'hclose':case 'wgo':case 'wskip':helpAct(a,v);break;
  case 'more':S.more=!S.more;break;
  case 'page':S.hp=Math.max(0,Math.min(HS_PAGES-1,+v||0));break;
  case 'pagedir':S.hp=Math.max(0,Math.min(HS_PAGES-1,(S.hp||0)+(+v||0)));break;
  case 'light':cmd({action:'light',on:!S.light});return;
  case 'ask':S.confirm={...CONF[v]};S.sheet='confirm';break;
  case 'okconf':{const c=S.confirm;S.sheet=null;
    if(c.a==='dopause')cmd({action:'pause'});
    if(c.a==='docancel')cmd({action:'stop'});
    if(c.a==='dofsdel'){post('/api/library/delete',{name:S.fs.name}).then(()=>{S.screen='library';S.stack=['home','settings'];S.lib=null;loadLib()}).catch(e=>toast(e.message));break}
    if(c.a==='doskip'){post('/api/print/skip',{ids:S.objSel}).then(()=>{toast('Skipping.',true);setTimeout(loadObjs,1500)}).catch(e=>toast(e.message));break}
    if(c.a==='dojog'){cmd({action:'move',kind:c.jk,value:c.jv});break}
    if(c.a==='dohome'){cmd({action:'home'});break}
    if(c.a==='dologout'){fetch('/api/logout',{method:'POST',headers:H}).then(()=>{S.authed=false;S.screen='home';S.stack=[];if(es)es.close();render()});break}
    if(c.a==='dormdev'){fetch('/api/devices?id='+c.id,{method:'DELETE',headers:H}).then(loadDevs);break}
    if(c.a==='docool'){cmd({action:'heat',kind:'nozzle',value:0});cmd({action:'heat',kind:'bed',value:0});if(S.draft){S.draft.n=0;S.draft.b=0}}
    break}
  case 'close':S.sheet=null;break;
  case 'aisheet':S.sheet='ai';break;
  case 'heat':S.hs={k:v,v:v==='bed'?S.bed[1]:S.nozzle[1]};S.sheet='heat';break;
  case 'hstep':S.hs.v=Math.max(0,Math.min(S.hs.k==='bed'?110:300,S.hs.v+(+v)));break;
  case 'hpre':S.hs.v=+v;break;
  case 'hset':{const h=S.hs;if(h.v===0&&busy()){toast('The print would fail with the heater off. Stop the print first to turn it off.',true);return}cmd({action:'heat',kind:h.k,value:h.v});S.sheet=null;break}
  case 'stopask':S.sheet='stop';break;
  case 'resume':cmd({action:'resume'});return;
  case 'dismiss':S.dismissed=true;S.mode='printing';break;
  case 'done':S.ack=S.endKey||'';S.mode='idle';S.screen='home';break;
  case 'donelib':S.ack=S.endKey||'';S.mode='idle';go('library');break;
  case 'slot':S.sel=+v;break;
  case 'step':S.draftTouched=true;S.draft[k]=Math.max(0,Math.min(k==='n'?300:110,S.draft[k]+(+v)));break;
  case 'pre':S.draftTouched=true;if(v==='pla'){S.draft.n=215;S.draft.b=60}if(v==='petg'){S.draft.n=250;S.draft.b=70}if(v==='cool'){if(busy()){S.confirm={...CONF.cool};S.sheet='confirm'}else{S.draft.n=0;S.draft.b=0}}break;
  case 'spd':S.draftTouched=true;S.draft.s=+v;break;
  case 'apply':{const d=S.draft;
    if(d.n!==S.nozzle[1])cmd({action:'heat',kind:'nozzle',value:d.n});
    if(d.b!==S.bed[1])cmd({action:'heat',kind:'bed',value:d.b});
    if(d.f!==S.fan)cmd({action:'fan',kind:'part',value:d.f});
    if(d.s!==S.speed)cmd({action:'speed',value:d.s});
    S.draftTouched=false;break}
  case 'theme':S.theme=v;keep('theme',v);break;
  case 'sound':S.sound=v;keep('sound',v);play('success');break;
  case 'vol':S.vol=v;keep('vol',v);play('success');break;
  case 'anim':S.anim=!S.anim;keep('anim',S.anim?'1':'0');break;
  case 'tint':S.tint=!S.tint;keep('tint',S.tint?'1':'0');break;
  case 'ovt':S.overlays=!S.overlays;break;
  case 'hud':S.hudOff=!S.hudOff;break;
  case 'camfs':{try{if(document.fullscreenElement)document.exitFullscreen();else document.documentElement.requestFullscreen()}catch(e){}return}
  case 'noop':return;
  case 'jogstep':S.jog=+v;break;
  case 'jog':if(k==='Z'&&+v<0){S.confirm={t:'Move toward the bed?',b:'Make sure the plate is clear. The nozzle can hit the plate.',ok:'Move',a:'dojog',d:1,jk:k,jv:+v};S.sheet='confirm';break}cmd({action:'move',kind:k,value:+v});return;
  case 'homeall':S.confirm={t:'Home all axes?',b:'The toolhead and bed move to their start positions. Clear the plate first.',ok:'Home',a:'dohome',d:1};S.sheet='confirm';break;
  case 'ext':cmd({action:'extrude',value:+v});return;
  case 'mdone':fetch('/api/maintenance/done',{method:'POST',headers:H,body:JSON.stringify({id:v})}).then(loadHist);return;
  case 'idle':S.idleMin=+v;keep('idle',v);break;
  case 'offmin':S.offMin=offClamp(+v);keep('off',S.offMin);break;
  case 'dimlv':S.dimLv=dimClamp(+v);keep('dim',S.dimLv);break;
  case 'units':S.uOv=v==='auto'?'':v;keep('units',S.uOv);applyUnits();break;
  case 'clock':S.cOv=v==='auto'?'':v==='24'?'1':'0';keep('clock24',S.cOv);applyUnits();break;
  case 'quiet':S.quiet.on=!S.quiet.on;keep('quiet',JSON.stringify(S.quiet));break;
  case 'qh':S.quiet[k]=((S.quiet[k]+ +v)%24+24)%24;keep('quiet',JSON.stringify(S.quiet));break;
  case 'al':alAct(v,k);return;
  case 'photo':S.sheet='photo';S.photo=v;break;
  case 'barksave':case 'barkclear':{const el=document.getElementById('barkurl');const u=a==='barkclear'?'':(el?el.value.trim():'');S.barkMsg='Saving...';post('/api/settings',{barkUrl:u}).then(async()=>{await loadCfg();S.barkMsg=u?'Saved. Every alert goes to this address now.':'Cleared.';render()}).catch(e=>{S.barkMsg=e.message;render()});break}
  case 'alsharedtest':S.alTest='busy';post('/api/alerts/test-shared').then(()=>{S.alTest='Sent. Check your phone.';render()}).catch(e=>{S.alTest=e.message||'Could not send.';render()});break;
  case 'alp':{const who=S.people.find(p=>p.id===k);S.sheet='alerts';
   if(v==='new')S.al={step:'new',intent:'manage',form:{name:'',pin:'',type:'ntfy',target:''}};
   else S.al={step:'pin',intent:'manage',person:who,pin:'',next:v};break}
  case 'libtab':S.libTab=v;if(v==='printer'&&!S.pf)loadPF();break;
  case 'pickfile':{const el=document.getElementById('up');if(el)el.click();return}
  case 'openfile':S.fs={name:v,plate:1,useAms:true,ams:[],opts:{bedLeveling:true,flowCali:true,vibrationCali:true,layerInspect:false,timelapse:false}};autoMap();go('filedetail');break;
  case 'fsplate':S.fs.plate=+v;autoMap();break;
  case 'fsmap':if(v==='ext'){S.fs.useAms=false}else{S.fs.useAms=true;S.fs.ams[+k]=+v}break;
  case 'fsopt':S.fs.opts[v]=!S.fs.opts[v];break;
  case 'fsdel':S.confirm={t:'Delete this file?',b:'It is removed from the library. It stays on the printer if it was already sent.',ok:'Delete',a:'dofsdel',d:1};S.sheet='confirm';break;
  case 'fsstart':fsStart();return;
  case 'startgo':fsGo();return;
  case 'fsqueue':fsQueue();return;
  case 'fssched':{const item=(S.lib||[]).find(x=>x.name===S.fs.name),pl=item&&item.plates.find(p=>p.index===S.fs.plate);const d=new Date(Date.now()+4*3600e3);S.sch={mode:'finish',h:d.getHours(),m:0,clear:false,secs:pl?adjSecs(pl.seconds):0};S.sheet='sched';break}
  case 'schmode':S.sch.mode=v;break;
  case 'schstep':S.sch[k]=k==='h'?((S.sch.h+ +v)%24+24)%24:((S.sch.m+ +v*5)%60+60)%60;break;
  case 'schclear':S.sch.clear=!S.sch.clear;break;
  case 'schgo':schGo();return;
  case 'pfstart':S.tipGot=false;S.pfc={path:v,useAms:false,slot:0};S.sheet='pfpick';break;
  case 'pfspool':if(v==='ext'){S.pfc.useAms=false}else{S.pfc.useAms=true;S.pfc.slot=+v}break;
  case 'pfgo':pfGo();return;
  case 'qstart':qStart(v,false);return;
  case 'qgo':qStart(v,false);return;
  case 'qnot':post('/api/queue/dismiss').catch(()=>{});if(S.queue)S.queue.awaitingClear=false;S.qdismiss=true;S.sheet=null;break;
  case 'qremove':post('/api/queue/remove',{id:v}).then(loadQueue).catch(e=>toast(e.message));return;
  case 'cfg':{const dec=k==='kwhPrice'?2:0;S.cfg[k]=Math.max(0,+((+S.cfg[k]||0)+ +v).toFixed(dec));saveCfg();break}
  case 'cur':S.cfg.currency=v;saveCfg();break;
  case 'lightoff':S.cfg.lightOff=+v>0;if(+v>0)S.cfg.lightOffMin=+v;saveCfg();break;
  case 'tlon':S.cfg.timelapse=!S.cfg.timelapse;saveCfg();break;
  case 'tlplay':S.sheet='tlplay';S.tlid=v;break;
  case 'tltab':S.tltab=v;for(const k in PGS)PGS[k]=0;break;
  case 'tlvplay':S.sheet='tlvplay';S.tlvn=v;break;
  case 'tlvdel':post('/api/timelapse/video/delete',{name:v}).then(loadTL).catch(e=>toast(e.message));return;
  case 'tlsync':S.tlv=Object.assign({},S.tlv,{status:{state:'busy',message:'Checking the printer...'}});render();post('/api/timelapse/sync',{}).then(loadTL).catch(e=>toast(e.message));return;
  case 'presence':S.cfg.presence=!S.cfg.presence;saveCfg();break;
  case 'rtemp':S.cfg.tempUnit=v==='auto'?'':v;saveRegion();break;
  case 'rclock':S.cfg.clock=v==='auto'?'':v;saveRegion();break;
  case 'rdate':S.cfg.dateOrder=v==='auto'?'':v;saveRegion();break;
  case 'rwoz':S.cfg.weightOz=!S.cfg.weightOz;saveRegion();break;
  case 'mwpics':S.cfg.mwPics=!S.cfg.mwPics;saveCfg();break;
  case 'learned':S.cfg.learnedFinish=!S.cfg.learnedFinish;saveCfg().then(loadHist);break;
  case 'autobright':S.cfg.autoBright=!S.cfg.autoBright;saveCfg();break;
  case 'adh':{const key=k==='to'?'darkTo':'darkFrom',other=k==='to'?'darkFrom':'darkTo',wrap=n=>((n%24)+24)%24;let h=wrap((S.cfg[key]??(k==='to'?7:19))+ +v);if(h===(S.cfg[other]??(k==='to'?19:7)))h=wrap(h+ +v);S.cfg[key]=h;saveCfg();break}
  case 'tip':S.tipc=v==='print'?{k:'print'}:{k:'spool',i:v==='spoolx'?-1:+v.slice(5)};S.sheet='tip';break;
  case 'tipgot':S.tipGot=true;break;
  case 'tiphide':tipSave(S.printTips===true,[...new Set([...(S.tipsHidden||[]),v])]);S.tipGot=true;break;
  case 'tipsw':tipSave(!tipsOn(),S.tipsHidden||[]);break;
  case 'tipsreset':tipSave(tipsOn(),[]);break;
  case 'preslv':S.cfg.presenceLevel=+v;saveCfg();break;
  case 'tlfetch':S.cfg.tlFetch=!S.cfg.tlFetch;saveCfg();break;
  case 'tldelp':S.cfg.tlDeleteOnPrn=!S.cfg.tlDeleteOnPrn;saveCfg();break;
  case 'tlkeep':S.cfg.tlKeepDays=+v;saveCfg();break;
  case 'tlcap':S.cfg.tlMaxMB=+v;saveCfg();break;
  case 'objtoggle':{const id=+v;S.objSel=S.objSel.includes(id)?S.objSel.filter(x=>x!==id):[...S.objSel,id];break}
  case 'objskip':S.confirm={t:'Skip '+S.objSel.length+' object'+(S.objSel.length>1?'s':'')+'?',b:'The printer stops printing them. This cannot be undone.',ok:'Skip',a:'doskip',d:1};S.sheet='confirm';break;
  case 'askjoin':askJoin();return;
  case 'canceljoin':S.join=null;break;
  case 'approve':decide(v,true,k||'control');return;
  case 'setrole':fetch('/api/devices/role',{method:'POST',headers:H,body:JSON.stringify({id:v,role:k})}).then(loadDevs);return;
  case 'deny':decide(v,false);return;
  case 'pin':if(S.pin.length<12){S.pin+=v;S.pinErr=''}break;
  case 'pinx':S.pin=S.pin.slice(0,-1);break;
  case 'pingo':login();return;
  case 'rmdev':S.confirm=k==='1'?{t:'Sign out this screen?',b:'You will need the PIN to use Paddy here again.',ok:'Sign out',a:'dologout',d:1}:{t:'Remove this screen?',b:'It will have to sign in with the PIN again.',ok:'Remove',a:'dormdev',d:1,id:v};S.sheet='confirm';break;
 }
 render();
}
document.addEventListener('change',async e=>{if(e.target&&e.target.id==='zonesel'){S.cfg.zone=e.target.value;saveRegion();return}if(e.target&&e.target.id==='regionsel'){S.cfg.region=e.target.value;saveRegion();return}if(!e.target||e.target.id!=='up'||!e.target.files[0])return;const f=e.target.files[0];toast('Uploading '+f.name+'...',true);try{const fd=new FormData();fd.append('file',f);const r=await fetch('/api/library/upload',{method:'POST',headers:{'X-Paddy':'1'},body:fd});if(!r.ok)throw new Error((await r.text()).trim());toast('Added '+f.name+'.',true);loadLib()}catch(err){toast(err.message)}e.target.value=''});
let swallow=false;
document.addEventListener('pointerdown',()=>{S.lastTouch=Date.now();if(S.saver){swallow=true;setTimeout(()=>swallow=false,500);setStage('full')}},true);
setInterval(screenTick,1000);
document.addEventListener('pointerdown',()=>audio(),{once:true});
// The preview pager: web/gesture.js decides tap or swipe (a swipe never presses a button) and calls back here with the way to turn.
paddyGesture.Pager.attach(document,dir=>{S.more=false;S.hp=Math.max(0,Math.min(HS_PAGES-1,(S.hp||0)+dir));S.swiped=Date.now();render()},{filter:e=>!!(e.target.closest&&e.target.closest('.hs:not(.sv),.welc')),
 keyOk:()=>S.authed===true&&S.screen==='home'&&!S.sheet&&!S.saver&&!S.helpOpen&&!!document.querySelector('.hs:not(.sv)')});
// A picture that fails to load. Inline onerror attributes cannot run under the page's Content-Security-Policy, and error events do not
// bubble, so one listener on the way down (capture) handles every plate picture and library thumbnail.
document.addEventListener('error',e=>{const im=e.target;if(!im||im.tagName!=='IMG')return;
 if(im.classList.contains('rpic')){if(im.parentNode)im.parentNode.classList.remove('haspic');im.remove();plateFail()}
 else if(im.classList.contains('thumb'))im.style.visibility='hidden'},true);
document.addEventListener('click',e=>{if(S.swiped&&Date.now()-S.swiped<400)return;if(swallow){swallow=false;return}if(S.clean>Date.now())return;const a=e.target.closest('[data-act]');if(a&&!a.hasAttribute('data-hold')){play('tap');act(a.dataset.act,a.dataset.v,a.dataset.k)}});
document.addEventListener('input',e=>{if(e.target.dataset&&e.target.dataset.f&&S.al){S.al.form=S.al.form||{};S.al.form[e.target.dataset.f]=e.target.value;const mk=document.querySelector('[data-act=al][data-v=mk]');if(mk)mk.disabled=!formOk(S.al.form,true);const ad=document.querySelector('[data-act=al][data-v=addm]');if(ad)ad.disabled=!formOk(S.al.form,false);return}if('fan' in e.target.dataset){S.draftTouched=true;S.draft.f=+e.target.value;const l=document.querySelector('[data-fl]');if(l)l.textContent=e.target.value+'%'}});
document.addEventListener('pointerdown',e=>{if(e.target.matches('input[type=range]'))dragging=true});
document.addEventListener('pointerup',()=>{if(dragging){dragging=false;render()}});
// Hold to stop: web/gesture.js runs the 1.2 s hold with the ring, cancels it on movement or release, and sends 'paddyhold' when it completes.
document.addEventListener('paddyhold',()=>{S.sheet=null;if(S.role==='view'){toast('This screen is view only.',true);render();return}play('warn');cmd({action:'stop'});render()});
addEventListener('online',()=>{S.srv=true;render()});addEventListener('offline',()=>render());addEventListener('resize',fit);addEventListener('orientationchange',fit);dark.addEventListener&&dark.addEventListener('change',render);
fit();render();
let es=null;
setInterval(()=>{if(!document.hidden&&(S.conn==='offline'||S.mode==='printing'))render()},30000);
function start(){
 if(es)es.close();
 es=new EventSource('/api/events');
 es.onmessage=e=>sync(JSON.parse(e.data));
 es.onerror=async()=>{try{const r=await (await fetch('/api/session')).json();S.srv=true;if(!r.authed){S.authed=false;es.close()}}catch(e){S.srv=false;S.conn='offline'}render()};
}
(async()=>{try{const r=await (await fetch('/api/session')).json();S.open=r.open;S.authed=r.authed;S.role=r.role||'control'}catch(e){S.authed=true}render();if(S.authed){start();loadHist();if(location.hash==='#find')go('find')}})();
if('serviceWorker' in navigator)addEventListener('load',()=>navigator.serviceWorker.register('/sw.js').catch(()=>{}));
// Keep the screen on while Paddy is showing, like a dedicated printer display.
let wl=null;
async function wake(){try{if(S.off)return;if('wakeLock' in navigator&&document.visibilityState==='visible')wl=await navigator.wakeLock.request('screen')}catch(e){}}
document.addEventListener('visibilitychange',wake);document.addEventListener('pointerdown',wake,{once:true});wake();
