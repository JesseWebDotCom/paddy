// The reach-in rule, three bands by the worse of bed and nozzle (C): Cool under 40 (reach-in lines allowed), Warm 40 to 45 (only the wait line, no red
// warning), Hot over 45 (the red warning and the wait line). A missing reading is hot. This runs every main-page state at many temperatures through
// web/home.js and fails if a reach-in line shows when it is not cool, if the warning shows when it is only warm, or if the warning and a reach-in line
// share the panel. It also pins the READY wording at nozzle 80 and bed 74.
const fs=require('fs');
const root=__dirname+'/../';
const src=['printstrings.js','printscreen.js','home.js'].map(f=>fs.readFileSync(root+'web/'+f,'utf8')).join('\n');
const H=new Function(src+';return {hsPlan,hsBand,hsSafeTouch,psSaver}')();
const REACH=/clear the plate|remove the part|plate is clear|take the part|reach in/i;
const WARN=/do not touch inside/i;
let bad=0,n=0,reachN=0;
const fail=m=>{bad++;console.log(m)};
const temps=[0,22,38,39,40,41,44,45,46,60,200];
const base={fil:{type:'PLA',slot:1},fanAux:40,fanCh:30,layer:10,vent:false,units:'C',pct:50,remMin:0,readyBy:'',warm:null,stage:'',ai:null,safe:null,notices:0,type:'PLA',tipsOn:true,coolMin:0,endedMin:5,tookMin:30,layers:100,fanAux:0,fanCh:0,door:false,filamentErr:false};
for(const mode of ['idle','heating','printing','paused','done','failed','offline'])
 for(const bed of temps)for(const noz of temps)for(const coolMin of [0,12]){
  const x=Object.assign({},base,{mode,bed:[bed,bed],nozzle:[noz,noz],coolMin});
  let o;try{o=H.hsPlan(x)}catch(e){fail('plan error: '+e.message);continue}
  n++;
  const band=H.hsBand(0,bed,noz,mode!=='offline');
  const live=['printing','paused','heating'].includes(mode);
  const lines=o.grid.filter(c=>c&&!c.temps).map(s=>s.t+' '+s.s); // the four cells of the 2 by 2 grid
  if(!o.grid[0]||!o.grid[2]||!o.grid[3])fail(`${mode} bed ${bed} nozzle ${noz}: an empty cell in the grid`);
  if(o.grid.some(c=>c&&c.temps))fail(`${mode}: a chip in the grid`);
  {const ts=o.grid.filter(Boolean).map(c=>c.t);if(new Set(ts).size!==ts.length&&mode!=='offline')fail(`${mode} bed ${bed} nozzle ${noz}: two grid cells say the same thing: ${ts.join(' | ')}`)}
  if(!o.grid[1])fail(`${mode} bed ${bed} nozzle ${noz}: the top right cell is empty`);
  const reach=lines.some(l=>REACH.test(l)),warn=lines.some(l=>WARN.test(l));
  if(reach)reachN++;
  if(reach&&band!==0)fail(`${mode} bed ${bed} nozzle ${noz}: reach-in line while not cool: ${lines.join(' | ')}`);
  if(reach&&warn)fail(`${mode} bed ${bed} nozzle ${noz}: warning and reach-in together: ${lines.join(' | ')}`);
  if(!live&&band===1&&warn)fail(`${mode} bed ${bed} nozzle ${noz}: the red warning shows when it is only warm: ${lines.join(' | ')}`);
  if(!live&&band===2&&mode!=='offline'&&!warn)fail(`${mode} bed ${bed} nozzle ${noz}: hot but no warning: ${lines.join(' | ')}`);
 }
// the edges and the hysteresis
const E=(prev,b,nz,on=true)=>H.hsBand(prev,b,nz,on);
if(E(0,39.9,30)!==0||E(0,40,30)!==1||E(0,45,30)!==1||E(0,45.1,30)!==2)fail('hsBand edges going up');
if(E(1,39.5,30)!==1||E(1,38.9,30)!==0||E(2,44.5,30)!==2||E(2,44,30)!==1)fail('hsBand hysteresis going down');
if(E(0,30,0)!==2||E(0,0,30)!==2||E(0,30,30,false)!==2||H.hsSafeTouch(40,30,true)||!H.hsSafeTouch(39,39,true))fail('hsBand missing readings or the safe test');
// READY at nozzle 80 and bed 74, finished 5 minutes ago: the big number is the hotter one with its own label, "Cooling down" under the status, and the rows are the warning and the wait line
{
 const x=Object.assign({},base,{mode:'idle',bed:[74,0],nozzle:[80,0],endedMin:5,band:2});
 const o=H.hsPlan(x);
 const t=o.slots.filter(Boolean).map(s=>s.t);
 if(!o.pc||o.pc.n!=='80°C'||o.pc.lab!=='nozzle')fail('READY 80/74: the big number must be 80°C labelled nozzle, got '+JSON.stringify(o.pc));
 if(o.sub!=='Cooling down')fail('READY 80/74: the line under the status must say Cooling down, got '+o.sub);
 if(!/do not touch inside/i.test(t[0]||'')||!/wait for plate to cool/i.test(t[1]||'')||t.length!==2)fail('READY 80/74: the rows are the warning then the wait line, got '+t.join(' | '));
 const sv=H.psSaver({mode:'idle',conn:'ok',pct:0,remMin:0,readyBy:'',now:1000,endedAt:700,bed:[74,0],nozzle:[80,0],units:'C',band:2});
 if(!/Nozzle/.test(sv.line2)||/Plate cooling/.test(sv.line2))fail('saver names the hotter one: '+sv.line2);
}
console.log(`safe touch: ${n} states (${reachN} show a reach-in line, all cool), ${bad} failed`);
process.exit(bad?1:0);
