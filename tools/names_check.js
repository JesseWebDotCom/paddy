// Runs the same examples as tab5/tests/names.txt through web/app.js's printName.
const fs=require('fs');
const src=fs.readFileSync(__dirname+'/../web/app.js','utf8');
const m=src.match(/\/\/ printName begin([\s\S]*?)\/\/ printName end/);
if(!m){console.error('printName not found in web/app.js');process.exit(1)}
const printName=new Function(m[1]+';return printName')();
let bad=0,n=0;
for(const ln of fs.readFileSync(__dirname+'/../tab5/tests/names.txt','utf8').split('\n')){
  if(!ln||ln[0]==='#')continue;
  const [raw,title,want]=ln.split('|');n++;
  const got=printName(raw,title);
  if(got!==want){bad++;console.log(`name "${raw}" gave "${got}", wanted "${want}"`)}
}
console.log(`names: ${n} examples, ${bad} failed`);
process.exit(bad?1:0);
