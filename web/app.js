'use strict';
const $=s=>document.querySelector(s);
const P={
 wifi:'<path d="M2 9a15 15 0 0 1 20 0M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0"/><circle cx="12" cy="19.5" r="1" fill="currentColor"/>',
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
 drop:'<path d="M12 3s6 6.500 6 11a6 6 0 0 1-12 0c0-4.500 6-11 6-11z"/>'
};
P.wifioff='<path d="M2 9a15 15 0 0 1 20 0M5 12.500a10 10 0 0 1 14 0M8.500 16a5 5 0 0 1 7 0"/><circle cx="12" cy="19.500" r="1" fill="currentColor"/><path d="M3 3l18 18"/>';
P.up='<path d="M5 15l7-7 7 7"/>';P.down='<path d="M5 9l7 7 7-7"/>';P.home='<path d="M4 11l8-7 8 7M6 10v10h12V10"/>';P.wrench='<path d="M14 6a4 4 0 0 0 5 5l-9 9a2 2 0 0 1-3-3l9-9a4 4 0 0 0-2-2z"/>';P.list='<path d="M8 6h12M8 12h12M8 18h12M4 6h.01M4 12h.01M4 18h.01"/>';P.move='<path d="M12 3v18M3 12h18M12 3l-3 3M12 3l3 3M12 21l-3-3M12 21l3-3M3 12l3-3M3 12l3 3M21 12l-3-3M21 12l-3 3"/>';
P.bell='<path d="M6 16V11a6 6 0 0 1 12 0v5l2 2H4zM10 21h4"/>';
P.camera2='<rect x="3" y="7" width="18" height="13" rx="3"/><circle cx="12" cy="13.5" r="3.5"/><path d="M8 7l1.5-3h5L16 7"/>';P.eye='<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>';P.sparkle='<path d="M12 3l2 6 6 2-6 2-2 6-2-6-6-2 6-2z"/>';
P.lock='<rect x="5" y="11" width="14" height="9" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/>';
const esc=t=>String(t).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const ago=iso=>{const m=Math.round((Date.now()-new Date(iso))/60000);return m<1?'just now':m<60?m+' min ago':m<1440?Math.round(m/60)+' h ago':Math.round(m/1440)+' days ago'};
const logo=(sz=64)=>`<svg class="logo" width="${sz}" height="${sz}" viewBox="0 0 64 64" fill="none"><circle cx="32" cy="32" r="22" stroke="var(--card2)" stroke-width="7"/><circle cx="32" cy="32" r="22" stroke="var(--acc)" stroke-width="7" stroke-linecap="round" stroke-dasharray="99.5 138.2" transform="rotate(-90 32 32)"/><circle cx="32" cy="32" r="5.4" fill="var(--text)"/></svg>`;
const brand=()=>`<div class="brand">${logo(72)}<div><b>Paddy</b><span>for Bambu Lab printers</span></div></div>`;
const ic=(n,s=40)=>`<svg class="ic" width="${s}" height="${s}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">${P[n]||''}</svg>`;
function org(w='100%'){return `<svg width="${w}" height="${w==='100%'?'100%':w}" viewBox="0 0 200 160" preserveAspectRatio="xMidYMid meet"><rect width="200" height="160" fill="#1a1c1f"/><polygon points="34,86 100,120 100,146 34,112" fill="#8b8e94"/><polygon points="100,120 166,86 166,112 100,146" fill="#6c6f75"/><polygon points="34,86 100,120 166,86 100,52" fill="#aeb1b7"/><polygon points="52,86 100,110 148,86 100,62" fill="#5a5d63"/><polygon points="34,86 34,60 100,26 166,60 166,86 100,52" fill="#9a9da3"/><polygon points="34,60 100,94 100,120 34,86" fill="#8b8e94" opacity="0"/><polygon points="52,62 100,38 148,62 100,86" fill="#55585e"/><line x1="76" y1="74" x2="124" y2="98" stroke="#aeb1b7" stroke-width="6"/><line x1="100" y1="62" x2="100" y2="110" stroke="#aeb1b7" stroke-width="6"/></svg>`}
function spoolSvg(c){return `<svg width="160" height="112" viewBox="0 0 160 112" style="display:block;margin:0 auto"><ellipse cx="80" cy="100" rx="64" ry="10" fill="#0005"/><rect x="20" y="36" width="120" height="58" rx="4" fill="${c}"/><ellipse cx="80" cy="94" rx="60" ry="14" fill="${c}"/><ellipse cx="80" cy="36" rx="60" ry="14" fill="${c}" stroke="#0004"/><path d="M26 50c20 8 88 8 108 0M26 66c20 8 88 8 108 0M26 82c20 8 88 8 108 0" stroke="#0003" stroke-width="3" fill="none"/><ellipse cx="80" cy="28" rx="64" ry="15" fill="#1b1c20"/><ellipse cx="80" cy="28" rx="24" ry="6.500" fill="#3c3f46"/><ellipse cx="80" cy="28" rx="13" ry="3.500" fill="#08080a"/></svg>`}
function printerArt(){return `<svg width="280" height="280" viewBox="0 0 300 300"><rect x="30" y="40" width="240" height="230" rx="18" fill="var(--card2)" stroke="var(--line)" stroke-width="4"/><rect x="50" y="62" width="200" height="170" rx="10" fill="#15171a"/><rect x="62" y="68" width="176" height="6" rx="3" fill="${S.light?'#cfe6ff':'#3b3e44'}"/><rect x="84" y="86" width="132" height="10" rx="3" fill="#43474e"/><rect x="132" y="96" width="36" height="26" rx="5" fill="#575b63"/><path d="M62 218h176l10 14H52z" fill="#8b9097"/><rect x="88" y="14" width="124" height="30" rx="8" fill="var(--card)" stroke="var(--line)" stroke-width="3"/>${AMS.map((a,i)=>`<circle cx="${112+i*28}" cy="29" r="8" fill="${a.c}" stroke="#7777" stroke-width="1.500"/>`).join('')}</svg>`}
let shownPct=null;
function ring(){const r=118,c=2*Math.PI*r,from=shownPct===null?S.pct:shownPct;return `<div class="ring m-${S.mode}"><svg viewBox="0 0 280 280"><circle cx="140" cy="140" r="${r}" fill="none" stroke="var(--card2)" stroke-width="26"/><circle class="arc" cx="140" cy="140" r="${r}" fill="none" stroke="currentColor" stroke-width="26" stroke-linecap="round" stroke-dasharray="${c}" style="stroke-dashoffset:${c*(1-from/100)}" data-off="${c*(1-S.pct/100)}" transform="rotate(-90 140 140)"/></svg><b>${S.pct}%</b></div>`}

/* ---------- live state ---------- */
const store=(k,d)=>{try{return localStorage.getItem('paddy.'+k)??d}catch(e){return d}};
const keep=(k,v)=>{try{localStorage.setItem('paddy.'+k,v)}catch(e){}};
let AMS=[];
const SPEEDS=['Silent','Standard','Sport','Ludicrous'];
let S={screen:'home',stack:[],mode:'idle',conn:'offline',theme:store('theme','dark'),tint:store('tint','1')==='1',anim:store('anim','1')==='1',light:false,
 nozzle:[0,0],bed:[0,0],chamber:0,fan:0,speed:2,pct:0,remain:0,layer:0,total:0,job:'',stage:0,sel:0,sheet:null,confirm:null,draft:null,overlays:true,dismissed:false,authed:null,role:'control',clean:0,cool:[],cooled:false,audit:null,snaps:null,al:null,people:[],askOn:false,errCode:'',alerts:[],sinfo:null,join:null,pend:[],srv:true,problem:'',lastSeen:0,open:false,pin:'',pinErr:'',devs:null,model:'',name:'',caps:{chamber:true},sound:store('sound','alerts'),units:store('units','C'),clock24:store('clock24','0')==='1',quiet:(()=>{try{return JSON.parse(store('quiet','')||'null')||{on:false,from:22,to:7}}catch(e){return{on:false,from:22,to:7}}})(),idleMin:+store('idle','5'),saver:false,lastTouch:Date.now(),hist:null,jog:10,prev:null,fw:'',wifi:'',err:'',cam:true};
const dark=matchMedia('(prefers-color-scheme: light)');
const eff=()=>S.theme!=='auto'?S.theme:(dark.matches?'light':'dark');
const busy=()=>['printing','heating','paused','lowfil','runout'].includes(S.mode);
const R=n=>Math.round(n);
const fmt=m=>{const h=Math.floor(m/60),mm=m%60;return h?`${h} h ${mm} m`:`${mm} min`};
const deg=v=>S.units==='F'?Math.round(v*9/5+32)+'°':v+'°';
const tstr=d=>d.toLocaleTimeString([],{hour:'numeric',minute:'2-digit',hour12:!S.clock24});
const rem=()=>S.hist&&S.hist.samples>=3?Math.round(S.remain*S.hist.ratio):S.remain;
const eta=()=>rem()?'Done at '+tstr(new Date(Date.now()+rem()*60000)):'';
const isQuiet=()=>{const q=S.quiet;if(!q.on)return false;const h=new Date().getHours();return q.from>q.to?(h>=q.from||h<q.to):(h>=q.from&&h<q.to)};

function coolText(){
 if(S.mode!=='done'&&S.mode!=='idle')return '';
 if(S.cooled||(S.mode==='done'&&S.bed[0]<=35))return S.mode==='done'?'The plate is cool. Ready to take off.':'';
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
 S.srv=true;S.problem=d.problem||'';S.lastSeen=(d.lastSeen||0)*1000;S.conn=d.online?'ok':'offline';
 S.caps=d.caps||{chamber:true};S.askOn=!!d.askAlerts;S.printId=d.printId||'';
 if(d.askAlerts&&S.authed&&!S.sheet&&(Date.now()/1000-(+d.printId||0))<600){S.sheet='alerts';S.al={step:'ask',intent:'print'}}
 else if(!d.askAlerts&&S.sheet==='alerts'&&S.al&&S.al.intent==='print'&&(S.al.step==='ask'||S.al.step==='pick'))S.sheet=null;
 S.errCode=d.errorCode||'';S.alerts=d.alerts||[];S.model=d.model;S.name=d.name||d.model;S.fw=d.firmware||'';S.wifi=d.wifi||'';S.err=d.error||'';
 let m={printing:'printing',prepare:'heating',paused:'paused',done:'done'}[d.phase]||'idle';
 AMS=(d.trays||[]).map(t=>({t:t.type||'Empty',n:'',c:t.color||'#555',r:t.remain,low:t.remain>=0&&t.remain<=12,act:t.active}));
 const low=AMS.findIndex(a=>a.act&&a.low);
 if(m==='paused'&&d.error)m='runout';
 if(m==='printing'&&low>=0&&!S.dismissed){m='lowfil';S.sel=low}
 if(m!=='printing'&&m!=='lowfil')S.dismissed=false;
 if(m==='runout'){const i=AMS.findIndex(a=>a.act);if(i>=0)S.sel=i}
 cue(d,m);
 if(m==='printing'||m==='heating'){S.cool=[];S.cooled=false}
 else if((m==='done'||m==='idle')&&d.bed.now>35){const t=Date.now(),c=S.cool;if(!c.length||t-c[c.length-1].t>15000){c.push({t,b:d.bed.now});if(c.length>12)c.shift()}}
 else if(d.bed.now>0&&d.bed.now<=35&&S.cool.length){S.cool=[];S.cooled=true;play('success')}
 S.mode=m;S.light=d.light;S.nozzle=[R(d.nozzle.now),R(d.nozzle.target)];S.bed=[R(d.bed.now),R(d.bed.target)];
 S.chamber=R(d.chamber.now);S.fan=d.fanPart;S.speed=d.speed;S.pct=d.percent;S.remain=d.minutes;S.layer=d.layer;S.total=d.layers;
 S.job=d.job||'Print';
 const bedOk=S.bed[1]>0&&S.bed[0]>=S.bed[1]-3,nzOk=S.nozzle[1]>0&&S.nozzle[0]>=S.nozzle[1]-3;
 S.stage=bedOk?(nzOk?3:2):0;
 if(!S.draftTouched&&S.screen==='controls')S.draft={n:S.nozzle[1],b:S.bed[1],f:S.fan,s:S.speed};
 render();
}
let toastT;
function toast(t,info){let e=document.getElementById('toast');if(!e){e=document.createElement('div');e.id='toast';e.className='toast';$('#wrap').appendChild(e)}e.className='toast'+(info?' info':'');e.textContent=t;e.style.opacity=1;clearTimeout(toastT);toastT=setTimeout(()=>e.style.opacity=0,4000)}
/* ---------- tones (Web Audio, no files) ---------- */
let AC=null;
function audio(){try{AC=AC||new(window.AudioContext||window.webkitAudioContext)();if(AC.state==='suspended')AC.resume()}catch(e){}return AC}
const TONES={success:[[659,0,.16],[880,.14,.3]],warn:[[587,0,.14],[587,.22,.14]],error:[[330,0,.22],[247,.2,.4]],tap:[[1200,0,.04,.06]]};
function play(n){
 if(S.sound==='off'||(n==='tap'&&S.sound!=='all')||(isQuiet()&&n!=='error'))return;
 const c=audio();if(!c||c.state!=='running')return;
 const t0=c.currentTime+.02;
 TONES[n].forEach(([f,st,d,g=.18])=>{const o=c.createOscillator(),v=c.createGain();o.type='sine';o.frequency.value=f;v.gain.setValueAtTime(0,t0+st);v.gain.linearRampToValueAtTime(g,t0+st+.01);v.gain.exponentialRampToValueAtTime(.0001,t0+st+d);o.connect(v);v.connect(c.destination);o.start(t0+st);o.stop(t0+st+d+.05)});
}
function cue(d,m){ // choose a tone when the printer's state changes
 const p=S.prev;S.prev={mode:m,conn:d.online,phase:d.phase};if(!p)return;
 if(m==='done'&&p.mode!=='done')play('success');
 else if(m==='runout'&&p.mode!=='runout')play('error');
 else if(d.phase==='failed'&&p.phase!=='failed')play('error');
 else if(m==='lowfil'&&p.mode!=='lowfil')play('warn');
 else if(p.conn&&!d.online)play('warn');
}
const H={'X-Paddy':'1','Content-Type':'application/json'};
async function cmd(o){try{const r=await fetch('/api/cmd',{method:'POST',headers:H,body:JSON.stringify(o)});if(r.status===401){S.authed=false;render();return}if(!r.ok){play('error');toast((await r.text()).trim())}}catch(e){play('error');toast("Can't reach Paddy. Check the server is running.")}}
const deviceName=()=>{const u=navigator.userAgent;return /iPhone/.test(u)?'iPhone':/iPad/.test(u)?'iPad':/Android/.test(u)?'Android':/Mac/.test(u)?'Mac':/Windows/.test(u)?'Windows PC':/Linux/.test(u)?'Linux':'Screen'};
async function login(){try{const r=await fetch('/api/login',{method:'POST',headers:H,body:JSON.stringify({pin:S.pin,name:deviceName()})});if(r.ok){S.authed=true;S.cam=true;S.pin='';S.pinErr='';await loadSession();loadHist();start()}else{S.pinErr=(await r.text()).trim();S.pin='';play('error')}}catch(e){S.pinErr="Can't reach Paddy. Check the server is running."}render()}
async function askJoin(){try{const r=await fetch('/api/pair/request',{method:'POST',headers:H,body:JSON.stringify({name:deviceName()})});if(!r.ok){S.pinErr=(await r.text()).trim();render();return}const j=await r.json();S.join={id:j.id,code:j.code};S.pinErr='';render();pollJoin()}catch(e){S.pinErr="Can't reach Paddy. Check the server is running.";render()}}
async function pollJoin(){const j=S.join;if(!j)return;try{const r=await (await fetch('/api/pair/poll?id='+j.id)).json();if(S.join!==j)return;if(r.status==='approved'){S.join=null;S.authed=true;S.cam=true;play('success');await loadSession();loadHist();start();render();return}if(r.status==='denied'||r.status==='expired'){S.join=null;S.pinErr=r.status==='denied'?'That screen said no.':'The request timed out. Try again.';play('error');render();return}}catch(e){}setTimeout(pollJoin,2000)}
async function loadPend(){if(!S.authed||S.open)return;try{const r=await fetch('/api/pair/pending');if(!r.ok)return;const l=await r.json();if(l.length>S.pend.length){toast('A screen wants to join. Open Settings, then Signed-in screens.',true);play('warn')}S.pend=l;render()}catch(e){}}
setInterval(()=>{if(S.clean){if(Date.now()>=S.clean)S.clean=0;render()}},500);
setInterval(loadPend,4000);setInterval(()=>{if(S.authed)loadHist()},300000);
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
   if(a.next==='subscribe'){const p=await post('/api/people/subscribe',{id:a.person.id,pin:a.pin,always:!!a.always,milestones:!!a.mile});a.person=p;if(!p.methods.length){a.step='method';a.form={type:'ntfy',target:''}}else{S.sheet=null;toast("You'll get alerts about "+S.job+'.',true)}}
   else if(a.next==='test'){await post('/api/people/test',{id:a.person.id,pin:a.pin});S.sheet=null;toast('Test sent. Check your phone.',true)}
   else if(a.next==='remove'){await post('/api/people/remove',{id:a.person.id,pin:a.pin});S.sheet=null;await loadPeople();toast('Removed '+a.person.name+'.',true)}
   else if(a.next==='addway'){a.step='method';a.form={type:'ntfy',target:''}}
   break}
  case 'mk':{const f=a.form||{};const r=await post('/api/people/create',{name:f.name||'',pin:f.pin||'',type:f.type==='none'?'':f.type,target:f.target||''});a.person=r.person;a.pin=f.pin;a.made=r.method;a.step='made';
   if(a.intent==='print'){await post('/api/people/subscribe',{id:r.person.id,pin:f.pin,always:false})}
   await loadPeople();break}
  case 'addm':{const f=a.form||{};const r=await post('/api/people/method',{id:a.person.id,pin:a.pin,type:f.type,target:f.target||''});a.made=r.method;a.step='made';await loadPeople();break}
  case 'test2':await post('/api/people/test',{id:a.person.id,pin:a.pin});toast('Test sent. Check your phone.',true);break;
 }}catch(e){a.err=e.message}
 render();
}
async function loadSession(){try{const r=await (await fetch('/api/session')).json();S.role=r.role||'control'}catch(e){}}
async function loadAudit(){try{const r=await fetch('/api/audit');if(r.ok){S.audit=await r.json();render()}}catch(e){}}
async function loadSnaps(){try{const r=await fetch('/api/snapshots');if(r.ok){S.snaps=await r.json();render()}}catch(e){}}
async function loadHist(){try{const r=await fetch('/api/history');if(r.ok){S.hist=await r.json();render()}}catch(e){}}
async function loadInfo(){try{const r=await fetch('/api/server');if(r.ok){S.sinfo=await r.json();render()}}catch(e){}}
async function loadDevs(){try{const r=await fetch('/api/devices');if(r.ok){S.devs=await r.json();render()}}catch(e){}}

/* ---------- parts ---------- */
const topbar=(right='')=>`<div class="top"><div class="stat"><span class="dot" style="background:${S.conn==='ok'?'var(--ok)':'var(--err)'}"></span>${S.conn==='ok'?'Online':'Offline'}${S.name?`<span class="pname">${esc(S.name)}</span>`:''}${S.role==='view'?'<span class="viewchip">View only</span>':''}</div><span class="sp"></span>${right}</div>`;
const stale=()=>S.mode==='printing'&&S.conn==='ok'&&S.lastSeen&&Date.now()-S.lastSeen>45000;
const homeTop=()=>topbar(`${stale()?`<span class="stalechip">Updated ${Math.round((Date.now()-S.lastSeen)/60000)||1} min ago</span>`:''}${S.alerts.length?`<button class="chipbtn" data-act="go" data-v="notices">${ic('warn',32)}${S.alerts.length} ${S.alerts.length>1?'notices':'notice'}</button>`:''}<button class="ibtn ${S.light?'sel':''}" data-act="light">${ic('bulb',44)}</button><button class="ibtn" data-act="go" data-v="settings">${ic('gear',44)}</button>`);
const sub=(t,right='')=>`<div class="top"><button class="ibtn" data-act="back">${ic('left',44)}</button><div class="ttl">${t}</div><span class="sp"></span>${right}</div>`;
const onl=()=>`<div class="stat" style="font-size:30px"><span class="dot"></span>Online</div>`;
const tileB=(i,l,v)=>`<button class="tile" data-act="go" data-v="controls"><span class="dim">${ic(i,48)}</span><div><span class="lbl">${l}</span><b>${deg(v)}</b></div></button>`;
const tilesRow=()=>`<div class="tiles">${tileB('nozzle','Nozzle',S.nozzle[0])}${tileB('heat','Bed',S.bed[0])}${S.caps.chamber?tileB('chamber','Chamber',S.chamber):''}</div>`;
const camBox=cls=>S.cam?`<span data-cam="${cls}"></span>`:`<div class="nocam">Camera not available</div>`;

/* ---------- screens ---------- */
function home(){
 if(S.mode==='lowfil'||S.mode==='runout')return alertScr();
 if(S.mode==='done')return doneScr();
 if(S.mode==='idle')return `<div class="scr">${homeTop()}<div class="mid"><div class="breathe" style="width:280px;flex:none">${printerArt()}</div><div class="grow"><div class="big" style="font-size:96px">Ready<small>${esc(coolText()||'Start a print from your slicer')}</small></div></div></div>${tilesRow()}<div class="acts"><button class="btn pri f1" data-act="go" data-v="filaments">${ic('spool',40)}Filaments</button><button class="btn f1" data-act="go" data-v="controls">${ic('fan',40)}Controls</button><button class="btn f1" data-act="go" data-v="move">${ic('move',40)}Move</button></div></div>`;
 const heat=S.mode==='heating',paused=S.mode==='paused';
 const steps=['Warming the build plate','Checking the bed is level','Cleaning the nozzle','Warming the nozzle'];
 const left=heat?`<div class="steps grow">${steps.map((s,i)=>`<div class="st ${i<S.stage?'done':i===S.stage?'now':''}"><span class="o">${i<S.stage?ic('check',26):''}</span>${s}</div>`).join('')}</div>`:
  `${ring()}<div class="grow"><div class="jn">${S.job}</div><div class="big">${fmt(rem())}<small>remaining · ${eta()}</small></div><span class="pill ${paused?'warn':''}">${paused?'Paused':'Printing'}</span></div>`;
 const cam=`<button class="prev" data-act="go" data-v="camera">${camBox('sq')}<span class="cm">${ic('camera',34)}</span></button>`;
 const acts=`<div class="acts">${heat?'':paused?`<button class="btn pri f2" data-act="resume">${ic('play',38)}Resume</button>`:`<button class="btn pri f2" data-act="ask" data-v="pause">${ic('pause',38)}Pause</button>`}<button class="btn f1" data-act="stopask">${ic('stop',34)}Stop</button><span class="gapx"></span><button class="btn out f1" data-act="go" data-v="details">Details${ic('right',34)}</button></div>`;
 return `<div class="scr">${homeTop()}<div class="mid">${left}${cam}</div>${tilesRow()}${acts}</div>`}
function alertScr(){
 const low=S.mode==='lowfil',c=low?'warn':'err',a=AMS[S.sel],rem=a&&a.r>=0?a.r+'% left on this spool.':'Check the spool.';
 const jr=`<div class="jrow"><div class="th">${org()}</div><div class="grow"><b>${S.job} · ${S.pct}%</b><div class="pbar"><i style="width:${S.pct}%"></i></div></div></div>`;
 const btns=low?`<button class="btn pri f1" data-act="dismiss">Continue</button><button class="btn f1" data-act="go" data-v="filaments">Filaments</button>`:`<button class="btn pri f1" data-act="resume">Resume print</button><button class="btn f1" data-act="ask" data-v="cancel">Cancel print</button>`;
 return `<div class="scr"><div class="alert ${c}"><h1>${ic(low?'warn':'alert',64)}${low?'Filament is running low':'Print paused'}</h1>${low?`<p>${rem}</p>`:`<p class="${(S.err||'').length>110?'long':''}">${esc(S.err||'The printer needs attention.')}</p><p class="s">${S.errCode?'Code '+esc(S.errCode)+'. ':''}The print is paused safely. Fix the problem, then resume.</p>`}<span class="sp"></span>${jr}<div class="row" style="gap:28px;margin-top:6px">${btns}</div></div></div>`}
const confetti=()=>Array.from({length:10},(_,i)=>{const a=i*36*Math.PI/180,c=['var(--acc)','var(--ok)','var(--warn)','var(--err)'][i%4];return `<i class="cf" style="--x:${Math.round(Math.cos(a)*118)}px;--y:${Math.round(Math.sin(a)*118)}px;background:${c}"></i>`}).join('');
function doneScr(){return `<div class="scr" style="align-items:stretch"><div style="display:flex;align-items:center;justify-content:center;gap:24px;height:96px;flex:none;color:var(--ok)"><span class="okpulse">${ic('check',84)}${confetti()}</span><div class="big2" style="color:var(--text)">Print complete</div></div><div style="flex:1;min-height:0;display:flex;justify-content:center"><div style="width:440px;height:100%;border-radius:28px;overflow:hidden">${org()}</div></div><div class="dim" style="text-align:center;font-size:38px">${S.job}</div><div class="dim" style="text-align:center;font-size:32px;min-height:40px">${esc(coolText())}</div><div class="acts"><button class="btn pri f1" data-act="done">Done</button><span class="gapx"></span><button class="btn out f1" data-act="go" data-v="details">View details${ic('right',34)}</button></div></div>`}
function details(){
 const done=S.mode==='done',el=S.pct>0&&S.pct<100?Math.round(S.remain*S.pct/(100-S.pct)):0;
 const cell=(i,l,v)=>`<div class="dc"><span class="dim">${ic(i,40)}</span><span class="lbl">${l}</span><b>${v}</b></div>`;
 return `<div class="scr">${sub('Print details',onl())}<div class="card row" style="padding:14px 22px;gap:26px"><div style="width:130px;height:130px;border-radius:20px;overflow:hidden;flex:none">${org()}</div><div class="grow"><div class="jn" style="font-size:46px">${S.job}</div><div class="row" style="gap:18px;margin-top:6px"><span class="pill ${S.mode==='paused'?'warn':done?'ok':''}" style="margin:0">${done?'Complete':S.mode==='paused'?'Paused':busy()?'Printing':'Idle'}</span><span style="font-size:34px" class="dim">${done||!busy()?'':fmt(S.remain)+' remaining'}</span></div></div></div>
 <div class="dg">${cell('clock','Elapsed',el?fmt(el):'-')}${cell('pulse','Progress',S.pct+'%')}${cell('layers','Layers',S.layer+' / '+S.total)}${S.caps.chamber?cell('chamber','Chamber',deg(S.chamber)):cell('spool','Filament',AMS.length?AMS.map(a=>a.t).join(' '):'-')}${cell('nozzle','Nozzle',deg(S.nozzle[0]))}${cell('heat','Bed',deg(S.bed[0]))}</div>
 <button class="btn out" style="width:100%;margin-top:auto;height:96px;flex:none" data-act="go" data-v="camera">${ic('camera',40)}View camera</button></div>`}
function camera(){
 const o=S.overlays,run=S.mode==='paused'||S.mode==='runout';
 return `<div class="cam" data-act="ovt">${camBox('full')}${o?`<div class="ov t"><div class="glass row" style="flex:1;height:96px;padding:0 12px;gap:20px"><button class="ibtn" style="background:transparent" data-act="back">${ic('left',44)}</button><div style="font-size:40px;font-weight:700">Live camera</div><span class="sp"></span><div class="stat" style="font-size:30px"><span class="dot"></span>${S.conn==='ok'?'Online':'Offline'}</div></div><button class="ibtn ${S.light?'sel':''}" data-act="light">${ic('bulb',44)}</button></div>
 <div class="ov b"><div class="glass row" style="flex:1;height:112px;padding:0 20px 0 36px;gap:24px"><div class="grow"><div style="font-size:34px;margin-bottom:12px">${busy()?S.job+' · '+S.pct+'%':'Idle'}</div><div class="pbar"><i style="width:${S.pct}%"></i></div></div>${busy()?`<button class="ibtn" style="background:rgba(255,255,255,.12)" data-act="${run?'resume':'ask'}" data-v="pause">${ic(run?'play':'pause',44)}</button>`:''}<button class="ibtn" style="background:rgba(255,255,255,.12)" data-act="ovt">${ic('expand',44)}</button></div></div>`:''}</div>`}
function filaments(){
 if(!AMS.length)return `<div class="scr">${sub('Filaments',onl())}<div class="nocam" style="position:static;flex:1;color:var(--dim)">No AMS found.<br>Filament shows here when the printer reports one.</div></div>`;
 return `<div class="scr">${sub('Filaments',onl())}<div class="slots">${AMS.map((a,i)=>`<button class="slot ${S.sel===i?'sel':''}" data-act="slot" data-v="${i}">${a.low?'<span class="badge">Low</span>':''}${spoolSvg(a.c)}<span class="lbl">Slot ${i+1}</span><span class="nm">${a.t}</span><div class="mini"><i style="width:${Math.max(a.r,0)}%;${a.low?'background:var(--err)':''}"></i></div><span class="lbl">${a.r>=0?a.r+'% left':'Unknown'}</span></button>`).join('')}</div></div>`}
function controls(){
 const d=S.draft||{n:S.nozzle[1],b:S.bed[1],f:S.fan,s:S.speed};
 const chg=d.n!==S.nozzle[1]||d.b!==S.bed[1]||d.f!==S.fan||d.s!==S.speed;
 const pn=(k,t,i,cur)=>`<div class="card pn"><h3>${ic(i,40)}${t}</h3><div class="cv"><div><span class="lbl">Current</span><div class="n">${deg(cur)}</div></div><div><span class="lbl">Target</span><div class="n">${deg(d[k])}</div></div></div><div class="row" style="gap:20px"><button class="btn f1" data-act="step" data-k="${k}" data-v="-5">${ic('minus',44)}</button><button class="btn pri f1" data-act="step" data-k="${k}" data-v="5">${ic('plus',44)}</button></div></div>`;
 return `<div class="scr" style="gap:22px">${sub('Printer controls',`<button class="btn sm" data-act="go" data-v="move">${ic('move',34)}Move</button>`)}<div class="row" style="align-items:stretch;gap:24px">${pn('n','Nozzle','nozzle',S.nozzle[0])}${pn('b','Bed','heat',S.bed[0])}</div>
 <div class="row" style="gap:20px"><button class="btn sm ${d.n===215&&d.b===60?'sel':''}" data-act="pre" data-v="pla">PLA</button><button class="btn sm ${d.n===250&&d.b===70?'sel':''}" data-act="pre" data-v="petg">PETG</button><button class="btn sm" data-act="pre" data-v="cool">Cooldown</button><div class="card row grow" style="height:92px;padding:0 24px;gap:20px">${ic('fan',40)}<span style="font-size:32px">Fan <b data-fl>${d.f}%</b></span><input type="range" min="0" max="100" step="10" value="${d.f}" data-fan></div></div>
 <div class="row" style="gap:16px">${SPEEDS.map((n,i)=>`<button class="btn sm ${d.s===i+1?'sel':''}" data-act="spd" data-v="${i+1}" style="padding:0 22px">${n}</button>`).join('')}<span class="sp"></span><button class="btn sm pri" data-act="apply" ${chg?'':'disabled'}>Apply update</button></div></div>`}
function joinScr(){return `<div class="scr" style="align-items:center;justify-content:center"><div class="pinwrap"><div class="pintxt">${brand()}<div class="big2">Approve this screen</div><div class="dim" style="font-size:30px;margin-top:8px;line-height:1.35">On a screen that is already signed in, open Settings, then Signed-in screens, and tap Approve.</div><div class="pcode">${esc(S.join.code)}</div><div class="dim" style="font-size:28px">Check that the code matches.</div><div class="retry" style="margin-top:22px">Waiting<span class="dots"><i></i><i></i><i></i></span></div></div><div style="display:flex;flex-direction:column;gap:20px;min-width:300px"><button class="btn" data-act="canceljoin">Cancel</button></div></div></div>`}
function saverScr(){
 const d=new Date(),hm=S.clock24?d.toLocaleTimeString([],{hour:'2-digit',minute:'2-digit',hour12:false}):d.toLocaleTimeString([],{hour:'numeric',minute:'2-digit',hour12:true}).replace(/\s?[AP]M/i,'');
 const ap=S.clock24?'':(d.getHours()<12?'AM':'PM');
 let line;
 if(S.conn!=='ok')line='Printer offline';
 else if(busy())line=`${esc(S.job)} · ${S.pct}% · ${fmt(rem())} left`;
 else if(S.mode==='done')line='Print complete';
 else line='Ready';
 const bar=busy()&&S.conn==='ok'?`<div class="saverbar"><i style="width:${S.pct}%"></i></div>`:'';
 return `<div class="scr saver" style="align-items:center;justify-content:center"><div class="sclock">${hm}<small>${ap}</small></div><div class="sline">${line}</div>${bar}<div class="sname">${esc(S.name)}</div></div>`}
function loginScr(){
 if(S.join)return joinScr();
 const dots=Array.from({length:Math.max(6,S.pin.length)},(_,i)=>`<i class="${i<S.pin.length?'on':''}"></i>`).join('');
 const keys=[1,2,3,4,5,6,7,8,9].map(n=>`<button class="btn" data-act="pin" data-v="${n}">${n}</button>`).join('')+`<button class="btn" data-act="pinx">${ic('left',40)}</button><button class="btn" data-act="pin" data-v="0">0</button><button class="btn pri" data-act="pingo" ${S.pin.length<6?'disabled':''}>${ic('check',40)}</button>`;
 return `<div class="scr" style="align-items:center;justify-content:center"><div class="pinwrap"><div class="pintxt">${brand()}<div class="big2">Enter your PIN</div><div class="dim" style="font-size:30px;margin-top:8px">The PIN you were shown when Paddy first started.</div><div class="pdots">${dots}</div><div class="pinerr">${esc(S.pinErr)}</div><button class="btn out" style="margin-top:6px" data-act="askjoin">Ask a signed-in screen</button></div><div class="pad">${keys}</div></div></div>`}
function notices(){return `<div class="scr">${sub('Printer notices')}<div class="list">${S.alerts.map(a=>`<div class="li" style="height:auto;min-height:92px;padding:14px 26px;gap:18px;align-items:flex-start"><span style="color:var(--warn);margin-top:4px">${ic('warn',40)}</span><div class="grow"><div style="font-size:32px;line-height:1.3">${esc(a.text)}</div><div class="lbl">Code ${esc(a.code)}</div></div></div>`).join('')||'<div class="lbl">No notices.</div>'}</div></div>`}
function activity(){
 const l=S.audit;if(!l)return `<div class="scr">${sub('Activity')}<div class="lbl">Loading...</div></div>`;
 return `<div class="scr">${sub('Activity')}<div class="list" style="gap:12px">${l.slice(0,PT?10:5).map(e=>`<div class="li" style="height:auto;min-height:84px;padding:10px 26px"><div class="grow"><b>${esc(e.who)}</b> ${esc(e.what)}<div class="lbl">${ago(e.at)}</div></div></div>`).join('')||'<div class="lbl">Nothing yet. Pauses, stops and other changes show up here.</div>'}</div></div>`}
const snapDate=w=>{const m=/^(\d{4})(\d\d)(\d\d)-(\d\d)(\d\d)(\d\d)$/.exec(w||'');return m?new Date(+m[1],+m[2]-1,+m[3],+m[4],+m[5],+m[6]):new Date()};
function photos(){
 const l=S.snaps;if(!l)return `<div class="scr">${sub('Photos')}<div class="lbl">Loading...</div></div>`;
 const word={done:'finished',failed:'failed',runout:'ran out of filament'};
 return `<div class="scr">${sub('Photos')}<div class="pgrid">${l.slice(0,PT?8:6).map(p=>`<button class="ph" data-act="photo" data-v="${esc(p.name)}"><img src="/api/snapshots/get?name=${encodeURIComponent(p.name)}" alt=""><span>${esc((p.job||'Print').replace(/-/g,' '))} ${word[p.label]||p.label}<small>${ago(snapDate(p.when))}</small></span></button>`).join('')||'<div class="lbl">No photos yet. Paddy takes one when a print finishes or fails.</div>'}</div></div>`}
function cleanScr(){const left=Math.max(0,Math.ceil((S.clean-Date.now())/1000));return `<div class="scr" style="align-items:center;justify-content:center;text-align:center"><div class="big2">Cleaning mode</div><div class="cnt">${left}</div><div class="dim" style="font-size:34px">Touch is off. Wipe the screen.</div></div>`}
function devices(){
 const pend=S.pend.map(p=>`<div class="li" style="height:auto;min-height:92px;padding:14px 30px;gap:18px;background:var(--warnbg)"><div class="grow"><b>${esc(p.name)} wants to join</b><div class="lbl">Code <b style="color:var(--text);font-size:38px;letter-spacing:4px">${esc(p.code)}</b> · from ${esc(p.ip)}</div></div><button class="btn sm" data-act="deny" data-v="${p.id}">Deny</button><button class="btn sm" data-act="approve" data-v="${p.id}" data-k="view">View only</button><button class="btn sm pri" data-act="approve" data-v="${p.id}" data-k="control">Approve</button></div>`).join('');
 return `<div class="scr">${sub('Signed-in screens')}<div class="list">${pend}${(S.devs||[]).map(d=>`<div class="li" style="height:auto;min-height:92px;padding:14px 30px;gap:18px"><div class="grow"><b>${esc(d.name)}</b>${d.current?' <span class="pill" style="margin:0 0 0 10px;font-size:24px;padding:4px 14px">This screen</span>':''}<div class="lbl">${d.role==='view'?'View only · ':''}Last used ${ago(d.lastSeen)}</div></div>${d.current||S.role!=='control'?'':`<button class="btn sm" data-act="setrole" data-v="${d.id}" data-k="${d.role==='view'?'control':'view'}">${d.role==='view'?'Give control':'View only'}</button>`}<button class="btn sm ${d.current?'':'dng'}" data-act="rmdev" data-v="${d.id}" data-k="${d.current?1:0}">${d.current?'Sign out':'Remove'}</button></div>`).join('')||'<div class="lbl">Loading...</div>'}</div></div>`}
function settings(){
 const rows=[['printer','Printer controls','controls'],['move','Move & extrude','move'],['spool','Filaments','filaments'],['list','History','history'],['bell','Alert people','alertppl'],['pulse','Activity','activity'],['camera2','Photos','photos'],['sparkle','Clean screen','clean'],['wrench','Maintenance','maint'],['sound','Display','display'],['sound','Sounds & units','sounds'],['net','Printer & server','network']].concat(S.open?[]:[['lock','Signed-in screens'+(S.pend.length?' ('+S.pend.length+' waiting)':''),'devices']]);
 return `<div class="scr"><div class="top"><button class="ibtn" data-act="back">${ic('left',44)}</button><div class="ttl" style="flex:1;text-align:center;margin-right:88px">Settings</div></div><div class="list grid">${rows.map(r=>`<button class="li" data-act="go" data-v="${r[2]}">${ic(r[0],44)}<span class="grow">${r[1]}</span>${ic('right',34)}</button>`).join('')}</div></div>`}
const seg=(act,cur,opts)=>`<div class="seg">${opts.map(o=>`<button class="btn sm ${String(cur)===String(o[0])?'sel':''}" data-act="${act}" data-v="${o[0]}">${o[1]}</button>`).join('')}</div>`;
const card=(label,ctl,note)=>`<div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:16px"><span style="font-size:34px">${label}</span>${ctl}</div>${note?`<div class="lbl" style="margin-top:10px">${note}</div>`:''}</div>`;
const tog=(act,on)=>`<button class="tg ${on?'on':''}" data-act="${act}"></button>`;
function display(){return `<div class="scr" style="gap:14px">${sub('Display')}${card('Theme',seg('theme',S.theme,[['dark','Dark'],['light','Light'],['auto','Auto']]),S.theme==='auto'?`Following this device. Using ${eff()} now.`:'')}${card('Idle screen',seg('idle',S.idleMin,[[0,'Off'],[2,'2 min'],[5,'5 min'],[10,'10 min']]),'A big clock and progress after the screen sits untouched.')}${card('Glow the screen by status',tog('tint',S.tint))}${card('Animations',tog('anim',S.anim))}</div>`}
function sounds(){const q=S.quiet,pad=h=>String(h).padStart(2,'0')+':00';
 const step=(k,l)=>`<span style="font-size:30px">${l}</span><div class="seg"><button class="btn sm" data-act="qh" data-k="${k}" data-v="-1">${ic('minus',34)}</button><b class="hrs">${pad(q[k])}</b><button class="btn sm" data-act="qh" data-k="${k}" data-v="1">${ic('plus',34)}</button></div>`;
 const quiet=`<div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:16px"><span style="font-size:34px">Quiet hours</span>${tog('quiet',q.on)}</div>${q.on?`<div class="row hr" style="justify-content:space-between;flex-wrap:nowrap;gap:16px;margin-top:12px">${step('from','From')}${step('to','To')}</div><div class="lbl" style="margin-top:8px">Only error tones play in this window.</div>`:''}</div>`;
 const half=(label,ctl)=>`<div class="card grow"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:12px"><span style="font-size:32px">${label}</span>${ctl}</div></div>`;
 return `<div class="scr" style="gap:14px">${sub('Sounds & units')}${card('Sounds',seg('sound',S.sound,[['off','Off'],['alerts','Alerts'],['all','All taps']]),'Alerts: done, warning, error. All taps: a tick on every button.')}${quiet}<div class="row hv" style="gap:14px;flex-wrap:nowrap">${half('Temperature',seg('units',S.units,[['C','°C'],['F','°F']]))}${half('Clock',seg('clock',S.clock24?'24':'12',[['12','12 h'],['24','24 h']]))}</div></div>`}
function history(){
 const h=S.hist;if(!h)return `<div class="scr">${sub('History')}<div class="lbl">Loading...</div></div>`;
 const t=h.totals,fmtH=x=>x<10?x.toFixed(1)+' h':Math.round(x)+' h';
 const stat=(l,v)=>`<div class="card grow" style="text-align:center"><span class="lbl">${l}</span><div style="font-size:56px;font-weight:700">${v}</div></div>`;
 const dur=sec=>{const m=Math.round(sec/60);return m<60?m+' min':Math.floor(m/60)+' h '+m%60+' m'};
 const rows=h.prints.slice(0,PT?9:3).map(p=>`<div class="li" style="height:auto;min-height:84px;padding:10px 26px;gap:16px"><div class="grow" style="min-width:0"><b style="display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(p.name)}</b><div class="lbl">${ago(p.end)} &middot; ${dur(p.seconds)}</div></div><span class="pill ${p.result==='done'?'ok':'warn'}" style="margin:0">${p.result==='done'?'Done':p.result==='failed'?'Failed':'Stopped'}</span></div>`).join('');
 return `<div class="scr" style="gap:14px">${sub('History')}<div class="row" style="gap:16px;flex-wrap:nowrap">${stat('Prints',t.prints)}${stat('Print time',fmtH(t.hours))}${stat('Succeeded',t.prints?t.successPct+'%':'-')}</div><div class="list">${rows||'<div class="lbl">No prints yet. Finished prints show up here.</div>'}</div></div>`}
function maint(){
 const h=S.hist;if(!h)return `<div class="scr">${sub('Maintenance')}<div class="lbl">Loading...</div></div>`;
 const rows=h.maintenance.map(m=>{const pct=Math.min(100,Math.round(m.sinceHours/m.hours*100)),left=Math.max(0,m.hours-m.sinceHours),c=m.due?'var(--err)':m.soon?'var(--warn)':'var(--acc)';return `<div class="li" style="height:auto;min-height:92px;padding:10px 26px;gap:18px"><div class="grow" style="min-width:0"><b style="display:block">${esc(m.name)}</b><div class="mini" style="margin:8px 0 4px"><i style="width:${pct}%;background:${c}"></i></div><div class="lbl">${m.due?'Due now':Math.round(left)+' print hours left'}</div></div><button class="btn sm ${m.due?'pri':''}" data-act="mdone" data-v="${m.id}">Done</button></div>`}).join('');
 return `<div class="scr" style="gap:12px">${sub('Maintenance')}<div class="list grid" style="gap:12px">${rows}</div><div class="lbl">Based on print hours. Intervals are suggestions: check Bambu's maintenance guide.</div></div>`}
function move(){
 const idle=S.conn==='ok'&&(S.mode==='idle'||S.mode==='done'),dis=idle?'':'disabled',st=S.jog;
 const j=(a,v,lab)=>`<button class="btn jog" ${dis} data-act="jog" data-k="${a}" data-v="${v}">${lab}</button>`;
 return `<div class="scr" style="gap:14px">${sub('Move & extrude',onl())}${idle?'':'<div class="lbl" style="color:var(--warn)">Wait until the printer is idle to move it.</div>'}<div class="mv"><div class="pad3"><span></span>${j('Y',st,'Y+')}<span></span>${j('X',-st,'X−')}<button class="btn jog" ${dis} data-act="homeall">${ic('home',44)}</button>${j('X',st,'X+')}<span></span>${j('Y',-st,'Y−')}<span></span></div><div class="zcol">${j('Z',st,'Z+')}${j('Z',-st,'Z−')}</div><div class="zcol"><button class="btn jog" ${dis} data-act="ext" data-v="${Math.min(st,50)}">Extrude</button><button class="btn jog" ${dis} data-act="ext" data-v="${-Math.min(st,50)}">Retract</button></div></div><div class="row" style="gap:14px;flex-wrap:nowrap;align-items:center"><span class="lbl" style="font-size:30px">Step</span>${[1,10,50].map(n=>`<button class="btn sm ${S.jog===n?'sel':''}" data-act="jogstep" data-v="${n}">${n} mm</button>`).join('')}</div></div>`}
function network(){
 const up=t=>{const m=Math.floor(t/60);return m<60?m+' min':m<1440?Math.floor(m/60)+' h '+m%60+' min':Math.floor(m/1440)+' days'};
 const I=S.sinfo,yes=(v)=>v?'Yes':'No';
 const printer=`<div class="card grow"><h3 class="ch">Printer</h3><div class="kv"><span>Name</span><span>${esc(S.name)}</span></div><div class="kv"><span>Model</span><span>${esc(S.model)}</span></div><div class="kv"><span>Status</span><span style="color:var(--${S.conn==='ok'?'ok':'err'})">${S.conn==='ok'?'Connected':'Not connected'}</span></div><div class="kv"><span>Firmware</span><span>${esc(S.fw||'-')}</span></div><div class="kv"><span>Wi-Fi signal</span><span>${esc(S.wifi||'-')}</span></div></div>`;
 const server=`<div class="card grow"><h3 class="ch">Server</h3><div class="kv"><span>Version</span><span>${I?esc(I.version):'-'}</span></div><div class="kv"><span>Running for</span><span>${I?up(I.uptime):'-'}</span></div><div class="kv"><span>Address</span><span>${esc(I&&I.urls&&I.urls[0]?I.urls[0].replace(/^https?:\/\//,''):location.host)}</span></div><div class="kv"><span>Secure (https)</span><span>${I?yes(I.https):'-'}</span></div><div class="kv"><span>Signed-in screens</span><span>${I?I.devices:'-'}</span></div></div>`;
 return `<div class="scr">${sub('Printer & server')}<div class="row sv" style="gap:24px;align-items:stretch;flex:none">${printer}${server}</div><div class="foot">${logo(44)}<span>Paddy ${I?esc(I.version):''} &middot; Unofficial. Not affiliated with or endorsed by Bambu Lab.</span></div></div>`}

/* ---------- overlays ---------- */
const CONF={pause:{t:'Pause the print?',b:'The toolhead parks and the heaters stay on. You can resume any time.',ok:'Pause',a:'dopause'},
 cancel:{t:'Cancel this print?',b:'The print stops for good and cannot be resumed.',ok:'Cancel print',a:'docancel',d:1},
 cool:{t:'Turn the heaters off?',b:'The print will fail if the nozzle or bed cools down.',ok:'Turn off',a:'docool',d:1}};
function sheet(){
 const s=S.sheet;if(!s)return '';
 if(s==='photo'&&S.photo)return `<div class="ovl" data-act="close"><img class="bigphoto" src="/api/snapshots/get?name=${encodeURIComponent(S.photo)}" alt=""></div>`;
 if(s==='alerts'&&S.al)return alertSheet();
 if(s==='stop')return `<div class="ovl"><div class="sheet"><h3>Stop this print?</h3><p>${S.job} will stop at layer ${S.layer}. This cannot be undone. Hold Stop to confirm.</p><div class="row" style="gap:64px"><button class="btn pri" data-act="close">Keep printing</button><button class="btn dng hold" data-hold>Hold to stop<i></i></button></div></div></div>`;
 if(s==='confirm'){const c=S.confirm;return `<div class="ovl"><div class="sheet"><h3>${c.t}</h3><p>${c.b}</p><div class="row" style="gap:64px"><button class="btn" data-act="close">Not now</button><button class="btn ${c.d?'dng':'pri'}" data-act="okconf">${c.ok}</button></div></div></div>`}
 return ''}
function alertSheet(){
 const a=S.al,err=a.err?`<div class="alerr">${esc(a.err)}</div>`:'';
 const wrap=(h,body,btns)=>`<div class="ovl"><div class="sheet wide">${h}${body}${err}<div class="row" style="gap:18px;margin-top:20px;flex-wrap:nowrap">${btns}</div></div></div>`;
 const b=(label,v,cls='',k='',dis='')=>`<button class="btn ${cls}" data-act="al" data-v="${v}" data-k="${k}" ${dis}>${label}</button>`;
 const seg3=(cur,opts)=>`<div class="seg" style="gap:12px;flex-wrap:wrap">${opts.map(o=>`<button class="btn sm ${cur===o[0]?'sel':''}" data-act="al" data-v="type" data-k="${o[0]}">${o[1]}</button>`).join('')}</div>`;
 const f=a.form||{type:'ntfy'};
 const urlBox=f.type==='webhook'?`<input class="fld" data-f="target" placeholder="https://..." value="${esc(f.target||'')}" autocapitalize="off" autocorrect="off" spellcheck="false">`:'';
 switch(a.step){
  case 'ask':return wrap(`<h3>${ic('bell',44)} ${esc(S.job)} started</h3>`,`<p>Want alerts about this print? You will hear when it finishes or has a problem.</p>`,b('No thanks','no','')+b('Yes, alert me','pick','pri'));
  case 'pick':return wrap(`<h3>Who should get alerts?</h3>`,`<div class="row" style="gap:14px;flex-wrap:wrap;margin-top:6px">${S.people.map(p=>`<button class="btn" data-act="al" data-v="who" data-k="${p.id}">${esc(p.name)}</button>`).join('')}<button class="btn out" data-act="al" data-v="new">${ic('plus',34)}Someone new</button></div>`,b(a.intent==='print'?'No thanks':'Close',a.intent==='print'?'no':'cancel'));
  case 'pin':{const dots=Array.from({length:Math.max(4,(a.pin||'').length)},(_,i)=>`<i class="${i<(a.pin||'').length?'on':''}"></i>`).join('');
   const label={subscribe:'Alert me',test:'Send test',remove:'Remove',addway:'Continue'}[a.next]||'Continue';
   const keys=[1,2,3,4,5,6,7,8,9,0].map(n=>`<button class="btn" data-act="al" data-v="d" data-k="${n}">${n}</button>`).join('')+`<button class="btn" data-act="al" data-v="del">${ic('left',36)}</button>`;
   return wrap(`<h3>${esc(a.person.name)}, enter your PIN</h3>`,`<div class="pdots" style="margin:10px 0 14px">${dots}</div><div class="padh">${keys}</div>${a.next==='subscribe'?`<div class="row" style="margin-top:14px"><button class="btn sm ${a.always?'sel':''}" data-act="al" data-v="always">Every print</button><button class="btn sm ${a.mile?'sel':''}" data-act="al" data-v="mile" style="margin-left:12px">Also first layer and almost done</button></div>`:''}`,b('Back','back')+b(label,'go','pri','',(a.pin||'').length<4?'disabled':''))}
  case 'new':return wrap(`<h3>Someone new</h3>`,`<div class="col" style="gap:12px;margin-top:6px"><input class="fld" data-f="name" placeholder="Name" maxlength="24" value="${esc(f.name||'')}" autocomplete="off"><input class="fld" data-f="pin" placeholder="Choose a PIN (4 to 8 digits)" type="password" inputmode="numeric" maxlength="8" value="${esc(f.pin||'')}" autocomplete="off"><div class="lbl">How should we reach you?</div>${seg3(f.type||'ntfy',[['ntfy','ntfy app'],['webhook','Web address'],['none','Later']])}${urlBox}</div>`,b('Cancel','cancel')+b('Create','mk','pri'));
  case 'method':return wrap(`<h3>${esc(a.person.name)}, how should we reach you?</h3>`,`<div class="col" style="gap:12px;margin-top:6px">${seg3(f.type||'ntfy',[['ntfy','ntfy app'],['webhook','Web address']])}${urlBox}</div>`,b('Skip','done')+b('Add','addm','pri'));
  case 'made':{const m=a.made,t=m&&m.type==='ntfy'?alTopic(m.target):null;
   const body=t?`<p>Install the free <b>ntfy</b> app and subscribe to this topic:</p><div class="topic">${esc(t.topic)}</div><p class="dim" style="font-size:26px">${t.host!=='ntfy.sh'?'Server: '+esc(t.host)+'. ':''}Open ntfy, tap +, type the topic. Keep it private.</p>`:m?`<p>Alerts will be sent to your web address.</p>`:`<p>You will hear tones on screens. Add phone alerts any time in Settings, Alert people.</p>`;
   return wrap(`<h3>${ic('check',44)} ${esc(a.person.name)} is set up</h3>`,body,(m?b('Send a test','test2'):'')+b('Done','done','pri'))}
 }return ''}
function alertppl(){return `<div class="scr">${sub('Alert people')}<div class="list">${S.people.map(p=>`<div class="li" style="height:auto;min-height:92px;padding:12px 26px;gap:12px"><div class="grow" style="min-width:0"><b>${esc(p.name)}</b>${p.always?' <span class="pill" style="margin:0 0 0 8px;font-size:24px;padding:2px 12px">every print</span>':''}<div class="lbl">${p.methods.length?esc(p.methods.join(', ')):'No phone alerts yet'}</div></div><button class="btn sm" data-act="alp" data-v="test" data-k="${p.id}">Test</button><button class="btn sm" data-act="alp" data-v="addway" data-k="${p.id}">Add way</button><button class="btn sm dng" data-act="alp" data-v="remove" data-k="${p.id}">Remove</button></div>`).join('')||'<div class="lbl">Nobody yet. Add a person to get alerts about prints.</div>'}</div><button class="btn pri" style="flex:none" data-act="alp" data-v="new">${ic('plus',36)}Add a person</button></div>`}
function offline(){
 const nm=esc(S.name||'Printer');
 let h,p,art,tone='err',busyDots=true;
 if(!S.srv){h='Paddy is offline';p='Your server is not answering.';art=`<span class="big-ic">${ic('net',120)}</span>`}
 else if(S.problem==='code'){h='Wrong access code';p='Update it on the Paddy server.';busyDots=false;tone='warn';art=printerArt().replace('width="280" height="280"','width="250" height="250"')+`<span class="badge" style="background:var(--warn)">${ic('lock',48)}</span>`}
 else{h=nm+' is offline';p=S.lastSeen?'Last seen '+ago(new Date(S.lastSeen)):'Waiting for it to answer';art=printerArt().replace('width="280" height="280"','width="250" height="250"')+`<span class="badge">${ic('wifioff',48)}</span>`}
 return `<div class="ovl"><div class="offl ${tone}"><div class="offart">${busyDots?'<i class="pulse"></i><i class="pulse p2"></i>':''}<div class="artbox">${art}</div></div><h3>${h}</h3><p>${p}</p>${busyDots?'<div class="retry">Reconnecting<span class="dots"><i></i><i></i><i></i></span></div>':''}</div></div>`}

/* ---------- render ---------- */
const GLOW={printing:'var(--acc)',heating:'var(--acc)',paused:'var(--warn)',lowfil:'var(--warn)',runout:'var(--err)',done:'var(--ok)',idle:'var(--acc)'};
const camEl=document.createElement('img');camEl.className='live';camEl.alt='';
camEl.onerror=()=>{if(S.cam){S.cam=false;camEl.removeAttribute('src');render()}};
let last='',dragging=false,lastSk='';
function render(){
 if(dragging)return;
 {const ae=document.activeElement;if(S.sheet==='alerts'&&ae&&/^(INPUT|TEXTAREA)$/.test(ae.tagName))return}
 const T=eff(),st=$('#stage');
 const fn=(S.authed===false?loginScr:{home,camera,details,filaments,controls,settings,display,sounds,history,maint,move,notices,alertppl,activity,photos,network,devices}[S.screen])||home;
 const tint=T==='light'?'#f4f6f9':'#101114',live=S.tint&&S.authed!==false&&S.conn==='ok',glow=live?(GLOW[S.mode]||GLOW.idle):'var(--bg)';
 const html=S.authed===null?'':S.clean>Date.now()&&S.authed?cleanScr():S.saver&&S.authed?saverScr():fn()+(S.authed===false?'':sheet()+(S.conn==='offline'?offline():''));
 const key=T+glow+PT+S.anim+html;if(key===last)return;last=key;
 st.className=(T==='light'?'light':'')+(PT?' pt':'')+(S.anim?'':' calm');st.style.setProperty('--tint',tint);st.style.setProperty('--glow',glow);st.style.setProperty('--gmix',live?(S.mode==='idle'?(T==='light'?'9%':'12%'):(T==='light'?'16%':'24%')):'0%');
 st.innerHTML=html;
 const sk=[S.screen,S.mode,S.sheet,S.authed,S.conn,S.srv,S.problem,S.saver].join('|');
 if(sk!==lastSk){lastSk=sk;st.querySelector('.scr,.cam')?.classList.add('enter');st.querySelector('.sheet')?.classList.add('pop');st.querySelector('.offl')?.classList.add('enter')}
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
 if(PT!==lastPT){lastPT=PT;render()}
}
let lastPT=null;

/* ---------- actions ---------- */
function go(s){if(s==='clean'){S.clean=Date.now()+30000;render();return}S.stack.push(S.screen);S.screen=s;S.draftTouched=false;if(s==='controls')S.draft={n:S.nozzle[1],b:S.bed[1],f:S.fan,s:S.speed};if(s==='camera')S.overlays=true;if(s==='devices'){S.devs=null;loadDevs()}if(s==='network'){S.sinfo=null;loadInfo()}if(s==='history'||s==='maint'){S.hist=null;loadHist()}if(s==='activity'){S.audit=null;loadAudit()}if(s==='photos'){S.snaps=null;loadSnaps()}if(s==='alertppl')loadPeople().then(render)}
const CTRL=new Set(['ask','stopask','resume','light','apply','jog','homeall','ext','mdone','rmdev','approve','deny','okconf','setrole','viewok']);
function act(a,v,k){
 if(S.role==='view'&&CTRL.has(a)){toast('This screen is view only. Sign in with the full PIN to control the printer.',true);return}
 switch(a){
  case 'go':go(v);break;
  case 'back':S.screen=S.stack.pop()||'home';S.sheet=null;break;
  case 'light':cmd({action:'light',on:!S.light});return;
  case 'ask':S.confirm={...CONF[v]};S.sheet='confirm';break;
  case 'okconf':{const c=S.confirm;S.sheet=null;
    if(c.a==='dopause')cmd({action:'pause'});
    if(c.a==='docancel')cmd({action:'stop'});
    if(c.a==='dojog'){cmd({action:'move',kind:c.jk,value:c.jv});break}
    if(c.a==='dohome'){cmd({action:'home'});break}
    if(c.a==='dologout'){fetch('/api/logout',{method:'POST',headers:H}).then(()=>{S.authed=false;S.screen='home';S.stack=[];if(es)es.close();render()});break}
    if(c.a==='dormdev'){fetch('/api/devices?id='+c.id,{method:'DELETE',headers:H}).then(loadDevs);break}
    if(c.a==='docool'){cmd({action:'heat',kind:'nozzle',value:0});cmd({action:'heat',kind:'bed',value:0});if(S.draft){S.draft.n=0;S.draft.b=0}}
    break}
  case 'close':S.sheet=null;break;
  case 'stopask':S.sheet='stop';break;
  case 'resume':cmd({action:'resume'});return;
  case 'dismiss':S.dismissed=true;S.mode='printing';break;
  case 'done':S.mode='idle';S.screen='home';break;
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
  case 'anim':S.anim=!S.anim;keep('anim',S.anim?'1':'0');break;
  case 'tint':S.tint=!S.tint;keep('tint',S.tint?'1':'0');break;
  case 'ovt':S.overlays=!S.overlays;break;
  case 'jogstep':S.jog=+v;break;
  case 'jog':if(k==='Z'&&+v<0){S.confirm={t:'Move toward the bed?',b:'Make sure the plate is clear. The nozzle can hit the plate.',ok:'Move',a:'dojog',d:1,jk:k,jv:+v};S.sheet='confirm';break}cmd({action:'move',kind:k,value:+v});return;
  case 'homeall':S.confirm={t:'Home all axes?',b:'The toolhead and bed move to their start positions. Clear the plate first.',ok:'Home',a:'dohome',d:1};S.sheet='confirm';break;
  case 'ext':cmd({action:'extrude',value:+v});return;
  case 'mdone':fetch('/api/maintenance/done',{method:'POST',headers:H,body:JSON.stringify({id:v})}).then(loadHist);return;
  case 'idle':S.idleMin=+v;keep('idle',v);break;
  case 'units':S.units=v;keep('units',v);break;
  case 'clock':S.clock24=v==='24';keep('clock24',S.clock24?'1':'0');break;
  case 'quiet':S.quiet.on=!S.quiet.on;keep('quiet',JSON.stringify(S.quiet));break;
  case 'qh':S.quiet[k]=((S.quiet[k]+ +v)%24+24)%24;keep('quiet',JSON.stringify(S.quiet));break;
  case 'al':alAct(v,k);return;
  case 'photo':S.sheet='photo';S.photo=v;break;
  case 'alp':{const who=S.people.find(p=>p.id===k);S.sheet='alerts';
   if(v==='new')S.al={step:'new',intent:'manage',form:{name:'',pin:'',type:'ntfy',target:''}};
   else S.al={step:'pin',intent:'manage',person:who,pin:'',next:v};break}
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
let swallow=false;
document.addEventListener('pointerdown',()=>{S.lastTouch=Date.now();if(S.saver){S.saver=false;swallow=true;setTimeout(()=>swallow=false,500);render()}},true);
setInterval(()=>{if(S.authed&&!S.saver&&S.idleMin>0&&S.screen!=='camera'&&!S.sheet&&Date.now()-S.lastTouch>S.idleMin*60000){S.saver=true;render()}else if(S.saver)render()},10000);
document.addEventListener('pointerdown',()=>audio(),{once:true});
document.addEventListener('click',e=>{if(swallow){swallow=false;return}if(S.clean>Date.now())return;const a=e.target.closest('[data-act]');if(a&&!a.hasAttribute('data-hold')){play('tap');act(a.dataset.act,a.dataset.v,a.dataset.k)}});
document.addEventListener('input',e=>{if(e.target.dataset&&e.target.dataset.f&&S.al){S.al.form=S.al.form||{};S.al.form[e.target.dataset.f]=e.target.value;return}if('fan' in e.target.dataset){S.draftTouched=true;S.draft.f=+e.target.value;const l=document.querySelector('[data-fl]');if(l)l.textContent=e.target.value+'%'}});
document.addEventListener('pointerdown',e=>{if(e.target.matches('input[type=range]'))dragging=true});
document.addEventListener('pointerup',()=>{if(dragging){dragging=false;render()}});
let hold=null;
document.addEventListener('pointerdown',e=>{const h=e.target.closest('[data-hold]');if(!h)return;h.classList.add('on');hold=setTimeout(()=>{S.sheet=null;if(S.role==='view'){toast('This screen is view only.',true);render();return}play('warn');cmd({action:'stop'});render()},900)});
['pointerup','pointerleave','pointercancel'].forEach(ev=>document.addEventListener(ev,()=>{if(hold){clearTimeout(hold);hold=null;document.querySelectorAll('.hold.on').forEach(x=>x.classList.remove('on'))}}));
addEventListener('resize',fit);addEventListener('orientationchange',fit);dark.addEventListener&&dark.addEventListener('change',render);
fit();render();
let es=null;
setInterval(()=>{if(S.conn==='offline'||S.mode==='printing')render()},30000);
function start(){
 if(es)es.close();
 es=new EventSource('/api/events');
 es.onmessage=e=>sync(JSON.parse(e.data));
 es.onerror=async()=>{try{const r=await (await fetch('/api/session')).json();S.srv=true;if(!r.authed){S.authed=false;es.close()}}catch(e){S.srv=false;S.conn='offline'}render()};
}
(async()=>{try{const r=await (await fetch('/api/session')).json();S.open=r.open;S.authed=r.authed;S.role=r.role||'control'}catch(e){S.authed=true}render();if(S.authed){start();loadHist()}})();
if('serviceWorker' in navigator)addEventListener('load',()=>navigator.serviceWorker.register('/sw.js').catch(()=>{}));
// Keep the screen on while Paddy is showing, like a dedicated printer display.
let wl=null;
async function wake(){try{if('wakeLock' in navigator&&document.visibilityState==='visible')wl=await navigator.wakeLock.request('screen')}catch(e){}}
document.addEventListener('visibilitychange',wake);document.addEventListener('pointerdown',wake,{once:true});wake();
