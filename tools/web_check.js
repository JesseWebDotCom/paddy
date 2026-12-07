// Checks for web/app.js that need no browser: text and colors that come from the printer (filament names and colors) must not reach
// the page unescaped. The Content-Security-Policy blocks script, so the damage would be injected markup or a style value.
//   node tools/web_check.js
const fs=require('fs');
const src=fs.readFileSync(__dirname+'/../web/app.js','utf8');
let bad=0;const fail=m=>{bad++;console.log('web/app.js: '+m)};

// 1. safeColor keeps only #rrggbb
const m=src.match(/\/\/ safeColor begin([\s\S]*?)\/\/ safeColor end/);
if(!m){fail('safeColor block not found')}else{
  const safeColor=new Function(m[1]+';return safeColor')();
  for(const [c,want] of [['#ff0000','#ff0000'],['#AABBCC','#AABBCC'],['red;background:url(//x)','#555'],['#12345','#555'],['"><img src=x>','#555'],[undefined,'#555'],['','#555'],[null,'#555'],['#ff0000;x','#555']])
    if(safeColor(c)!==want)fail(`safeColor(${JSON.stringify(c)}) gave ${safeColor(c)}, wanted ${want}`);
}
// 2. every place that takes a tray color from the server goes through safeColor
src.split('\n').forEach((l,i)=>{
  if(/\bc:\s*(t|EXT)\.color\b/.test(l)&&!/safeColor\(/.test(l))fail(`line ${i+1}: a tray color is used without safeColor`);
  // 3. a filament name (a.t, t.t) is printed only through esc()
  if(/\$\{\s*(?:[^}]*\?[^}]*:)?\s*[at]\.t\s*\}/.test(l))fail(`line ${i+1}: a filament name is printed without esc()`);
  if(/map\(\s*\w+\s*=>\s*\w+\.t\s*\)\s*\.join/.test(l))fail(`line ${i+1}: filament names are joined into the page without esc()`);
});
// 4. the page's CSP has no inline script, so an onerror="..." attribute never runs: pictures that fail would stay broken
src.split('\n').forEach((l,i)=>{if(/<[a-z][^>]*\son[a-z]+\s*=\s*["']/i.test(l))fail(`line ${i+1}: an inline on...= handler (the Content-Security-Policy blocks it); use the delegated error listener`)});
if(!/document\.addEventListener\('error'[\s\S]*?\},true\)/.test(src))fail('no delegated error listener (capture) for pictures that fail to load');
// 5. the service worker keeps only good answers: a 401, 404 or 500 saved in the cache would be shown back when the server is down
const sw=fs.readFileSync(__dirname+'/../web/sw.js','utf8');
if(!/if\s*\(\s*r\.ok\s*\)/.test(sw))fail('web/sw.js caches answers without checking r.ok');
// 6. accessibility basics: zoom is not locked, keyboard focus is visible, icon-only buttons get a spoken name
const html=fs.readFileSync(__dirname+'/../web/index.html','utf8'),css=fs.readFileSync(__dirname+'/../web/app.css','utf8');
if(/user-scalable\s*=\s*no|maximum-scale\s*=\s*1\b/.test(html))fail('web/index.html locks the zoom (maximum-scale=1 or user-scalable=no)');
if(!/:focus-visible/.test(css))fail('web/app.css has no :focus-visible style');
const am=src.match(/\/\/ a11y begin([\s\S]*?)\/\/ a11y end/);
if(!am)fail('a11y block not found');
else{
  const mk=(act,v,txt,cls)=>({tagName:'BUTTON',dataset:{act,v},textContent:txt||'',classList:{contains:c=>c===(cls||'')},attrs:{},getAttribute(k){return this.attrs[k]},setAttribute(k,x){this.attrs[k]=x},hasAttribute(k){return k in this.attrs},closest(){return {textContent:'Quiet hours'}}});
  const S={speed:2};
  const a11yName=new Function('S',am[1]+';return a11yName')(S);
  for(const [b,want] of [[mk('back'),'Back'],[mk('pg','-1'),'Previous page'],[mk('pg','1'),'Next page'],[mk('cfg','-5'),'Decrease'],[mk('cfg','5'),'Increase'],[mk('homeall'),'Home all axes'],[mk('spd','1'),'Slower'],[mk('spd','4'),'Faster'],[mk('quiet','', '', 'tg'),'Quiet hours']])
    if(a11yName(b)!==want)fail(`a11yName(${b.dataset.act}) gave ${JSON.stringify(a11yName(b))}, wanted ${want}`);
}
// 7. timers that poll the server stop while the page is hidden
src.split('\n').forEach((l,i)=>{
  const timers=(l.match(/setInterval\(/g)||[]).length,guards=(l.match(/document\.hidden/g)||[]).length;
  if(/load(Pend|Queue|Hist)\b/.test(l)&&/setInterval/.test(l)&&guards<timers)fail(`line ${i+1}: a polling timer does not check document.hidden`)});
// 8. the phone page (send.js) shows a sentence, never a raw server page or a bare status line
const send=fs.readFileSync(__dirname+'/../web/send.js','utf8');
const pm=send.match(/\/\/ plain begin([\s\S]*?)\/\/ plain end/);
if(!pm)fail('send.js: plain() block not found');
else{
  const plain=new Function(pm[1]+';return plain')();
  for(const [t,st,want] of [['Too many wrong PINs. Wait 30s and try again.',429,'Too many wrong PINs. Wait 30s and try again.'],
    ['<html><body>Bad Gateway</body></html>',502,/could not be reached/],['404 page not found\n',404,/did not work/],['',500,/did not work/],
    ['x'.repeat(500),400,/did not work/],['http: request body too large',413,/too big/],['That file is too big.',413,/too big/],['',401,/Sign in/]])
    {const got=plain(t,st);if(want instanceof RegExp?!want.test(got):got!==want)fail(`plain(${JSON.stringify(t.slice(0,30))}, ${st}) gave ${JSON.stringify(got)}`)}
}
if(/say\('upmsg',t\.trim\(\),'bad'\)/.test(send))fail('send.js shows the raw upload answer');

// 7. heating on the home view: progress while a heater is below its target, "ready" once for 5 s and one success tone
{
  const hm=src.match(/const HEAT_NEAR[\s\S]*?\nfunction coolText/);
  if(!hm)fail('heat block not found');
  else{
    const body=hm[0].replace(/\nfunction coolText$/,'');
    const tones=[];let now=1000;
    const S={mode:'idle',bed:[30,60],nozzle:[26,0],heatSeen:{},heatFrom:{},ready:null,units:'C'};
    const f=new Function('S','play','ic','esc','deg','Date','setTimeout','render',body+';return {heatTick,heatLine,heatParts}');
    const D={now:()=>now};
    const h=f(S,n=>tones.push(n),()=>'',x=>x,v=>v+'°',D,()=>{},()=>{});
    h.heatTick();
    if(!/Heating the bed 30° of 60°/.test(h.heatLine()))fail('no heating line for a plate below its target');
    S.bed=[45,60];h.heatTick();if(!/style="width:50%"/.test(h.heatLine()))fail('the heating bar is not half way at 45 of 60 from 30');
    S.nozzle=[100,215];S.heatFrom.nozzle=100;h.heatTick();if(!/the bed[\s\S]*the nozzle/.test(h.heatLine()))fail('bed and nozzle are not both shown while both heat');
    S.nozzle=[26,0];delete S.heatFrom.nozzle;S.heatSeen={bed:true};
    S.bed=[59,60];h.heatTick();
    if(tones.length!==1||tones[0]!=='success')fail('reaching the target did not play the success tone once');
    if(!/Bed ready/.test(h.heatLine()))fail('no "Bed ready" at the target');
    h.heatTick();if(tones.length!==1)fail('the success tone played twice');
    now+=6000;if(/ready/.test(h.heatLine()))fail('"ready" stays longer than 5 s');
    S.bed=[60,0];h.heatTick();if(h.heatLine()!==''||tones.length!==1)fail('a heater let go played a tone or showed a line');
    S.mode='printing';S.bed=[30,60];h.heatTick();if(h.heatLine()!=='')fail('heating line shown during a print');
  }
}

// 8. hot chip: from 45 up with nothing heating, kept until under 40, then "cool" for 8 s
{
  const hm=src.match(/const HEAT_NEAR[\s\S]*?\nfunction coolText/);
  const f=new Function('S','play','ic','esc','deg','Date','setTimeout','render',hm[0].replace(/\nfunction coolText$/,'')+';return {hotTick,hotLine}');
  let now=1000;const S={mode:'idle',bed:[50,0],nozzle:[26,0],hot:{},coolAt:0,units:'C'};
  const h=f(S,()=>{},()=>'',x=>x,v=>v+'°',{now:()=>now},()=>{},()=>{});
  h.hotTick();if(!/Bed hot, 50°/.test(h.hotLine()))fail('no "Bed hot, 50°" at 50');
  S.bed=[42,0];h.hotTick();if(!/Bed hot, 42°/.test(h.hotLine()))fail('the hot chip dropped at 42, before 40');
  S.bed=[39,0];h.hotTick();if(!/Bed cool/.test(h.hotLine()))fail('no "Bed cool" under 40');
  now+=9000;if(h.hotLine()!=='')fail('"cool" stays longer than 8 s');
  S.bed=[44,0];h.hotTick();if(h.hotLine()!=='')fail('hot chip shown at 44 without having been hot');
  S.nozzle=[120,0];S.bed=[30,0];h.hotTick();if(!/Nozzle hot, 120°/.test(h.hotLine()))fail('no nozzle chip');
  S.mode='printing';h.hotTick();if(h.hotLine()!=='')fail('hot chip shown during a print');
  S.mode='idle';S.nozzle=[100,215];h.hotTick();if(h.hotLine()!=='')fail('hot chip shown while heating');
}

// 9. Print watch alert tone: a new alert plays warn (or failed for a failing one) once; an old one already there at load is silent
{
  const T=require(__dirname+'/../web/tones.js');
  const mk=w=>({online:true,phase:'printing',trays:[],bed:{now:60},watch:w});
  const t=T.makeToner();
  t(mk({on:true,alertAt:0}));
  if(t(mk({on:true,status:'warning',alert:'warning',alertAt:100}))!=='warn')fail('a new warning alert did not play warn');
  if(t(mk({on:true,status:'warning',alert:'warning',alertAt:100}))!==null)fail('the same alert played twice');
  if(t(mk({on:true,status:'failing',alert:'failing',alertAt:200}))!=='failed')fail('a failing alert did not play failed');
  const t2=T.makeToner();t2(mk(undefined));
  if(t2(mk({on:true,status:'failing',alert:'failing',alertAt:50}))!==null)fail('an alert from before this screen loaded played a tone');
}
// 9. the temperature sheet: tap the Nozzle or Bed tile, steps of 5 clamped to 0..110 and 0..300, the presets, and Set sends the heat command
{
  const m=src.match(/function heatSheet\(\)\{[\s\S]*?\nfunction sheet\(\)/);
  const am=src.match(/case 'heat':[\s\S]*?cmd\(\{action:'heat',kind:h\.k,value:h\.v\}\);S\.sheet=null;break\}/);
  if(!m||!am)fail('temperature sheet code not found');
  else{
    const sent=[];const S={hs:null,sheet:null,bed:[30,0],nozzle:[26,0],units:'C',mode:'idle'};
    const body=m[0].replace(/\nfunction sheet\(\)$/,'');
    const f=new Function('S','ic','deg','cmd','busy','toast','v','k',body+';return function(a,v){switch(a){'+am[0]+'}};');
    const run=f(S,()=>'',x=>x+'°',o=>sent.push(o),()=>false,()=>{});
    const heatSheet=new Function('S','ic','deg',body+';return heatSheet')(S,()=>'',x=>x+'°');
    run('heat','bed');
    if(S.sheet!=='heat'||S.hs.k!=='bed'||S.hs.v!==0)fail('tapping the bed did not open its sheet at the current target');
    if(!/Bed temperature/.test(heatSheet())||!/PLA 60/.test(heatSheet())||!/ABS 100/.test(heatSheet()))fail('the bed sheet lacks its title or presets');
    run('hpre',80);if(S.hs.v!==80)fail('a preset did not set the value');
    for(let i=0;i<10;i++)run('hstep',5);if(S.hs.v!==110)fail('the bed did not stop at 110');
    run('hstep',-5);run('hset');
    if(sent.length!==1||sent[0].kind!=='bed'||sent[0].value!==105||S.sheet!==null)fail('Set did not send the bed temperature and close');
    run('heat','nozzle');for(let i=0;i<70;i++)run('hstep',5);if(S.hs.v!==300)fail('the nozzle did not stop at 300');
    if(!/Nozzle temperature/.test(heatSheet())||!/PETG 240/.test(heatSheet()))fail('the nozzle sheet lacks its title or presets');
  }
}
console.log(`web checks: ${bad} problem(s)`);
process.exit(bad?1:0);
