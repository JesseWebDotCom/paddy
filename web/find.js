/* Find something to print, paste a link, and "will this work?". Words and the list of sites come from
   LESSONS.find (lessons.js, made from help/lessons.json). app.js calls fAct(), ckRow(), ckList(), gTyping()
   and uses findScreens in its screen map. The server does the real work: /api/library/fetch, /api/sites and
   /api/print/check. */
const findScreens={find:findScr,sites:sitesScr};
const FDRAFT={url:'',busy:false,res:null,err:''};
const SDRAFT={name:'',url:'',err:''};

/* ---- the list of sites ---- */
const sitesNow=()=>S.sites||LESSONS.find.sites;
async function loadSites(){try{const r=await jget('/api/sites');S.sites=r.sites;S.sitesCustom=r.custom;render()}catch(e){}}
function sendUrl(){
 const u=(S.sinfo&&S.sinfo.urls||[]).find(x=>!/localhost|127\.0\.0\.1|\[::1\]/.test(x));
 return (u||location.origin).replace(/\/$/,'')+'/send';
}
function qrOf(text,px){try{return qrSvg(text,px)}catch(e){return `<div class="fnoqr">This link is too long for a QR code. Tap the card.</div>`}}

/* ---- Find something to print ---- */
function findScr(){
 const cards=sitesNow().map(s=>`<a class="fsite" href="${esc(s.url)}" target="_blank" rel="noopener"><div class="fqr">${qrOf(s.url,200)}</div><b>${esc(s.name)}</b><small>${esc(s.note||'')}</small></a>`).join('');
 const send=`<div class="fsite send"><div class="fqr">${qrOf(sendUrl(),200)}</div><b>Send it to Paddy</b><small>Scan this when you have the file. Then paste the link or choose the file.</small></div>`;
 return `<div class="scr">${sub('Find something to print')}<div class="fdesc">Scan a code with your phone. Pick a model, download the file, then scan the last code to send it here.</div><div class="fgrid">${cards}${send}</div></div>`;
}

/* ---- Paste a link ---- */
function fetchSheet(){
 const d=FDRAFT,r=d.res;
 const res=r?`<div class="${r.saved?'okl':'warnl'}">${esc(r.message)}</div>`:'';
 const err=d.err?`<div class="alerr">${esc(d.err)}</div>`:'';
 const done=r&&r.saved?`<button class="btn pri f1" data-act="fetchview" data-v="${esc(r.name)}">Open it</button>`:`<button class="btn pri f1" data-act="fetchgo" ${d.busy?'disabled':''}>${d.busy?'Fetching...':'Get the file'}</button>`;
 return `<div class="ovl"><div class="sheet wide"><h3>${ic('download',44)} Paste a link</h3><p>Paste a link to a model file (it ends in .3mf, .stl or .gcode). Paddy puts a sliced file in your library. It never starts a print.</p>
 <input id="fl" class="fld" type="url" inputmode="url" autocomplete="off" autocapitalize="off" spellcheck="false" placeholder="https://" value="${esc(d.url)}">${res}${err}
 <div class="row" style="gap:18px;margin-top:16px;flex-wrap:nowrap"><button class="btn f1" data-act="close">Close</button>${done}</div>
 <div class="dim" style="font-size:24px;margin-top:14px">A link to a model page cannot be fetched: the sites block that. Download the file in your browser, then use Choose a file.</div></div></div>`;
}
async function fetchGo(){
 const d=FDRAFT;d.err='';d.res=null;
 if(!d.url.trim()){d.err='Paste a link first.';render();return}
 d.busy=true;render();
 try{d.res=await post('/api/library/fetch',{url:d.url.trim()});if(d.res.saved){S.lib=null;loadLib()}}
 catch(e){d.err=e.message}
 d.busy=false;render();
}

/* ---- the sites list (Settings, Model sites) ---- */
function sitesScr(){
 const rows=sitesNow().map((s,i)=>`<div class="li" style="height:auto;min-height:84px;padding:10px 26px;gap:14px"><div class="grow" style="min-width:0"><b>${esc(s.name)}</b><div class="lbl" style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(s.url)}</div></div><button class="btn sm dng" data-act="siterm" data-v="${i}" aria-label="Remove">${ic('x',30)}</button></div>`).join('');
 const d=SDRAFT;
 return `<div class="scr" style="gap:12px">${sub('Model sites')}<div class="lbl">These are the sites on the Find page, and the only places Paddy fetches files from. ${S.sitesCustom?'This is your own list.':'This is the standard list.'}</div>
 <div class="list" style="gap:10px">${rows}</div>
 <div class="row" style="gap:12px;flex-wrap:nowrap"><input id="sn" class="fld" style="flex:1" placeholder="Name" maxlength="24" value="${esc(d.name)}"><input id="su" class="fld" style="flex:2" type="url" inputmode="url" autocapitalize="off" placeholder="https://" value="${esc(d.url)}"><button class="btn pri" data-act="siteadd">Add</button></div>
 ${d.err?`<div class="alerr">${esc(d.err)}</div>`:''}
 ${S.sitesCustom?`<button class="btn out" data-act="sitereset">Back to the standard list</button>`:''}</div>`;
}
async function saveSites(list){
 try{const r=await post('/api/sites',list===null?{reset:true}:{sites:list});S.sites=r.sites;S.sitesCustom=r.custom;SDRAFT.err=''}
 catch(e){SDRAFT.err=e.message}
 render();
}

/* ---- Will this work? ---- */
const ICON={blocker:'alert',warning:'warn',tip:'check'};
function ckIssues(res){
 if(!res)return [];
 if(res.issues&&res.issues.length)return res.issues;
 return [...(res.problems||[]).map(t=>({severity:'blocker',text:t})),...(res.warnings||[]).map(t=>({severity:'warning',text:t}))];
}
function ckList(res){
 return ckIssues(res).map(i=>`<div class="ck s-${i.severity}"><span class="ci">${ic(ICON[i.severity]||'check',34)}</span><span class="ct"><b>${esc(i.text)}</b>${i.next?`<small>${esc(i.next)}</small>`:''}</span></div>`).join('');
}
/* one glanceable row on the file page; tap it for the whole list and the Start button */
function ckRow(){
 const r=S.fsck&&S.fsck.res;
 if(!r)return `<div class="ckrow"><span class="dim">Checking this file against your printer...</span></div>`;
 const is=ckIssues(r),b=is.filter(i=>i.severity==='blocker'),w=is.filter(i=>i.severity==='warning');
 const top=b[0]||w[0],cls=b.length?'blocker':w.length?'warning':'ok';
 const head=b.length?'This will not work yet':w.length?'Check this first':'Looks good for your printer';
 const more=b.length+w.length-1;
 return `<button class="ckrow ${cls}" data-act="ckopen"><span class="ci">${ic(b.length?'alert':w.length?'warn':'check',38)}</span><span class="ct"><b>${head}</b>${top?`<small>${esc(top.text)}${more>0?' (+'+more+' more)':''}</small>`:'<small>The printer, nozzle and filament match.</small>'}</span>${ic('right',30)}</button>`;
}
function ckLoad(){ /* ask the server again when the file, plate or slots change */
 const f=S.fs;if(!f||S.screen!=='filedetail')return;
 const key=JSON.stringify([f.name,f.plate,f.useAms,f.useAms?f.ams:[],AMS.map(a=>a.t+a.r)]);
 if(S.fsck&&S.fsck.key===key)return;
 S.fsck={key,res:null};
 const mine=S.fsck;
 post('/api/print/check',{source:'library',name:f.name,plate:f.plate,useAms:f.useAms,ams:f.useAms?f.ams:[],options:f.opts}).then(r=>{if(S.fsck===mine){mine.res=r;render()}}).catch(()=>{if(S.fsck===mine){mine.res={problems:[],warnings:[],issues:[]};render()}});
}
function gTyping(){const ae=document.activeElement;return !!ae&&/^(INPUT|TEXTAREA)$/.test(ae.tagName)&&(S.sheet==='fetch'||S.screen==='sites')}

/* ---- actions ---- */
function fAct(a,v){
 switch(a){
  case 'findgo':S.sinfo||loadInfo();loadSites();go('find');break;
  case 'sitesgo':loadSites();go('sites');break;
  case 'fetchopen':Object.assign(FDRAFT,{url:'',busy:false,res:null,err:''});S.sheet='fetch';break;
  case 'fetchgo':fetchGo();return;
  case 'fetchview':S.sheet=null;S.stack=['home'];S.screen='library';act('openfile',v);return;
  case 'siteadd':{const list=sitesNow().map(s=>({name:s.name,url:s.url,hosts:s.hosts,note:s.note}));list.push({name:SDRAFT.name,url:SDRAFT.url});saveSites(list).then(()=>{if(!SDRAFT.err){SDRAFT.name=SDRAFT.url='';render()}});return}
  case 'siterm':{const list=sitesNow().filter((s,i)=>i!==+v).map(s=>({name:s.name,url:s.url,hosts:s.hosts,note:s.note}));saveSites(list);return}
  case 'sitereset':saveSites(null);return;
  case 'ckopen':fsStart();return;
  case 'ovr':if(S.startc)S.startc.override=!S.startc.override;break;
 }
}
document.addEventListener('input',e=>{
 const t=e.target;if(!t||!t.id)return;
 if(t.id==='fl')FDRAFT.url=t.value;
 else if(t.id==='sn')SDRAFT.name=t.value;
 else if(t.id==='su')SDRAFT.url=t.value;
});

/* the old two lists in the start sheet become one list with severity and next step */
function ckSheetBody(c){
 const r=c.res||{problems:[],warnings:[]},is=ckIssues(r),hasB=is.some(i=>i.severity==='blocker');
 const ovr=hasB&&r.canOverride?`<button class="ckovr ${c.override?'on':''}" data-act="ovr"><i></i>I have read this and want to go on anyway</button>`:'';
 return ckList(r)+ovr;
}

(()=>{const s=document.createElement('style');s.textContent=`
.fdesc{font-size:30px;color:var(--dim);flex:none}
.fgrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(165px,1fr));gap:16px;flex:1;min-height:0;overflow-y:auto;align-content:start;padding-bottom:8px}
.fsite{background:var(--card);border-radius:28px;padding:16px 14px;display:flex;flex-direction:column;align-items:center;gap:8px;text-align:center;color:var(--text);text-decoration:none;min-width:0}
.fsite.send{background:var(--acc);color:#fff}.fsite.send small{color:#fffd}
.fsite b{font-size:30px}.fsite small{font-size:20px;color:var(--dim);line-height:1.2}
.fqr{width:100%;max-width:200px;aspect-ratio:1;border-radius:14px;overflow:hidden;background:#fff}
.fqr svg{width:100%;height:100%;display:block}
.fnoqr{font-size:20px;color:#333;padding:14px}
.pt .fgrid{grid-template-columns:repeat(2,1fr)}
.ck{display:flex;gap:16px;align-items:flex-start;border-radius:22px;padding:14px 20px;margin-top:10px;background:var(--card2)}
.ck .ct{display:flex;flex-direction:column;min-width:0}.ck b{font-size:28px;line-height:1.2;font-weight:600}.ck small{font-size:24px;color:var(--dim);line-height:1.25;margin-top:2px}
.ck.s-blocker{background:var(--errbg)}.ck.s-blocker .ci{color:var(--err)}
.ck.s-warning{background:var(--warnbg)}.ck.s-warning .ci{color:var(--warn)}
.ck.s-tip .ci{color:var(--ok)}
.ckovr{display:flex;align-items:center;gap:16px;margin-top:14px;font-size:28px;font-weight:600;text-align:left;min-height:80px}
.ckovr i{width:44px;height:44px;border-radius:12px;border:3px solid var(--dim);flex:none}.ckovr.on i{background:var(--acc);border-color:var(--acc)}
.ckrow{display:flex;align-items:center;gap:16px;width:100%;min-height:84px;border-radius:24px;padding:10px 22px;text-align:left;background:var(--card);flex:none}
.ckrow .ct{display:flex;flex-direction:column;flex:1;min-width:0}.ckrow b{font-size:30px}.ckrow small{font-size:23px;color:var(--dim);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.ckrow.ok .ci{color:var(--ok)}.ckrow.warning{background:var(--warnbg)}.ckrow.warning .ci{color:var(--warn)}.ckrow.blocker{background:var(--errbg)}.ckrow.blocker .ci{color:var(--err)}
.okl{background:var(--card2);border-radius:22px;padding:14px 20px;margin-top:12px;font-size:28px;line-height:1.3}
.tabsrow{display:flex;gap:12px;align-items:center;flex-wrap:wrap;flex:none}.tabsrow .sp{flex:1}
`;document.head.appendChild(s)})();
