// Print tips: material-aware advice from MATERIALS (web/materials.js, made from help/materials.json by tools/genmaterials.py).
// The rule that picks a material and layers the advice is the same as help/materials.go and tab5's paddy_core.c; tools/tips_check.js
// runs every example in tab5/tests/materials.txt and materials_all.txt through this file. Change the rule in all of them together.
function tipWords(s){return String(s||'').toLowerCase().split(/[^a-z0-9]+/).filter(Boolean)}
// a match word hits when its parts (split on anything but letters and digits) are consecutive tokens
function tipHit(word,toks){const p=tipWords(word);if(!p.length)return false;for(let i=0;i+p.length<=toks.length;i++){let ok=true;for(let k=0;k<p.length;k++)if(toks[i+k]!==p[k]){ok=false;break}if(ok)return true}return false}
function tipAny(ws,toks){return (ws||[]).some(w=>tipHit(w,toks))}
// the advice for one filament type string on a printer model key (P1S, A1M ...), or null for a type that matches no material
function tipResolve(type,model){
  const toks=tipWords(type);
  for(const key of MATERIALS.order){
    const m=MATERIALS.materials[key];
    if(!m||!tipAny(m.match,toks))continue;
    const r=Object.assign({},m.default);
    let variant='';
    for(const [vn,v] of Object.entries(m.variants||{})){if(tipAny(v.match,toks)){variant=vn;for(const [k,x] of Object.entries(v))if(k!=='match')r[k]=x;break}}
    if(model&&m.models&&m.models[model])Object.assign(r,m.models[model]);
    const dl=r.door_lid||{};
    return {key,name:m.name,variant,door:dl.value||'unspecified',bedOverC:dl.bed_over_c||0,vent:!!(r.ventilation&&r.ventilation.needed),
      headline:r.headline||'',details:r.details||[],plate:(r.plate||{}).text||'',nozzle:(r.nozzle||{}).text||'',dry:(r.dry||{}).text||'',ams:(r.ams||{}).text||'',
      chamber:r.chamber||'',cooldown:r.cooldown||'',firstLayer:r.first_layer_cooling||''};
  }
  return null;
}
// of several filament types the most demanding: a closed door first, then fresh air, then the order of MATERIALS.order
function tipDemand(t){return [t.door==='closed'?-2:(t.door==='crack'||t.door==='open')?-1:0,t.vent?0:1,MATERIALS.order.indexOf(t.key)]}
function tipLess(a,b){for(let i=0;i<a.length;i++)if(a[i]!==b[i])return a[i]<b[i];return false}
function tipPick(types,model){let best=null;for(const ft of types||[]){const t=tipResolve(ft,model);if(t&&(!best||tipLess(tipDemand(t),tipDemand(best))))best=t}return best}
// the door advice for a bed target in C: with none (0 or less) the plain value stands; bedOverC is where the advice changes
function tipDoorAt(t,bed){const v=t.door;if(!t.bedOverC||!(bed>0))return v;if(bed>t.bedOverC)return v==='closed'?'crack':v;return (v==='crack'||v==='open')?'shut_ok':v}
function tipChip(t,bed){const d=tipDoorAt(t,bed);
  if(d==='crack')return 'Door: crack open';if(d==='open')return 'Door: open';
  if(d==='closed')return t.vent?'Keep door closed, ventilate':'Keep door closed';
  if(d==='shut_ok')return 'Door can stay shut';
  return t.vent?'Print in fresh air':t.name+' tips'}
