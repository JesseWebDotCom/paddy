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

// 9. AI Watch alert tone: a new alert plays warn (or failed for a failing one) once; an old one already there at load is silent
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
// 10. the home screens (v26): the words come from the shared strings, the AI states and alert cards follow the rules, and every panel line fits on one line
{
  const vm=require('vm');
  const W=n=>fs.readFileSync(__dirname+'/../web/'+n,'utf8');
  const X=vm.runInNewContext(W('printstrings.js')+'\n'+W('printscreen.js')+'\n'+W('home.js')+';({PS,psAi,psAiEvidence,psIssue,psStatus,psSafe,psTop,psf,hsPlan,hsSaverPos,hsFarHtml,HS_FAR,hsPctSize,hsDoorTip,HS})',{esc:s=>String(s)});
  const now=1000000,w=(o)=>Object.assign({on:true,status:'ok',problem:'none',at:now-120,every:3,conf:90},o);
  const k=(o)=>{const a=X.psAi(o,now);return a&&a.k};
  if(k(null)!==null||k({on:false})!==null)fail('AI Watch off must hide the AI icon');
  if(k(w({}))!=='watching')fail('an ok look must show Watching');
  if(k(w({status:'warning',problem:'spaghetti'}))!=='possible')fail('a warning must show a possible problem');
  if(k(w({status:'failing',problem:'spaghetti'}))!=='possible')fail('one failing look that has not alerted is still only a possible problem');
  if(k(w({status:'failing',problem:'spaghetti',alert:'failing'}))!=='failing')fail('an alerted failing look must show failing');
  if(k(w({down:true}))!=='down')fail('an unreachable AI must show the gray eye');
  if(k(w({status:'failing',alert:'failing',at:now-3*3600}))!=='watching')fail('an old verdict must not show as a live problem');
  const warn=X.psAi(w({status:'warning',problem:'spaghetti',conf:70}),now),err=X.psAi(w({status:'failing',problem:'spaghetti',alert:'failing',conf:90}),now);
  if(X.psIssue(warn).t!=='Possible spaghetti'||X.psIssue(warn).s!=='Tangled filament, 2 min ago')fail('the warning card lines are wrong: '+JSON.stringify(X.psIssue(warn)));
  if(X.psIssue(err).t!=='Spaghetti detected'||X.psIssue(err).s!=='Seen twice, 2 min ago')fail('the error card title is wrong');
  if(X.psStatus('printing',warn)!=='CHECK PRINT'||X.psStatus('printing',err)!=='PRINT FAILING'||X.psStatus('heating',null)!=='WARMING UP'||X.psStatus('done',null)!=='DONE')fail('a status word is wrong');
  // the watchdogs (heat, stall, printer faults): an error owns the card over the AI, a warning only when the AI is not failing
  const heat=X.psSafe([{id:'over-nozzle',level:'error',word:'CHECK PRINTER',title:'Check the printer now',sub:'Nozzle 285°C is 65°C above target'}]);
  const stuck=X.psSafe([{id:'stall',level:'warning',word:'CHECK PRINT',title:'Print looks stuck',sub:'No progress for 12 min'}]);
  if(X.psSafe([])!==null||X.psSafe(undefined)!==null)fail('no issues must give no card');
  if(X.psTop(null,heat).k!=='er'||X.psTop(null,heat).t!=='Check the printer now'||X.psTop(null,heat).s!=='Nozzle 285°C is 65°C above target'||X.psTop(null,heat).word!=='CHECK PRINTER')fail('a heat error must own the card');
  if(X.psTop(warn,heat).src!=='safe'||X.psTop(err,heat).src!=='safe')fail('a watchdog error must beat the AI');
  if(X.psTop(err,stuck).src!=='ai'||X.psTop(warn,stuck).src!=='safe'||X.psTop(null,stuck).k!=='wa')fail('a watchdog warning must lose to a failing AI and beat a possible problem');
  if(X.psTop(null,null)!==null)fail('nothing wrong must leave the card alone');
  if(X.psStatus('printing',null,'CHECK PRINTER')!=='CHECK PRINTER')fail('the watchdog status word must show');
  for(const t of ['Go and look at the printer','Paddy cannot tell what is wrong'])if(/power|unplug|switch off|turn off/i.test(t))fail('never tell the person to cut power');
  for(const kk of ['toolhead-off','plate-off','knocked-loose','toolhead-hit']){const ai=X.psAi(w({status:'warning',problem:kk,conf:60}),now),is=X.psIssue(ai);if(!X.PS.problems[kk]||/problem/.test(is.t)&&kk!=='other')fail(kk+' has no words of its own: '+JSON.stringify(is))}
  // smoke and flame are seen once, so the words must not say "twice in a row"
  for(const kk of ['smoke','flame']){
   const ai=X.psAi(w({status:'failing',problem:kk,alert:'failing',conf:90}),now),is=X.psIssue(ai);
   if(ai.k!=='failing'||/twice/.test(is.t+is.s)||!/seen$/.test(is.t))fail(kk+' must be a failing card with its own words: '+JSON.stringify(is));
  }
  if(/open|closed/i.test(X.PS.langs.en.panel.tipCool.s+X.PS.langs.en.panel.tipWarm.s))fail('a door tip must not say the door is open or closed');
  // ---- the home screens (web/home.js): states, slots, copy rules ----
  const base={mode:'printing',units:'C',pct:25,remMin:84,readyBy:'11:06 PM',bed:[60,60],nozzle:[220,220],warm:null,ai:null,safe:null,type:'PLA',tipsOn:true,door:false,notices:0,filamentErr:false,endedMin:-1,tookMin:-1,layers:200,coolMin:-1};
  const pl=o=>X.hsPlan(Object.assign({},base,o));
  const s1=p=>p.slots[0]&&p.slots[0].t,s2=p=>p.slots[1]&&p.slots[1].t;
  if(pl({}).key!=='printing'||pl({}).status!=='PRINTING'||pl({}).big!=='1 h 24 m'||pl({}).sub!=='Ready by 11:06 PM')fail('the printing state is wrong: '+JSON.stringify(pl({}).big));
  if(pl({mode:'heating',bed:[64,75],warm:{name:'Bed',now:64,tgt:75}}).key!=='warming'||pl({mode:'heating',bed:[64,75],warm:{name:'Bed',now:64,tgt:75}}).pc.lab!=='bed, target 75°C')fail('the warming state is wrong');
  if(pl({mode:'idle',bed:[26,0],nozzle:[26,0]}).key!=='ready'||pl({mode:'idle',bed:[62,0],nozzle:[30,0]}).key!=='ready')fail('idle must be the ready state');
  if(pl({mode:'done',bed:[62,0],nozzle:[40,0]}).key!=='doneHot'||pl({mode:'done',bed:[31,0],nozzle:[30,0]}).key!=='doneCool')fail('done splits into hot and cool');
  if(pl({ai:warn}).key!=='warning'||pl({ai:err}).key!=='error'||!pl({ai:warn}).th.card||!pl({ai:err}).th.card||pl({ai:warn}).th.tone!=='amber'||pl({ai:err}).th.tone!=='red')fail('warning is an orange top card and error a red one (amber and red tones, filled card)');
  // slot 1 and 2 (the mock): the door tip only from the reported filament; the safety line while anything is above 45
  if(s1(pl({}))!=='Open door a little'||pl({}).slots[0].s!=='PLA likes cool air'||pl({type:'PETG'}).slots[0].s!=='PETG likes cool air')fail('PLA and PETG must get the open-door tip with the material in the subtitle');
  if(s1(pl({type:'ABS'}))!=='Keep door closed'||pl({type:'ASA'}).slots[0].s!=='ASA likes warm air')fail('ABS and ASA must get the closed-door tip');
  if(pl({type:'TPU'}).slots[0]!==null||pl({type:''}).slots[0]!==null||pl({tipsOn:false}).slots[0]!==null)fail('an unknown or unreported filament, or tips off, must give no door tip');
  for(const m of ['printing','paused'])if(s2(pl({mode:m,bed:[20,60],nozzle:[20,200]}))!=='Do not touch inside')fail('the safety line must stay in slot 2 while a print runs ('+m+')');
  if(pl({}).slots[1].s!=='Nozzle and bed can burn you')fail('the safety subtitle while printing is wrong');
  if(s2(pl({mode:'heating',bed:[30,60],nozzle:[30,0],warm:{name:'Bed',now:30,tgt:60}}))!==null)fail('a cold warming printer has no safety line');
  if(s2(pl({mode:'heating',bed:[64,75],warm:{name:'Bed',now:64,tgt:75}}))!=='Do not touch inside')fail('a hot warming printer needs the safety line');
  const hot62=pl({mode:'idle',bed:[62,0],nozzle:[30,0]});
  if(s1(hot62)!=='Do not touch inside'||hot62.slots[0].s!=='Nozzle and bed can burn you'||hot62.slots[1].s===hot62.slots[0].s||hot62.slots[0].c!==X.HS.RED)fail('a hot idle printer leads with the red safety line naming the temperature');
  {const ev=X.psAiEvidence({class:'camera',need:3,votes:2,frames:2,lightAuto:true},X.PS.langs.en.ai);
   if(ev.join('|')!=='Looked at: the camera picture|2 of 3 looks agree|Compared 2 pictures|AI Watch turned the light on')fail('the AI sheet evidence lines: '+ev.join('|'));
   if(X.psAiEvidence({class:'print'},X.PS.langs.en.ai).length!==1)fail('a look with no votes or frames shows only its kind')}
  if(pl({mode:'printing'}).icon!=='printer'||pl({mode:'paused'}).icon!=='pause'||pl({mode:'heating'}).icon!=='flame')fail('the PRINTING badge is the printer glyph, PAUSED the pause bars, WARMING UP the flame');
  if(!/@keyframes hsnz\{from\{transform:translateX\(-/.test(fs.readFileSync(__dirname+'/../web/app.css','utf8'))||!/\.nzs\{animation:hsnz 1\.4s/.test(fs.readFileSync(__dirname+'/../web/app.css','utf8'))||!/calm \.hs \.nzs\{animation:none/.test(fs.readFileSync(__dirname+'/../web/app.css','utf8')))fail('the sliding nozzle keyframes, or the calm and reduced-motion stops, are missing');
  if(pl({mode:'idle',bed:[44,0],nozzle:[30,0]}).slots[0].t==='Do not touch inside')fail('44 degrees is warm, not hot: no red warning');
  if(pl({mode:'idle',bed:[45,0],nozzle:[30,0]}).slots[0].t==='Do not touch inside')fail('45 degrees is warm, not hot: no red warning');
  if(pl({mode:'idle',bed:[46,0],nozzle:[30,0]}).slots[0].t!=='Do not touch inside')fail('46 degrees is hot: the red warning');
  if(s1(pl({mode:'idle',bed:[26,0],nozzle:[120,0]}))!=='Do not touch inside'||pl({mode:'idle',bed:[26,0],nozzle:[120,0],endedMin:5}).slots[1].s!=='Nozzle is 120°C')fail('a hot nozzle is named');
  const dh=pl({mode:'done',bed:[62,0],nozzle:[40,0],coolMin:12});
  if(s1(dh)!=='Do not touch inside'||s2(dh)!=='Wait for plate to cool'||dh.slots[1].s!=='About 12 min left')fail('done and hot: the warning leads and the plate must cool first');
  const dc=pl({mode:'done',bed:[31,0],nozzle:[30,0]});
  if(s1(dc)!=='Remove the part'||dc.slots[0].s!=='Plate is 31°C'||s2(dc)!=='Clear the plate'||dc.slots[0].c!==X.HS.GRN)fail('done and cool: remove the part, then clear the plate');
  // "Remove the part" never appears while anything is above 45, in any mode
  for(const m of ['idle','done','failed','printing','paused','heating'])for(const b of [20,44,46,62,90])for(const n of [20,46,120,220]){
   const p=pl({mode:m,bed:[b,0],nozzle:[n,0]});
   if((b>45||n>45)&&p.slots.some(s=>s&&/Remove the part/.test(s.t)))fail(`"Remove the part" shown while hot (${m}, bed ${b}, nozzle ${n})`);
   if(p.slots.some(s=>s&&s.t&&s.t.length>24||s&&s.s&&s.s.length>34))fail('a slot is over its character limit in '+m);
  }
  if(pl({ai:warn}).slots[0].t!=='Pause and check'||pl({ai:warn}).slots[0].s!=='Possible spaghetti'||pl({ai:warn}).slots[1].t!=='Do not touch inside')fail('a warning replaces slot 1 and keeps the safety line');
  if(pl({ai:err}).slots[0].t!=='Stop the print'||pl({ai:err}).slots[0].s!=='Spaghetti seen twice'||pl({ai:err}).slots[0].c!==X.HS.RED)fail('an error replaces slot 1 with the red stop line');
  if(pl({ai:warn}).big!=='Possible spaghetti'||pl({ai:warn}).sub!=='Tangled filament, 2 min ago'||pl({ai:err}).big!=='Spaghetti detected'||pl({ai:err}).sub!=='Seen twice, 2 min ago')fail('the alert title and subtitle are wrong: '+pl({ai:warn}).big+' / '+pl({ai:warn}).sub);
  if(s1(pl({safe:heat}))!=='Go look at the printer'||pl({safe:heat}).key!=='error')fail('a heat error must tell the person to look at the printer');
  if(/power|unplug|switch off|turn off/i.test(JSON.stringify(X.PS.langs.en.panel)))fail('never tell the person to cut power');
  // the percentage: top aligned, sized by digits
  if(X.hsPctSize(5)!==98||X.hsPctSize(25)!==88.5||X.hsPctSize(100)!==77)fail('the percentage size by digits is 98, 88.5, 77 (style table metricSize rows)');
  // no confidence percentage in alert copy
  for(const [kind,grp] of Object.entries({panel:X.PS.langs.en.panel,issue:X.PS.langs.en.issue}))for(const [k,v] of Object.entries(grp)){const txt=typeof v==='string'?v:v.t+' '+v.s;if(/\{pct\}|% sure|percent sure/i.test(txt))fail(`${kind}.${k} shows a confidence percentage: ${txt}`)}
  for(const [k,v] of Object.entries(X.PS.problems))for(const f of ['errorTitle','errorPart'])if(v[f]&&/\{pct\}|% sure/.test(v[f]))fail(`problem ${k} ${f} shows a confidence percentage`);
  // the words fit: titles at most 24 characters and subtitles at most 34 for every panel, issue and home line, with every problem filled in
  {
   const lim=X.PS.limits||{title:24,sub:34},wst=X.PS.worst||JSON.parse(require('fs').readFileSync(__dirname+'/../help/printscreen.json','utf8')).worst||{};
   const all=[];
   for(const v of Object.values(X.PS.langs.en.panel)){all.push([v.t,lim.title]);all.push([v.s,lim.sub])}
   for(const [k,v] of Object.entries(X.PS.langs.en.issue))all.push([v,/Part$|CodeLine$/.test(k)?lim.sub:(lim.issueTitle||lim.title)]);
   for(const v of Object.values(X.PS.langs.en.home||{}))all.push([v,lim.sub]);
   const worstAll=[...Object.values(X.PS.problems).map(p=>({what:p.name,What:p.name[0].toUpperCase()+p.name.slice(1),sees:p.sees,words:p.words})),{}];
   for(const [txt,cap] of all)for(const p of worstAll){const f=X.psf(txt,Object.assign({},wst,p));if(f.length>cap)fail(`"${f}" has ${f.length} characters, the limit is ${cap}`)}
   if(!X.PS.limits)fail('help/printscreen.json must state the character limits');
  }
  // the fit test: every panel line, with its longest values filled in, must fit its box on one line at the web size (a wide-letter width table; shorten copy, never cut it with dots)
  const wd=(t,px,bold)=>[...t].reduce((a,c)=>a+('il tfjI.,:;\'|!() '.includes(c)?.30:'mwMW'.includes(c)?.86:/[A-Z0-9]/.test(c)?.68:.56),0)*px*(bold?1.07:1);
  const worst=X.PS.worst||{material:'PETG',pct:'100',what:'detached part',sees:'a detached part',What:'Detached part',words:'tangled filament',ago:'10 min ago'};
  const fit=(t,px,bold,box,name)=>{const f=X.psf(t,worst);if(wd(f,px,bold)>box)fail(`"${f}" (${name}) is too wide for one line (${Math.round(wd(f,px,bold))} of ${box} px). Shorten it.`)};
  const F=X.PS.fit;
  for(const [key,v] of Object.entries(X.PS.langs.en.panel)){fit(v.t,F.title.px,true,F.title.width,'panel '+key+' title');fit(v.s,F.sub.px,false,F.sub.width,'panel '+key+' subtitle')}
  for(const [key,t] of Object.entries(X.PS.langs.en.status))fit(t,F.status.px,true,F.status.width,'status '+key);
  for(const [key,t] of Object.entries(X.PS.langs.en.issue))key.endsWith('Part')?fit(t,F.issuePart.px,false,F.issuePart.width,'issue '+key):fit(t,F.issue.px,true,F.issue.width,'issue '+key);
  // 11b. the far view: the status, the finish time and the time left are all there, status first
  {
   const o={kind:'printing',status:'PRINTING',bar:43,time:95,level:'',line2:'',at:''};
   const h=X.hsFarHtml(o,{clock:'9:41 PM',doneAt:'Done at 10:28 PM',n:3});
   for(const w of ['PRINTING','43%','1h 35m left','Done at 10:28 PM','class="fb"'])if(!h.includes(w))fail('the far view must show '+w+': '+h);
   if(h.indexOf('PRINTING')>h.indexOf('43%')||h.indexOf('43%')>h.indexOf('Done at'))fail('the far view order is status, percent and time left, finish time');
   const seen=new Set();for(let n=0;n<12;n++){const m=/--fx:(-?\d+)px;--fy:(-?\d+)px/.exec(X.hsFarHtml(o,{clock:'x',doneAt:'Done at 1:00 AM',n}));seen.add(m[1]+','+m[2]);if(Math.abs(+m[1])>24||Math.abs(+m[2])>14)fail('the far view drifts off its margin');}
   if(seen.size<10)fail('the far view must move every minute of its 12-minute loop (burn-in): only '+seen.size+' places');
   const f=X.hsFarHtml({kind:'failed',status:'FAILED',bar:-1,time:-1,level:'',line1:'2 min ago',line2:'',at:''},{clock:'9:41 PM',doneAt:'',n:0});
   if(!f.includes('FAILED')||f.includes('Done at'))fail('a failed print shows its status and no finish time: '+f);
  }
  // the screensaver block moves each minute along a slow loop: always on the canvas, never at the same spot twice in a row, closing the loop
  {
   const pos=m=>X.hsSaverPos(m,680,382.5,420,206);let prev=pos(0),moved=0;
   for(let m=1;m<=60;m++){const p=pos(m);if(p.x<0||p.y<0||p.x+420>680||p.y+206>382.5)fail('the saver block leaves the canvas at minute '+m);if(p.x===prev.x&&p.y===prev.y)fail('the saver block did not move at minute '+m);moved=Math.max(moved,Math.abs(p.x-prev.x)+Math.abs(p.y-prev.y));prev=p}
   if(pos(0).x!==pos(12).x||pos(0).y!==pos(12).y)fail('the saver loop must close after 12 minutes');
   if(moved<30)fail('the saver block must really move');
   const q=X.hsSaverPos(3,520,580,420,206);if(q.x<0||q.x+420>520||q.y+206>580)fail('the saver block must fit the upright canvas too');
  }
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
// 10b. the chime and the jingle: a good print plays the chime at the end and the jingle once at safe to touch, a failed print only its own tone
{
  const T=require(__dirname+'/../web/tones.js');
  const mk=(phase,bed)=>({online:true,phase,trays:[],bed:{now:bed}});
  const t=T.makeToner();t(mk('printing',60));
  if(t(mk('done',60))!=='success')fail('a finished print did not play the success chime');
  if(t(mk('done',45))!==null)fail('the jingle played while the plate was still above '+T.SAFE_TOUCH_C);
  if(t(mk('done',T.SAFE_TOUCH_C))!=='cooled')fail('the jingle did not play once the plate reached the safe temperature');
  if(t(mk('done',30))!==null)fail('the jingle played twice');
  const f=T.makeToner();f(mk('printing',60));
  if(f(mk('failed',60))!=='failed')fail('a failed print did not play the failure tone');
  if(f(mk('failed',30))!==null||f(mk('idle',25))!==null)fail('a failed print played the jingle when it cooled');
  if(T.TONES.cooled.length<5||T.TONES.success.length<2||JSON.stringify(T.TONES.cooled)===JSON.stringify(T.TONES.failed))fail('the jingle must be several notes and differ from the failure tone');
}
// 11. the clock saver: the status word, lines and tint follow the Tab5's rules (paddy_saver_card), and every line fits the roaming block
{
  const vm=require('vm');
  const X=vm.runInNewContext(fs.readFileSync(__dirname+'/../web/printstrings.js','utf8')+'\n'+fs.readFileSync(__dirname+'/../web/printscreen.js','utf8')+';({PS,psSaver,psAi})',{});
  const base={mode:'printing',conn:'ok',pct:42,remMin:95,readyBy:'6:48 PM',now:2000000,endedAt:0,bed:[60,60],nozzle:[220,220],stage:0,ai:null,units:'C'};
  const sv=o=>X.psSaver(Object.assign({},base,o));
  let o=sv({});if(o.status!=='PRINTING'||o.line2!=='Ready by 6:48 PM · 42%'||o.bar!==42||o.time!==95||o.level!=='')fail('saver printing is wrong: '+JSON.stringify(o));
  o=sv({mode:'heating',remMin:5,bed:[48,60],nozzle:[30,220]});if(o.status!=='WARMING UP'||o.line2!=='Ready by 6:48 PM · Bed 48°C of 60°C'||o.bar!==80)fail('saver warming is wrong: '+JSON.stringify(o));
  o=sv({mode:'paused'});if(o.status!=='PAUSED')fail('saver paused is wrong');
  o=sv({mode:'done',remMin:0,endedAt:2000000-25*60,bed:[30,0],nozzle:[30,0]});if(o.status!=='DONE'||o.line1!=='Finished 25 min ago'||o.line2!=='Part ready to remove')fail('saver done is wrong: '+JSON.stringify(o));
  o=sv({mode:'done',remMin:0,endedAt:2000000-60,bed:[50,0],nozzle:[30,0]});if(o.status!=='COOLING DOWN'||!/^Plate 50/.test(o.line2))fail('saver cooling after a print is wrong: '+JSON.stringify(o));
  o=sv({mode:'failed',remMin:0,endedAt:2000000-120});if(o.status!=='FAILED'||o.line1!=='Failed 2 min ago')fail('saver failed is wrong: '+JSON.stringify(o));
  o=sv({mode:'idle',remMin:0,bed:[41,60]});if(o.status==='COOLING DOWN')fail('saver with the plate heating toward a target must not say cooling down: '+JSON.stringify(o));
  o=sv({mode:'idle',remMin:0,bed:[41,0]});if(o.status!=='COOLING DOWN')fail('saver idle with a warm plate must say cooling down');
  o=sv({mode:'idle',remMin:0,bed:[30,0],nozzle:[30,0]});if(o.status!=='READY'||o.line2!=='')fail('saver idle must say READY');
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
// 12. the clock screen start: the delay, the print wait, what holds it off, and the stages with a fake clock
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

{ /* finish times: the printer's own value unless the learned ratio is on, with 5 samples, and never in the last 20 minutes (same rules as the Tab5) */
  const src=fs.readFileSync('web/app.js','utf8');
  const m1=src.match(/const learnOk=[^\n]*\n/),m2=src.match(/const rem=[^\n]*\n/),m3=src.match(/const adjSecs=[^\n]*\n/);
  if(!m1||!m2||!m3)fail('learnOk, rem and adjSecs must exist in app.js');
  else{
    const S={remain:57,hist:{ratio:1,samples:20}};
    const g=new Function('S',m1[0]+m2[0]+m3[0]+';return {rem,adjSecs}')(S);
    if(g.rem()!==57)fail('with ratio 1 (the default) the time left must be the printer value');
    S.hist={ratio:1.2,samples:4};if(g.rem()!==57)fail('under 5 samples the printer value must stay');
    S.hist={ratio:1.2,samples:5};if(g.rem()!==68)fail('with 5 samples and the setting on the ratio must apply');
    S.remain=19;if(g.rem()!==19)fail('never in the last 20 minutes');
    if(g.adjSecs(600)!==600)fail('a print under 20 minutes is never corrected');
    if(g.adjSecs(3600)!==4320)fail('a long file estimate takes the ratio');
  }
}

{ /* the door tip is steady (same rules as the Tab5's paddy_tipmem_update) */
  const H=require('../web/home.js'),m={};
  H.hsTipMem(m,'a',[],'PLA',0);if(m.kind!==1)fail('PLA gives the open-door tip');
  H.hsTipMem(m,'a',[],'',10);if(m.kind!==1)fail('no active tray must not remove the tip');
  H.hsTipMem(m,'a',[],'ABS',20);if(m.kind!==1)fail('a tip that is showing stays 60 seconds');
  H.hsTipMem(m,'a',[],'PLA',40);if(m.kind!==1)fail('the tip stays one tip through PLA, none, ABS, none, PLA');
  H.hsTipMem(m,'a',[],'PLA',70);if(m.kind!==2||m.mat!=='ABS'||!m.vent||m.vmat!=='ABS')fail('after 60 s the enclosure rule and the ventilation tip apply for the rest of the print');
  const j={};H.hsTipMem(j,'b',['PLA','PLA','PLA','ABS'],'PLA',0);if(j.kind!==2||!j.vent)fail('a job with PLA and ABS gets the enclosure rule at once');
  const n={};H.hsTipMem(n,'c',[],'',0);if(n.kind)fail('an unknown filament gives no tip');
}
// stale alert wording: nothing may promise an alert from one look (the two-verdict rule)
for(const f of fs.readdirSync(__dirname+'/../web').filter(f=>/\.(js|html)$/.test(f)&&f!=='sw.js')){
  fs.readFileSync(__dirname+'/../web/'+f,'utf8').split('\n').forEach((l,i)=>{if(/alerts? (you )?(at once|straight away|immediately)|alert(s|ed)? on (a|one) (single )?(picture|look|frame)/i.test(l))fail(`web/${f}:${i+1}: stale alert wording (an alert needs two agreeing looks): ${l.trim().slice(0,100)}`)});
}
console.log(`web checks: ${bad} problem(s)`);
process.exit(bad?1:0);
