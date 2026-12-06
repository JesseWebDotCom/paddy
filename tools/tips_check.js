// Runs the Print tips examples (tab5/tests/materials.txt and materials_all.txt) through web/tips.js and web/materials.js,
// and fails if the web app lets an unverified claim through. The C host test and help/materials_test.go read the same files.
const fs=require('fs');
const root=__dirname+'/../';
const T=new Function(fs.readFileSync(root+'web/materials.js','utf8')+';'+fs.readFileSync(root+'web/tips.js','utf8')+
  ';return {tipResolve,tipPick,tipDoorAt,tipChip,MATERIALS}')();
let bad=0,n=0;
const rows=f=>fs.readFileSync(root+'tab5/tests/'+f,'utf8').split('\n').filter(l=>l&&l[0]!=='#').map(l=>l.split('|'));
for(const c of rows('materials.txt')){
  n++;while(c.length<7)c.push('');
  const t=T.tipPick(c[0].split(';'),c[1]);
  const key=t?t.key:'',head=t?t.headline:'';
  if(key!==c[2]||head!==c[3]){bad++;console.log(`"${c[0]}" on "${c[1]}": got "${key}" "${head}", wanted "${c[2]}" "${c[3]}"`);continue}
  if(t&&c[4]!==''){
    const bed=parseFloat(c[4]);
    if(c[5]&&T.tipDoorAt(t,bed)!==c[5]){bad++;console.log(`"${c[0]}" on "${c[1]}" at ${c[4]} C: door "${T.tipDoorAt(t,bed)}", wanted "${c[5]}"`)}
    if(c[6]&&T.tipChip(t,bed)!==c[6]){bad++;console.log(`"${c[0]}" on "${c[1]}" at ${c[4]} C: chip "${T.tipChip(t,bed)}", wanted "${c[6]}"`)}
  }
}
for(const c of rows('materials_all.txt')){
  n++;
  const t=T.tipResolve(c[0],c[1]);
  if(!t){bad++;console.log(`"${c[0]}" on "${c[1]}": no material`);continue}
  const got=[t.key,t.headline,'0',T.tipDoorAt(t,0),T.tipChip(t,0),t.details.join('~'),t.plate,t.nozzle,t.dry,t.ams,t.vent?'1':'0'];
  got.forEach((g,i)=>{if(g!==c[i+2]){bad++;console.log(`"${c[0]}" on "${c[1]}": column ${i+3} is "${g}", wanted "${c[i+2]}"`)}});
}
// the web table must not hold anything unverified
const js=fs.readFileSync(root+'web/materials.js','utf8');
for(const w of ['unverified','maintainer_notes','"source"']){if(js.includes(w)){bad++;console.log(`web/materials.js holds "${w}"`)}}
console.log(`tips: ${n} examples, ${bad} failed`);
process.exit(bad?1:0);
