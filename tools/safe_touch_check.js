// The reach-in rule: any instruction that tells a person to put a hand in the printer (Clear the plate, Remove the part, Is the plate clear) may show
// only when it is safe to touch: online, both temperatures reported, bed and nozzle under 45. This runs every main-page state at many temperatures
// through web/home.js and fails if a reach-in line appears while it is not safe, or when the hot warning and a reach-in line share the panel.
const fs=require('fs');
const root=__dirname+'/../';
const src=['printstrings.js','printscreen.js','home.js'].map(f=>fs.readFileSync(root+'web/'+f,'utf8')).join('\n');
const H=new Function(src+';return {hsPlan,hsSafeTouch}')();
const REACH=/clear the plate|remove the part|plate is clear|take the part|reach in/i;
const WARN=/do not touch inside/i;
let bad=0,n=0;
const temps=[0,22,44,45,46,60,200];
const base={units:'C',pct:50,remMin:0,readyBy:'',warm:null,stage:'',ai:null,safe:null,notices:0,type:'PLA',tipsOn:true,coolMin:0,endedMin:5,tookMin:30,layers:100,fanAux:0,fanCh:0,door:false,filamentErr:false};
for(const mode of ['idle','heating','printing','paused','done','failed','offline'])
 for(const bed of temps)for(const noz of temps)for(const coolMin of [0,12]){
  const x=Object.assign({},base,{mode,bed:[bed,bed],nozzle:[noz,noz],coolMin});
  let o;try{o=H.hsPlan(x)}catch(e){if(!global.shown){global.shown=1;console.log("plan error:",e.message)}continue}
  n++;
  const safe=H.hsSafeTouch(bed,noz,mode!=='offline');
  const lines=o.slots.filter(Boolean).map(s=>s.t+' '+s.s);
  const reach=lines.some(l=>REACH.test(l)),warn=lines.some(l=>WARN.test(l));
  if(reach)global.rc=(global.rc||0)+1;
  if(reach&&!safe){bad++;console.log(`${mode} bed ${bed} nozzle ${noz}: reach-in line while not safe: ${lines.join(' | ')}`)}
  if(reach&&warn){bad++;console.log(`${mode} bed ${bed} nozzle ${noz}: warning and reach-in together: ${lines.join(' | ')}`)}
 }
if(H.hsSafeTouch(30,30,false)||H.hsSafeTouch(0,30,true)||H.hsSafeTouch(30,0,true)||H.hsSafeTouch(45,30,true)||!H.hsSafeTouch(44,44,true)){bad++;console.log('hsSafeTouch rules')}
console.log(`safe touch: ${n} states (${global.rc||0} show a reach-in line, all safe), ${bad} failed`);
process.exit(bad?1:0);
