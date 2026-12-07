/* Guided help: animated, step by step lessons for people who have never used a 3D printer.
   The words and the pictures come from LESSONS (lessons.js, made from help/lessons.json).
   app.js calls helpScreens(), helpAct(), helpWelcome(), helpBtn() and helpFab(). */
const HP={id:null,i:0,r:0,tour:false,welc:null};
const HCOL={white:'#fff',body:'#4b5160',body2:'#3a3f4a',glass:'#1b1e24',rail:'#6b7280',steel:'#aab2bf',pla:'#ff8a1f',skin:'#f0c8a0'};
const hcol=c=>HCOL[c]||`var(--${c})`;
const hget=k=>{try{return localStorage.getItem('paddy.'+k)}catch(e){return null}};
const hput=(k,v)=>{try{localStorage.setItem('paddy.'+k,v)}catch(e){}};
const hLesson=id=>LESSONS.lessons.find(l=>l.id===id);

/* One illustration. Each shape may carry an animation: the numbers go into CSS variables and the
   keyframes below do the rest, so a redraw of the page restarts it (that is how Show me again works). */
function hScene(name,r){
 const els=LESSONS.scenes[name]||[];
 const body=els.map(e=>{
  const a=e.a;let st=e.o!=null&&!a?`opacity:${e.o/100};`:e.o!=null?`opacity:${e.o/100};`:'';
  if(a){
   st+=`--ms:${a.ms}ms;--d:${a.d}ms;--n:${a.loop?'infinite':1};--dir:${a.loop?'alternate':'normal'};`;
   if(a.t==='move')st+=`--dx:${a.dx}px;--dy:${a.dy}px;`;
   if(a.t==='fade')st+=`--f:${a.from/100};--t:${a.to/100};`;
   if(a.t==='scale'||a.t==='growx')st+=`--s:${a.to/100};`;
  }
  const cls=a?` class="h-${a.t}"`:'';
  const f=hcol(e.c),sa=st?` style="${st}"`:'';
  if(e.k==='r')return `<rect${cls}${sa} x="${e.x}" y="${e.y}" width="${e.w}" height="${e.h}" rx="${e.rx||0}" fill="${f}"/>`;
  if(e.k==='c')return `<circle${cls}${sa} cx="${e.x}" cy="${e.y}" r="${e.r}" fill="${f}"/>`;
  return `<text${cls}${sa} x="${e.x}" y="${e.y+e.fs*.82}" font-size="${e.fs}" font-weight="700" text-anchor="middle" fill="${f}">${esc(e.s)}</text>`;
 }).join('');
 return `<svg class="art" viewBox="0 0 320 200" data-r="${r}" role="img" aria-label="${esc(name)}">${body}</svg>`;
}

const helpBtn=()=>`<button class="ibtn helpb" data-act="help" aria-label="Help"><span>?</span></button>`;
const helpFab=()=>`<button class="ibtn helpb helpfab" data-act="help" aria-label="Help"><span>?</span></button>`;

/* Which lesson the ? opens: the sheet if one is up, then offline or can't connect, sign-in, then the screen (or the printer state on the front page). */
function hFor(){
 const C=LESSONS.context,keys=[];
 if(S.sheet)keys.push('sheet:'+S.sheet);
 if(S.authed===false)keys.push(S.join?'pair':'pin');
 else if(S.conn==='offline'&&S.hasState)keys.push(S.problem==='code'?'cantconnect':'offline');
 else if(!S.srv||navigator.onLine===false)keys.push('cantconnect');
 keys.push(S.screen==='home'?S.mode:S.screen);
 const v=C[keys.find(k=>C[k])]||C.default,p=v.split(':');
 return {id:p[0],card:+p[1]||0};
}
function hOpen(id,card,tour){HP.id=id;HP.i=card||0;HP.r++;HP.tour=!!tour;HP.sheet=S.sheet||null;S.stack.push(S.screen);S.screen='lesson';S.sheet=null}
function hBack(){S.screen=S.stack.pop()||'home';if(HP.sheet){S.sheet=HP.sheet;HP.sheet=null}}
function hDone(){ /* the last card of the first tour was reached */
 if(HP.tour){hput('help','done');HP.welc=false}
}

function helpAct(a,v){
 const l=HP.id&&hLesson(HP.id);
 switch(a){
  case 'help':{const f=hFor();hOpen(f.id,f.card,false);break}
  case 'lesson':hOpen(v,0,false);break;
  case 'hnext':if(l&&HP.i<l.cards.length-1){HP.i++;HP.r++}else{hDone();hBack()}break;
  case 'hprev':if(HP.i>0){HP.i--;HP.r++}break;
  case 'hagain':HP.r++;break;
  case 'hclose':{if(l&&HP.i===l.cards.length-1)hDone();hBack();break}
  case 'wgo':HP.welc=false;hOpen('meet',0,true);break;
  case 'wskip':HP.welc=false;hput('helpskips',String((+hget('helpskips')||0)+1));break;
 }
}

/* The first-run offer. It stays away once the tour is finished, or after it was skipped three times. */
function helpWelcome(){
 if(HP.welc===null)HP.welc=hget('help')!=='done'&&(+hget('helpskips')||0)<3;
 if(!HP.welc||S.screen!=='home'||S.sheet||S.authed!==true||S.saver||S.conn!=='ok')return '';
 return `<div class="ovl nm"><div class="sheet wide welc"><img class="wq" src="icons/mascot.png" height="130" alt="" draggable="false"><h3>Welcome</h3><p>Here is how this works. A short tour shows what the printer does and what each button is for. It takes about two minutes.</p><div class="row" style="gap:18px;margin-top:22px;flex-wrap:nowrap"><button class="btn f1" data-act="wskip">Not now</button><button class="btn pri f2" data-act="wgo">Show me</button></div></div></div>`;
}

function helpList(){
 return `<div class="scr">${sub('Help')}<div class="list hlist">${[['',LESSONS.lessons.filter(l=>l.group!=='screen')],['What each screen means',LESSONS.lessons.filter(l=>l.group==='screen')]].map(g=>(g[0]?`<div class="hhead">${g[0]}</div>`:'')+g[1].map(l=>`<button class="li" data-act="lesson" data-v="${l.id}"><span class="lq">?</span><span class="grow"><b>${esc(l.title)}</b><small>${esc(l.blurb)} · ${l.cards.length} cards</small></span>${ic('right',34)}</button>`).join('')).join('')}</div></div>`;
}

function lessonScr(){
 const l=hLesson(HP.id)||LESSONS.lessons[0],c=l.cards[Math.min(HP.i,l.cards.length-1)],n=l.cards.length,last=HP.i>=n-1;
 const dots=l.cards.map((_,i)=>`<i class="${i===HP.i?'on':i<HP.i?'was':''}"></i>`).join('');
 return `<div class="scr lsn"><div class="top"><div class="ttl">${esc(l.title)}</div><span class="sp"></span><span class="hcount">${HP.i+1} of ${n}</span><button class="ibtn" data-act="hclose" aria-label="Close">${ic('x',44)}</button></div>
 <div class="hmid"><div class="hart">${hScene(c.scene,HP.r)}</div><div class="htxt"><h2>${esc(c.title)}</h2><p>${esc(c.text)}</p><div class="hdots">${dots}</div></div></div>
 <div class="acts"><button class="btn f1" data-act="hprev" ${HP.i?'':'disabled'}>${ic('left',34)}Back</button><button class="btn out f1" data-act="hagain">${ic('refresh',34)}Show me again</button><button class="btn pri f1" data-act="hnext">${last?'Done':'Next'}${last?ic('check',34):ic('right',34)}</button></div></div>`;
}

const helpScreens={help:helpList,lesson:lessonScr};

/* swipe: more than 55 px sideways cancels a tap, a swipe needs 120 px and twice as far sideways as up or down */
(()=>{
 let x0=0,y0=0,on=false,moved=0,fromBtn=false;
 const sc=()=>{const s=document.getElementById('stage');return s&&s.offsetWidth?s.getBoundingClientRect().width/s.offsetWidth:1};
 document.addEventListener('pointerdown',e=>{on=S.screen==='lesson';x0=e.clientX;y0=e.clientY;moved=0;fromBtn=!!(e.target.closest&&e.target.closest('button'))},true);
 document.addEventListener('pointermove',e=>{if(on)moved=Math.max(moved,Math.hypot(e.clientX-x0,e.clientY-y0)/sc())},true);
 document.addEventListener('pointerup',e=>{
  if(!on)return;on=false;
  const dx=(e.clientX-x0)/sc(),dy=(e.clientY-y0)/sc();
  if(!fromBtn&&Math.abs(dx)>=120&&Math.abs(dx)>=2*Math.abs(dy)){S.swiped=Date.now();act(dx<0?'hnext':'hprev');render()}
 },true);
 document.addEventListener('click',e=>{if(S.screen==='lesson'&&(moved>55||Date.now()-(S.swiped||0)<400)){e.stopPropagation();e.preventDefault()}},true);
})();

(()=>{const s=document.createElement('style');s.textContent=`
.helpb{font-size:52px;font-weight:800;color:var(--acc)}
.helpb span{line-height:1}
.helpfab{position:absolute;right:44px;top:24px;z-index:5}
.lq{width:44px;height:44px;border-radius:50%;background:var(--acc);color:#fff;display:grid;place-items:center;font-size:30px;font-weight:800;flex:none}
.hlist{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px;align-content:start;padding-bottom:20px}
.pt .hlist{grid-template-columns:1fr}
.hhead{grid-column:1/-1;font-size:30px;font-weight:700;color:var(--dim);margin:14px 0 0}
.hlist .li{height:auto;min-height:96px;padding:12px 22px;gap:18px;text-align:left}
.hlist .li .grow{min-width:0}
.hlist .li b,.hlist .li small{display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.li small{display:block;color:var(--dim);font-size:24px;font-weight:500;margin-top:4px}
.li b{font-size:34px}
.welc{text-align:center;align-items:center}
.welc .wq{width:auto;height:130px;margin:0 auto 12px;animation:icbeat 1.6s ease-in-out infinite}
.welc h3{justify-content:center}
.lsn .hcount{font-size:32px;font-weight:600;color:var(--dim);margin-right:12px}
.hmid{flex:1;min-height:0;display:flex;gap:36px;align-items:stretch}
.hart{flex:1.25;min-width:0;background:var(--card);border-radius:32px;display:grid;place-items:center;overflow:hidden;padding:16px}
.hart .art{width:100%;height:100%;display:block}
.htxt{flex:1;min-width:0;display:flex;flex-direction:column;justify-content:center;gap:18px}
.htxt h2{font-size:54px;line-height:1.1;letter-spacing:-.5px}
.htxt p{font-size:38px;line-height:1.3;color:var(--text)}
.hdots{display:flex;gap:12px;margin-top:10px}
.hdots i{width:16px;height:16px;border-radius:50%;background:var(--line)}
.hdots i.was{background:var(--dim)}.hdots i.on{background:var(--acc);width:40px;border-radius:9px}
.pt .hmid{flex-direction:column;gap:22px}
.lsn .hcount{white-space:nowrap}
.pt .lsn .ttl{font-size:36px;min-width:0;line-height:1.1}
.pt .hart{flex:1.7}
.pt .lsn .acts .btn{font-size:28px;padding:0 8px;gap:8px}
.pt .lsn .acts .btn.out{flex:1.6}
.pt .lsn .acts .btn.out svg{display:none}
.pt .htxt{flex:1;justify-content:flex-start}
.pt .htxt h2{font-size:48px}.pt .htxt p{font-size:36px}
.lsn .acts .btn{padding:0 16px;font-size:32px}
@keyframes h-move{from{transform:translate(0,0)}to{transform:translate(var(--dx),var(--dy))}}
@keyframes h-fade{from{opacity:var(--f)}to{opacity:var(--t)}}
@keyframes h-scale{from{transform:scale(1)}to{transform:scale(var(--s))}}
@keyframes h-growx{from{transform:scaleX(1)}to{transform:scaleX(var(--s))}}
.art .h-move,.art .h-fade,.art .h-scale,.art .h-growx{animation-duration:var(--ms);animation-delay:var(--d);animation-iteration-count:var(--n);animation-direction:var(--dir);animation-timing-function:ease-in-out;animation-fill-mode:both;transform-box:fill-box}
.art .h-move{animation-name:h-move}.art .h-fade{animation-name:h-fade}
.art .h-scale{animation-name:h-scale;transform-origin:center}
.art .h-growx{animation-name:h-growx;transform-origin:left center}
#stage.calm .art *{animation:none!important}
@media (prefers-reduced-motion:reduce){.art *{animation:none!important}}
`;document.head.appendChild(s)})();
