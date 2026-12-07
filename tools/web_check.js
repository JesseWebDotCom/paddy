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

// 7. heating up, ready, hot and cool: the Tab5's rules (web/heat.js = paddy_heat_feed), the same sequences as test_heat, and the lines app.js draws from them
{
  const {HEAT,heatNew,heatFeed}=require(__dirname+'/../web/heat.js');
  const feed=(h,b,bt,n,nt,t,m='idle')=>heatFeed(h,m,b,bt,n,nt,t);
  let h=heatNew();
  if(feed(h,25,0,25,0,0)||h.st[0]!==HEAT.NONE)fail('heat: nothing set must show nothing');
  feed(h,50,60,25,0,1000);if(h.st[0]!==HEAT.WARMING||h.st[1]!==HEAT.NONE)fail('heat: a bed target above the reading must start heating');
  feed(h,58,60,25,0,2000);feed(h,59,60,25,0,2200);feed(h,60,60,25,0,2600);
  if(h.st[0]!==HEAT.WARMING)fail('heat: the first reading at the target must not be enough');
  if(!feed(h,60,60,25,0,3000)||h.st[0]!==HEAT.READY)fail('heat: the second reading at the target must be ready, with the tone');
  if(feed(h,60,60,25,0,6000)||h.st[0]!==HEAT.READY)fail('heat: no second tone while ready');
  feed(h,60,60,25,0,8000);if(h.st[0]!==HEAT.HOT)fail('heat: after 5 s ready becomes just hot');
  feed(h,58,60,25,0,9000);if(h.st[0]!==HEAT.HOT)fail('heat: a wobble of two degrees must stay quiet');
  feed(h,55,60,25,0,10000);if(h.st[0]!==HEAT.WARMING)fail('heat: a dip of more than 3 must show heating again');
  feed(h,60,60,25,0,11000);const again=feed(h,60,60,25,0,12000);if(again||h.st[0]===HEAT.READY)fail('heat: the same target must not announce itself twice');
  feed(h,60,90,25,0,13000);if(h.st[0]!==HEAT.WARMING)fail('heat: a changed target must re-arm');
  feed(h,90,90,25,0,14000);if(!feed(h,91,90,25,0,15000))fail('heat: a re-armed target must tone again');
  // Jesse's sequence: 96, 98, 99, 100, 100, 101 with the target 100 fires at the second 100
  h=heatNew();const fired=[96,98,99,100,100,101].map((v,i)=>feed(h,v,100,25,0,i*1000));
  if(JSON.stringify(fired)!=='[false,false,false,false,true,false]')fail('heat: 96,98,99,100,100,101 must fire at the second 100, got '+JSON.stringify(fired));
  // both heaters: one tone, when the last one is there
  h=heatNew();feed(h,40,60,150,220,0);feed(h,60,60,190,220,1000);feed(h,60,60,190,220,1200);
  if(h.st[0]!==HEAT.READY||h.st[1]!==HEAT.WARMING)fail('heat: the bed is ready while the nozzle still warms');
  feed(h,60,60,220,220,2000);if(!feed(h,60,60,220,220,2200))fail('heat: the one tone comes with the last heater');
  // already hot when seen: no ready, no tone; a print or a switch-off clears it
  h=heatNew();if(feed(h,60,60,25,0,0)||h.st[0]!==HEAT.HOT)fail('heat: already hot must be hot, quiet');
  h=heatNew();feed(h,30,60,25,0,0);feed(h,31,0,25,0,1000);if(h.st[0]!==HEAT.NONE)fail('heat: switched off while heating must clear');
  feed(h,30,60,25,0,2000);if(feed(h,61,60,25,0,3000,'printing')||h.st[0]!==HEAT.NONE)fail('heat: nothing during a print');
  // hot from 45, kept until under 40, then cool for 5 s
  h=heatNew();feed(h,50,0,25,0,0);if(h.st[0]!==HEAT.HOT)fail('hot: 50 must be hot');
  feed(h,42,0,25,0,1000);if(h.st[0]!==HEAT.HOT)fail('hot: must stay hot at 42');
  feed(h,39,0,25,0,2000);if(h.st[0]!==HEAT.COOLED)fail('hot: under 40 must be cool');
  feed(h,39,0,25,0,8000);if(h.st[0]!==HEAT.NONE)fail('hot: cool must go after 5 s');
  h=heatNew();feed(h,44,0,25,0,0);if(h.st[0]!==HEAT.NONE)fail('hot: 44 without having been hot must show nothing');
  // the lines app.js draws
  const hm=src.match(/\/\/ ---- heating up[\s\S]*?\nfunction coolText/);
  if(!hm)fail('heat block not found in app.js');
  else{
    const tones=[];const S={mode:'idle',bed:[30,60],nozzle:[26,0],units:'C',heat:Object.assign(heatNew(),{from:[undefined,undefined]})};
    const m=new Function('S','play','ic','esc','deg','setTimeout','render','HEAT','heatNew','heatFeed',hm[0].replace(/\nfunction coolText$/,'')+';return {heatTick,heatLine,hotLine}');
    const f=m(S,n=>tones.push(n),()=>'',x=>x,v=>v+'°',()=>{},()=>{},HEAT,heatNew,heatFeed);
    f.heatTick();if(!/Heating the bed 30° of 60°/.test(f.heatLine()))fail('no heating line for a plate below its target');
    S.bed=[45,60];f.heatTick();if(!/style="width:50%"/.test(f.heatLine()))fail('the heating bar is not half way at 45 of 60 from 30');
    S.bed=[60,60];f.heatTick();f.heatTick();
    if(tones.length!==1||tones[0]!=='success')fail('reaching the target did not play the success tone once');
    if(!/Bed ready, 60°/.test(f.heatLine()))fail('no "Bed ready, 60°" at the target');
    S.bed=[50,0];S.heat=Object.assign(heatNew(),{from:[undefined,undefined]});f.heatTick();if(!/Bed hot, 50°/.test(f.hotLine()))fail('no "Bed hot, 50°"');
    S.mode='printing';f.heatTick();if(f.hotLine()!==''||f.heatLine()!=='')fail('heat lines shown during a print');
  }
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
    const PSx={presets:{job:'Job',bed:[{name:'Off',t:0},{name:'PLA',t:60},{name:'PETG',t:80},{name:'ABS',t:100},{name:'ASA',t:100},{name:'TPU',t:50}],nozzle:[{name:'Off',t:0},{name:'PLA',t:210},{name:'PETG',t:240},{name:'ABS',t:260},{name:'ASA',t:260},{name:'TPU',t:230}]}};let PIx=null;
    const f=new Function('S','ic','deg','cmd','busy','toast','v','k','PS','PI','esc',body+';return function(a,v){switch(a){'+am[0]+'}};');
    const run=f(S,()=>'',x=>x+'°',o=>sent.push(o),()=>false,()=>{},undefined,undefined,PSx,null,x=>String(x));
    const mk=pi=>new Function('S','ic','deg','PS','PI','esc',body+';return heatSheet')(S,()=>'',x=>x+'°',PSx,pi,x=>String(x));const heatSheet=mk(null);
    run('heat','bed');
    if(S.sheet!=='heat'||S.hs.k!=='bed'||S.hs.v!==0)fail('tapping the bed did not open its sheet at the current target');
    if(!/Bed temperature/.test(heatSheet())||!/<small>PLA<\/small><b>60°/.test(heatSheet())||!/<small>ABS<\/small><b>100°/.test(heatSheet())||!/<small>TPU<\/small><b>50°/.test(heatSheet()))fail('the bed sheet lacks its title or presets');
    run('hpre',80);if(S.hs.v!==80)fail('a preset did not set the value');
    if(!/chp pri" data-act="hpre" data-v="80"/.test(heatSheet()))fail('the chip whose value equals the pending value must be highlighted');
    if(heatSheet().indexOf('hpre')>heatSheet().indexOf('hrow'))fail('the preset chips must sit above the stepper');
    if(/>Job</.test(heatSheet()))fail('there must be no Job chip when no print is loaded');
    S.job='x';if(!/<small>Job<\/small><b>65°/.test(mk({job:'x',jobBedC:65})()))fail('a loaded print with its own bed temperature must get a Job chip');S.job='';
    for(let i=0;i<10;i++)run('hstep',5);if(S.hs.v!==110)fail('the bed did not stop at 110');
    run('hstep',-5);run('hset');
    if(sent.length!==1||sent[0].kind!=='bed'||sent[0].value!==105||S.sheet!==null)fail('Set did not send the bed temperature and close');
    run('heat','nozzle');for(let i=0;i<70;i++)run('hstep',5);if(S.hs.v!==300)fail('the nozzle did not stop at 300');
    if(!/Nozzle temperature/.test(heatSheet())||!/<small>PETG<\/small><b>240°/.test(heatSheet()))fail('the nozzle sheet lacks its title or presets');
  }
}
// 10. the v21 print screen: the words come from the shared strings, the AI states and alert cards follow the rules, and every panel line fits on one line
{
  const vm=require('vm');
  const ps=fs.readFileSync(__dirname+'/../web/printstrings.js','utf8'),pc=fs.readFileSync(__dirname+'/../web/printscreen.js','utf8');
  const X=vm.runInNewContext(ps+'\n'+pc+';({PS,PS_SIZE,psAi,psIssue,psPanel,psStatus,psSafe,psTop,psf})',{});
  const now=1000000,w=(o)=>Object.assign({on:true,status:'ok',problem:'none',at:now-120,every:3,conf:90},o);
  const k=(o)=>{const a=X.psAi(o,now);return a&&a.k};
  if(k(null)!==null||k({on:false})!==null)fail('Print watch off must hide the AI icon');
  if(k(w({}))!=='watching')fail('an ok look must show Watching');
  if(k(w({status:'warning',problem:'spaghetti'}))!=='possible')fail('a warning must show a possible problem');
  if(k(w({status:'failing',problem:'spaghetti'}))!=='possible')fail('one failing look that has not alerted is still only a possible problem');
  if(k(w({status:'failing',problem:'spaghetti',alert:'failing'}))!=='failing')fail('an alerted failing look must show failing');
  if(k(w({down:true}))!=='down')fail('an unreachable AI must show the gray eye');
  if(k(w({status:'failing',alert:'failing',at:now-3*3600}))!=='watching')fail('an old verdict must not show as a live problem');
  const warn=X.psAi(w({status:'warning',problem:'spaghetti',conf:70}),now),err=X.psAi(w({status:'failing',problem:'spaghetti',alert:'failing',conf:90}),now);
  if(X.psIssue(warn).t!=='Possible spaghetti'||X.psIssue(warn).s!=='Tangled filament, 2 min ago')fail('the warning card lines are wrong: '+JSON.stringify(X.psIssue(warn)));
  if(X.psIssue(err).t!=='Spaghetti detected'||X.psIssue(err).s!=='Seen twice, 2 min ago')fail('the error card title is wrong');
  if(X.psStatus('printing',warn)!=='CHECK PRINT'||X.psStatus('printing',err)!=='PRINT FAILING'||X.psStatus('heating',null)!=='WARMING UP'||X.psStatus('done',null)!=='FINISHED')fail('a status word is wrong');
  // the watchdogs (heat, stall, printer faults): an error owns the card over the AI, a warning only when the AI is not failing
  const heat=X.psSafe([{id:'over-nozzle',level:'error',word:'CHECK PRINTER',title:'Check the printer now',sub:'Nozzle 285° is 65° above target'}]);
  const stuck=X.psSafe([{id:'stall',level:'warning',word:'CHECK PRINT',title:'Print looks stuck',sub:'No progress for 12 min'}]);
  if(X.psSafe([])!==null||X.psSafe(undefined)!==null)fail('no issues must give no card');
  if(X.psTop(null,heat).k!=='er'||X.psTop(null,heat).t!=='Check the printer now'||X.psTop(null,heat).s!=='Nozzle 285° is 65° above target'||X.psTop(null,heat).word!=='CHECK PRINTER')fail('a heat error must own the card');
  if(X.psTop(warn,heat).src!=='safe'||X.psTop(err,heat).src!=='safe')fail('a watchdog error must beat the AI');
  if(X.psTop(err,stuck).src!=='ai'||X.psTop(warn,stuck).src!=='safe'||X.psTop(null,stuck).k!=='wa')fail('a watchdog warning must lose to a failing AI and beat a possible problem');
  if(X.psTop(null,null)!==null)fail('nothing wrong must leave the card alone');
  if(X.psStatus('printing',null,'CHECK PRINTER')!=='CHECK PRINTER')fail('the watchdog status word must show');
  if(X.psPanel({mode:'printing',ai:null,safe:heat,type:'PLA',tipsOn:true,hot:true}).s1.t!=='Go and look at the printer'||X.psPanel({mode:'printing',ai:null,safe:heat,type:'PLA',tipsOn:true,hot:true}).cls!=='er')fail('a heat error must tell the person to look at the printer');
  for(const t of ['Go and look at the printer','Paddy cannot tell what is wrong'])if(/power|unplug|switch off|turn off/i.test(t))fail('never tell the person to cut power');
  for(const kk of ['toolhead-off','plate-off','knocked-loose','toolhead-hit']){const ai=X.psAi(w({status:'warning',problem:kk,conf:60}),now),is=X.psIssue(ai);if(!X.PS.problems[kk]||/problem/.test(is.t)&&kk!=='other')fail(kk+' has no words of its own: '+JSON.stringify(is))}
  // smoke and flame are seen once, so the words must not say "twice in a row"
  for(const kk of ['smoke','flame']){
   const ai=X.psAi(w({status:'failing',problem:kk,alert:'failing',conf:90}),now),is=X.psIssue(ai);
   if(ai.k!=='failing'||/twice/.test(is.t+is.s)||!/seen$/.test(is.t))fail(kk+' must be a failing card with its own words: '+JSON.stringify(is));
   if(/twice/.test(X.psPanel({mode:'printing',ai,type:'PLA',tipsOn:true,hot:true}).s1.s))fail(kk+' panel must not say twice in a row');
  }
  const pan=(o)=>X.psPanel(Object.assign({mode:'printing',ai:null,type:'PLA',tipsOn:true,hot:true},o));
  if(pan({}).s1.t!=='Keep door open a little'||pan({type:'PETG'}).s1.t!=='Keep door open a little')fail('PLA and PETG must get the open-door tip');
  if(pan({type:'ABS'}).s1.t!=='Keep door closed'||pan({type:'ASA'}).s1.t!=='Keep door closed')fail('ABS and ASA must get the closed-door tip');
  if(pan({type:'TPU'}).s1!==null||pan({type:''}).s1!==null)fail('an unknown filament must get no tip');
  if(pan({tipsOn:false}).s1!==null)fail('tips off must remove the door tip');
  if(pan({ai:warn}).s1.t!=='Pause and check'||pan({ai:warn}).cls!=='wa')fail('a warning must replace slot 1 and tint the panel orange');
  if(pan({ai:err}).s1.t!=='Stop the print'||pan({ai:err}).cls!=='er')fail('an error must replace slot 1 and tint the panel red');
  for(const m of ['printing','paused','heating'])if(pan({mode:m,hot:false,ai:err}).s2.t!=='Do not touch inside')fail('the safety slot must stay while a print runs ('+m+')');
  if(pan({mode:'idle',hot:true}).s2.t!=='Do not touch inside')fail('the safety slot must stay while anything is above 45');
  if(/open|closed/i.test(X.PS.langs.en.panel.tipCool.s+X.PS.langs.en.panel.tipWarm.s))fail('a door tip must not say the door is open or closed');
  // the fit test: every panel line, with its longest values filled in, must fit its box on one line at the web size (a wide-letter width table; shorten copy, never cut it with dots)
  const wd=(t,px,bold)=>[...t].reduce((a,c)=>a+('il tfjI.,:;\'|!() '.includes(c)?.30:'mwMW'.includes(c)?.86:/[A-Z0-9]/.test(c)?.68:.56),0)*px*(bold?1.07:1);
  const worst=X.PS.worst||{material:'PETG',pct:'100',what:'detached part',sees:'a detached part',What:'Detached part',words:'tangled filament',ago:'10 min ago'};
  const fit=(t,px,bold,box,name)=>{const f=X.psf(t,worst);if(wd(f,px,bold)>box)fail(`"${f}" (${name}) is too wide for one line (${Math.round(wd(f,px,bold))} of ${box} px). Shorten it.`)};
  const F=X.PS.fit;
  for(const [key,v] of Object.entries(X.PS.langs.en.panel)){fit(v.t,F.title.px,true,F.title.width,'panel '+key+' title');fit(v.s,F.sub.px,false,F.sub.width,'panel '+key+' subtitle')}
  for(const [key,t] of Object.entries(X.PS.langs.en.status))fit(t,F.status.px,true,F.status.width,'status '+key);
  for(const [key,t] of Object.entries(X.PS.langs.en.issue))key.endsWith('Part')?fit(t,F.issuePart.px,false,F.issuePart.width,'issue '+key):fit(t,F.issue.px,true,F.issue.width,'issue '+key);
}
// 11. Health: the header icon follows the worst status, and every row shows its dot class, title and one-line fix
{
  const vm=require('vm');
  const code=fs.readFileSync(__dirname+'/../web/health.js','utf8');
  const ctx={S:{health:''},HD:null,esc:t=>String(t),ic:(n)=>'<svg>'+n+'</svg>',sub:t=>'<top>'+t+'</top>',jget:async()=>({}),render(){}};
  const X=vm.runInNewContext(code+';({healthBtn,healthScr,hRow,HD,S:typeof S!=="undefined"?S:null})',ctx);
  if(X.healthBtn()!=='')fail('no health icon before the server has said how things are');
  for(const [h,cls] of [['ok','hlt ok'],['warn','hlt warn'],['bad','hlt bad']]){ctx.S.health=h;if(!X.healthBtn().includes(cls))fail('the header health icon must be '+cls)}
  X.HD.rows=[{id:'light',group:'camera',name:'Light',status:'warn',title:'Light looks off',sub:'The printer says it is on but the camera sees dark'},{id:'camera',group:'camera',name:'Camera',status:'ok',title:'Camera is working',sub:'Pictures arrive and look clear'},{id:'x',group:'house',name:'Tab5',status:'gray',title:'No Tab5 seen',sub:'Nothing has connected from a Tab5 yet'}];
  X.HD.status='warn';
  const h=X.healthScr();
  if(!/hrow warn/.test(h)||!/hrow ok/.test(h)||!/hrow gray/.test(h)||!/Light looks off/.test(h)||!/Camera is working/.test(h)||!/Something needs a look/.test(h)||!/smoke alarm/.test(h))fail('the Health page is missing a row, a dot class or its summary');
  if(!/data-v="health"/.test(src)&&!/'Health','health'/.test(src))fail('Settings must list Health');
}
// 11. the clock saver: the status word, lines and tint follow the Tab5's rules (paddy_saver_card), and every line fits the roaming block
{
  const vm=require('vm');
  const X=vm.runInNewContext(fs.readFileSync(__dirname+'/../web/printstrings.js','utf8')+'\n'+fs.readFileSync(__dirname+'/../web/printscreen.js','utf8')+';({PS,psSaver,psAi})',{});
  const base={mode:'printing',conn:'ok',pct:42,remMin:95,readyBy:'6:48 PM',now:2000000,endedAt:0,bed:[60,60],nozzle:[220,220],stage:0,ai:null,units:'C'};
  const sv=o=>X.psSaver(Object.assign({},base,o));
  let o=sv({});if(o.status!=='PRINTING'||o.line2!=='Ready by 6:48 PM · 42%'||o.bar!==42||o.time!==95||o.level!=='')fail('saver printing is wrong: '+JSON.stringify(o));
  o=sv({mode:'heating',remMin:5,bed:[48,60],nozzle:[30,220]});if(o.status!=='WARMING UP'||o.line2!=='Ready by 6:48 PM · Bed 48 of 60°'||o.bar!==80)fail('saver warming is wrong: '+JSON.stringify(o));
  o=sv({mode:'paused'});if(o.status!=='PAUSED')fail('saver paused is wrong');
  o=sv({mode:'done',remMin:0,endedAt:2000000-25*60,bed:[30,0],nozzle:[30,0]});if(o.status!=='DONE'||o.line1!=='Finished 25 min ago'||o.line2!=='Part ready to remove')fail('saver done is wrong: '+JSON.stringify(o));
  o=sv({mode:'done',remMin:0,endedAt:2000000-60,bed:[50,0],nozzle:[30,0]});if(o.status!=='COOLING DOWN'||!/^Plate cooling 50/.test(o.line2))fail('saver cooling after a print is wrong: '+JSON.stringify(o));
  o=sv({mode:'failed',remMin:0,endedAt:2000000-120});if(o.status!=='FAILED'||o.line1!=='Failed 2 min ago')fail('saver failed is wrong: '+JSON.stringify(o));
  o=sv({mode:'idle',remMin:0,bed:[41,0]});if(o.status!=='COOLING DOWN')fail('saver idle with a warm plate must say cooling down');
  o=sv({mode:'idle',remMin:0,bed:[30,0]});if(o.status!=='READY'||o.line2!=='')fail('saver idle must say READY');
  o=sv({conn:'off'});if(o.status!=='Printer offline')fail('saver offline is wrong');
  const now=2000000,w=a=>Object.assign({on:true,status:'ok',problem:'none',at:now-60,every:3,conf:90},a);
  o=sv({ai:X.psAi(w({status:'warning',problem:'spaghetti'}),now)});if(o.level!=='wa'||o.status!=='CHECK PRINT'||o.alert!=='Possible spaghetti · tap to look')fail('saver warning is wrong: '+JSON.stringify(o));
  o=sv({ai:X.psAi(w({status:'failing',problem:'spaghetti',alert:'failing'}),now)});if(o.level!=='er'||o.status!=='PRINT FAILING'||o.alert!=='Look at the printer · tap to look')fail('saver error is wrong: '+JSON.stringify(o));
  const wd=(t,px)=>[...t].reduce((a,c)=>a+('il tfjI.,:;\'|!() '.includes(c)?.30:'mwMW'.includes(c)?.86:/[A-Z0-9]/.test(c)?.68:.56),0)*px;
  const sw=X.PS.worst||{};
  for(const [k,t] of Object.entries(X.PS.langs.en.saver)){const f=t.replace(/\{(\w+)\}/g,(m,n)=>sw[n]!=null?sw[n]:'WWWW');if(wd(f,46)>1100)fail(`saver line "${f}" (${k}) is too wide for the block at 46 px (${Math.round(wd(f,46))} of 1100). Shorten it.`)}
  if(wd('10 h 35 m',130)>1100)fail('the saver time left does not fit the block');
  for(const [k,t] of Object.entries(X.PS.langs.en.status)){const sz=t.length>13?80:100;if(wd(t,sz)*1.07>1100)fail(`saver status "${t}" is too wide at ${sz} px`)}
}
// 12. the clock screen start: the delay, the print wait, what holds it off, the stages with a fake clock, and the drift
{
  const S=require(__dirname+'/../web/saver.js');
  const ok=(c,m)=>{if(!c)fail('saver: '+m)};
  for(const m of [0,1,2,5,10,15,30])ok(S.idleClamp(m)===m,'delay '+m+' must be kept');
  ok(S.idleClamp(7)===5&&S.idleClamp(-1)===5&&S.idleClamp(undefined)===5,'any other delay is the default, 5 minutes');
  ok(S.saverDelayMin(5,false)===5&&S.saverDelayMin(1,false)===1,'an idle printer uses the delay as set');
  ok(S.saverDelayMin(1,true)===10&&S.saverDelayMin(5,true)===10&&S.saverDelayMin(15,true)===15&&S.saverDelayMin(0,true)===0,'a running print waits at least 10 minutes, Never stays Never');
  ok(S.stageFor(S.saverDelayMin(5,false),30,299000,false,false)==='full'&&S.stageFor(S.saverDelayMin(5,false),30,301000,false,false)==='dim','5 minutes idle: full, then dim');
  ok(S.stageFor(S.saverDelayMin(5,true),30,301000,false,true)==='full'&&S.stageFor(S.saverDelayMin(5,true),30,601000,false,true)==='dim','a print waits 10 minutes');
  ok(S.stageFor(S.saverDelayMin(0,false),30,99999999,false,false)==='full','Never never starts it');
  ok(!S.saverHeld(false,false,false,false,false),'nothing open must not hold it off');
  ok(S.saverHeld(true,false,false,false,false)&&S.saverHeld(false,true,false,false,false)&&S.saverHeld(false,false,true,false,false)&&S.saverHeld(false,false,false,true,false)&&S.saverHeld(false,false,false,false,true),'the camera, a sheet, help, an alert and the keyboard each hold it off');
  let max=0,jump=0,prev=S.driftPos(1280,720,1180,640,0);
  for(let m=0;m<600;m++){const p=S.driftPos(1280,720,1180,640,m);if(p.x<0||p.y<0||p.x+1180>1290||p.y+640>730)fail('saver: the drift leaves the screen at minute '+m);jump=Math.max(jump,Math.abs(p.x-prev.x),Math.abs(p.y-prev.y));prev=p}
  ok(jump<=17,'the drift moves at most a few pixels a minute (moved '+jump+')');
  ok(jump>0,'the drift must move');
}
// 13. startup: one steady loading screen until the app has been up once, the status line says what is happening, "Reconnecting" only after
{
  const m0=src.match(/function loadWord\(\)[\s\S]*?\nfunction offline\(\)/),m=m0&&[m0[0].replace(/\nfunction offline\(\)$/,'')];
  if(!m)fail('loading screen code not found');
  else{
    const S={authed:null,srv:false,up:false,hasState:false,problem:'',name:'P1S',lastSeen:0};const nav={onLine:true};
    const f=new Function('S','navigator','pose','esc','ago','Date','setTimeout','render',m[0]+';return {loadWord,loading,splash,reconnectBanner}');
    let now=1000;const g=f(S,nav,()=>'','x=>x'.length?x=>String(x):null,()=>'1 min ago',{now:()=>now},()=>{},()=>{});
    if(g.loadWord()!=='Starting')fail('before the server answers the line must say Starting');
    nav.onLine=false;if(g.loadWord()!=='Joining Wi-Fi')fail('without a network the line must say Joining Wi-Fi');
    nav.onLine=true;S.srv=true;S.authed=true;if(g.loadWord()!=='Reaching your printer')fail('with the server up the line must say Reaching your printer');
    if(!g.loading())fail('the loading screen must stay until the app has been up');
    S.up=true;if(g.loading())fail('the loading screen must end once the app has been up');
    S.up=false;S.authed=false;if(g.loading())fail('the sign-in screen must not be hidden by the loading screen');
    S.authed=true;S.problem='code';S.hasState=true;if(g.loading())fail('a wrong access code must show its own card, not the loading screen');
    S.up=true;S.srv=false;if(/Starting|Joining|Reaching/.test(g.reconnectBanner())||!/Reconnecting/.test(g.reconnectBanner()))fail('a link lost after the app was up must say Reconnecting');
    if(/Reconnecting/.test(g.splash()))fail('the loading screen must never say Reconnecting');
  }
}
console.log(`web checks: ${bad} problem(s)`);
process.exit(bad?1:0);
