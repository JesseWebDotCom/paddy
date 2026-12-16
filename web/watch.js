/* AI Watch: the settings page, and the calm "Watching" chip on the home and details screens. The server does the work (internal/watch,
   internal/server/printwatch.go): it looks at one camera picture every few minutes, asks a vision model, and keeps the answers. app.js calls
   wAct() and wChip() and puts watchScreens in its screen map; S.watch is the "watch" part of every state the server sends. */
const watchScreens={watch:watchScr};
const WD={cfg:null,hasKey:false,presets:null,info:null,hist:null,tok:null,showTok:false,key:'',confirm:'',busy:'',msg:'',err:'',camera:true,origin:''};
const W_ACTS=['wsave','wtest','wtog','wauto','wprov','wmin','wthr','wtok','wrot'];
const W_PROV=[['maipai','MaiPai Home'],['openai','Any OpenAI-compatible server'],['anthropic','Anthropic']];
const W_HINT={
 maipai:'The MaiPai Home on your network. It reads pictures with its own vision model, so nothing leaves your home. If Paddy runs on another machine, use the hub\'s network address instead of 127.0.0.1.',
 openai:'Works with Ollama, LM Studio, vLLM, llama.cpp and OpenAI. Paddy sends a standard chat request with the picture inside it.',
 anthropic:'Claude over the Anthropic Messages API. This sends your camera pictures to Anthropic.'
};
const wAgo=t=>{if(!t)return '';const m=Math.max(0,Math.round((Date.now()/1000-t)/60));return m<1?'just now':m<60?m+' min ago':Math.round(m/60)+' h ago'};
const W_WORD={spaghetti:'tangled filament',detached:'the part came off',blob:'a lump on the nozzle','layer-shift':'layers shifted','no-extrusion':'nothing coming out',smoke:'smoke',flame:'flame','toolhead-off':'the toolhead out of place','plate-off':'the plate out of place','plate-missing':'no build plate in the printer','knocked-loose':'the print knocked loose','toolhead-hit':'the toolhead hit the print','first-layer':'the first layer looks off','plate-not-clear':'something already on the plate','plate-type':'the expected plate',other:'something looks off',none:''};

/* the chip: nothing when AI Watch is off, "Watching" when all is well, a warning color when it says otherwise */
function wChip(){
 const w=S.watch;
 if(!w||!w.on||!['printing','paused','heating','done','failed'].includes(S.mode))return '';
 const bad=w.status==='failing'?'er':w.status==='warning'?'wa':'';
 const txt=w.status==='failing'?'Looks like it is failing':w.status==='warning'?'Check the print':w.status==='ok'?'Watching, looks fine':'Watching';
 const sub=w.status&&w.status!=='ok'&&W_WORD[w.problem]?W_WORD[w.problem]+', ':'';
 return `<button class="wchip ${bad}" data-act="go" data-v="watch" aria-label="AI Watch: ${esc(txt)}">${ic(bad?'warn':'eye',30)}<span>${esc(txt)}</span><small>${esc(sub+(w.at?wAgo(w.at):'first look soon'))}</small></button>`;
}

async function wLoad(){
 try{
  const r=await jget('/api/watch');Object.assign(WD,{cfg:r.config,hasKey:r.hasKey,presets:r.presets,info:r.info,camera:r.camera,confirmText:r.confirmText});
  WD.hist=await jget('/api/watch/history');WD.origin=location.origin;
 }catch(e){WD.err=e.message||'Could not load AI Watch.'}
 render();
}
async function wPost(extra,msg){
 const c=WD.cfg;if(!c)return;
 const body=Object.assign({on:c.on,provider:c.provider,url:c.url,model:c.model,minutes:c.minutes,threshold:c.threshold,autoPause:c.autoPause},extra||{});
 WD.err='';WD.msg='';
 try{await post('/api/watch',body);WD.msg=msg||'Saved.';WD.key='';WD.confirm='';await wLoad()}
 catch(e){WD.err=e.message;await wLoad()}
}
function wRead(){const g=id=>{const e=document.getElementById(id);return e?e.value:null};
 const u=g('wurl'),m=g('wmodel');if(u!==null)WD.cfg.url=u;if(m!==null)WD.cfg.model=m}
async function wAct(a,v){
 if(!WD.cfg){wLoad();return}
 wRead();const c=WD.cfg;
 switch(a){
  case 'wtog':c.on=!c.on;wPost({},c.on?'AI Watch is on.':'AI Watch is off.');return;
  case 'wprov':{const p=(WD.presets&&WD.presets.maipai)||{url:'http://127.0.0.1:8770',model:'vision'};
   if(v==='maipai')Object.assign(c,{provider:v,url:p.url,model:p.model});
   else if(v==='openai')Object.assign(c,{provider:v,url:c.provider==='openai'?c.url:'http://127.0.0.1:11434',model:c.provider==='openai'?c.model:''});
   else Object.assign(c,{provider:v,url:'https://api.anthropic.com',model:'claude-sonnet-5-5'});
   break}
  case 'wmin':c.minutes=+v;wPost({},'Saved.');return;
  case 'wthr':c.threshold=v;wPost({},'Saved.');return;
  case 'wsave':{const x={};if(WD.key)x.key=WD.key;wPost(x,'Saved.');return}
  case 'wauto':if(c.autoPause){c.autoPause=false;wPost({},'AI Watch will only alert.')}else{c.autoPause=true;wPost({confirm:WD.confirm},'AI Watch may now pause a print it is sure is failing.')}return;
  case 'wtest':WD.busy='test';WD.msg='';WD.err='';render();
   try{const b={on:c.on,provider:c.provider,url:c.url,model:c.model,minutes:c.minutes,threshold:c.threshold,autoPause:c.autoPause};if(WD.key){b.key=WD.key;WD.key=''}await post('/api/watch',b);
    const r=await post('/api/watch/test',{});WD.msg=`It answered ${r.status}${r.problem&&r.problem!=='none'?' ('+r.problem+')':''}: ${r.reason}`}
   catch(e){WD.err=e.message}
   WD.busy='';wLoad();return;
  case 'wtok':try{WD.tok=(await jget('/api/watch/token')).token}catch(e){WD.err=e.message}WD.showTok=true;break;
  case 'wrot':try{WD.tok=(await post('/api/watch/token',{})).token;WD.msg='A new token was made. The old one no longer works.'}catch(e){WD.err=e.message}WD.showTok=true;break;
 }
 render();
}
document.addEventListener('input',e=>{const t=e.target;if(!t||!t.id)return;
 if(t.id==='wkey')WD.key=t.value;else if(t.id==='wconfirm')WD.confirm=t.value;
 else if(t.id==='wurl'&&WD.cfg)WD.cfg.url=t.value;else if(t.id==='wmodel'&&WD.cfg)WD.cfg.model=t.value});

function watchScr(){
 const c=WD.cfg,w=WD.info||S.watch;
 if(!c)return `<div class="scr">${sub('AI Watch')}<div class="lbl">${WD.err?esc(WD.err):'Loading...'}</div></div>`;
 const tok=WD.tok||'',base=WD.origin||location.origin;
 const last=w&&w.status?`<div class="card"><div class="lbl">Last look, ${esc(wAgo(w.at))}</div><div style="font-size:34px;margin-top:6px"><b>${w.status==='ok'?'Looks fine':w.status==='warning'?'Check the print':'Looks like it is failing'}</b> ${esc(w.reason||'')}</div>${w.alertAt?`<img class="wframe" src="/api/watch/frame?t=${w.alertAt}" alt="The camera picture from the last alert">`:''}</div>`:'';
 const hist=(WD.hist||[]).slice(-6).reverse().map(v=>`<div class="li" style="height:auto;min-height:60px;padding:8px 22px;gap:12px"><span class="pill ${v.status==='ok'?'ok':'warn'}" style="margin:0">${esc(v.status)}</span><span class="grow" style="font-size:28px">${esc(v.reason)}<small class="lbl" style="display:block">${esc(wAgo(v.at))}${v.source==='agent'?', from an outside program':''}${v.job?', '+esc(v.job):''}</small></span></div>`).join('');
 const keyHint=WD.hasKey?'A key is saved. Type a new one to replace it.':'No key saved. Most local servers need none.';
 const auto=c.autoPause?card('Pause a print it is sure is failing',tog('wauto',true),'On. AI Watch sends one command, Pause, after two failing looks in a row. It never stops a print. Tap to turn off.')
  :`<div class="card"><div class="row" style="justify-content:space-between;flex-wrap:nowrap;gap:16px"><span style="font-size:34px">Pause a print it is sure is failing</span>${tog('wauto',false)}</div><div class="lbl" style="margin-top:10px">Off. AI Watch only alerts you. To let it pause, type <b>${esc(WD.confirmText||'pause my prints')}</b> here, then switch it on. A model can be wrong: use this only if you would rather lose a good print than a failed one.</div><input id="wconfirm" class="fld" style="margin-top:10px" autocomplete="off" autocapitalize="off" spellcheck="false" placeholder="${esc(WD.confirmText||'pause my prints')}" value="${esc(WD.confirm)}"></div>`;
 const mcp=`<div class="card"><div style="font-size:34px">Outside AI programs (MCP)</div><div class="lbl" style="margin-top:8px">Claude Desktop, Claude Code and other MCP programs can look at the printer and the camera and post their own verdict. Address: <b>${esc(base)}/mcp</b></div>${WD.showTok?`<div class="lbl" style="margin-top:8px;word-break:break-all">Token: <b>${esc(tok)}</b></div><div class="lbl" style="margin-top:6px">Claude Code: <b>claude mcp add --transport http paddy ${esc(base)}/mcp --header "Authorization: Bearer ${esc(tok)}"</b></div>`:''}<div class="row" style="gap:12px;margin-top:10px">${WD.showTok?'<button class="btn sm" data-act="wrot">Make a new token</button>':'<button class="btn sm" data-act="wtok">Show the token</button>'}</div></div>`;
 return `<div class="scr tight" style="gap:10px">${sub('AI Watch')}
 ${card('Watch my prints',tog('wtog',c.on),`Every ${c.minutes} minutes while a print runs, and once when it ends, Paddy takes one camera picture and asks a vision model if the print looks right. The picture goes only to the address below. It stays on your network unless you point it at a remote service.${WD.camera?'':' This printer model has no camera Paddy can use yet.'}`)}
 ${last}
 <div class="card"><div style="font-size:34px">Vision model</div>${seg('wprov',c.provider,W_PROV)}<div class="lbl" style="margin:8px 0">${esc(W_HINT[c.provider]||'')}</div>
  <input id="wurl" class="fld" type="url" inputmode="url" autocomplete="off" autocapitalize="off" spellcheck="false" placeholder="Server address" value="${esc(c.url)}">
  <input id="wmodel" class="fld" style="margin-top:8px" autocomplete="off" autocapitalize="off" spellcheck="false" placeholder="Model name" value="${esc(c.model)}">
  <input id="wkey" class="fld" style="margin-top:8px" type="password" autocomplete="off" placeholder="Key (optional)" value="${esc(WD.key)}"><div class="lbl" style="margin-top:6px">${keyHint} The key is kept on the server and never shown again.</div>
  <div class="row" style="gap:12px;margin-top:10px"><button class="btn sm pri" data-act="wsave">Save</button><button class="btn sm" data-act="wtest" ${WD.busy?'disabled':''}>${WD.busy?'Looking...':'Look once now'}</button></div>
  ${WD.err?`<div class="alerr">${esc(WD.err)}</div>`:''}${WD.msg?`<div class="okl">${esc(WD.msg)}</div>`:''}</div>
 ${card('Look every',seg('wmin',c.minutes,[[1,'1 min'],[3,'3 min'],[5,'5 min'],[10,'10 min'],[15,'15 min']]))}
 ${card('Alert me on',seg('wthr',c.threshold,[['warning','A warning'],['failing','Only failing']]),'Nothing alerts from one picture. A warning needs two looks that agree, a failing print three (or two that are very sure), and smoke or flame two within 30 seconds. After a doubt AI Watch looks again in about 12 seconds: the sheet says Checking again.')}
 ${auto}${mcp}
 ${hist?`<div class="card"><div style="font-size:34px;margin-bottom:6px">Recent looks</div><div class="list" style="gap:8px">${hist}</div></div>`:''}</div>`;
}
