// 1. Runs the examples in tab5/tests/names.txt through web/app.js's printName (and jobnames.js).
// 2. Fails if the web app or the Tab5 shows a raw job name without going through printName / jname().
const fs=require('fs');
const root=__dirname+'/../';
const src=fs.readFileSync(root+'web/app.js','utf8');
const m=src.match(/\/\/ printName begin([\s\S]*?)\/\/ printName end/);
if(!m){console.error('printName not found in web/app.js');process.exit(1)}
const JOBNAMES=new Function(fs.readFileSync(root+'web/jobnames.js','utf8')+';return JOBNAMES')();
const printName=new Function('JOBNAMES',m[1]+';return printName')(JOBNAMES);
let bad=0,n=0;
for(const ln of fs.readFileSync(root+'tab5/tests/names.txt','utf8').split('\n')){
  if(!ln||ln[0]==='#')continue;
  const [raw,title,want]=ln.split('|');n++;
  const got=printName(raw,title);
  if(got!==want){bad++;console.log(`name "${raw}" gave "${got}", wanted "${want}"`)}
}
// the rule: a raw job name may be read, compared and sent, never drawn
let raw=0;
src.split('\n').forEach((l,i)=>{
  if(/\$\{\s*(esc\(\s*)?S\.job\b/.test(l)||/S\.job\s*\+\s*['"`]/.test(l)||/['"`]\s*\+\s*S\.job\b/.test(l)){
    if(/encodeURIComponent\(S\.job\)/.test(l.replace(/\$\{[^}]*encodeURIComponent\(S\.job\)[^}]*\}/g,'')))return;
    if(/\$\{encodeURIComponent\(S\.job\)/.test(l)&&!/\$\{\s*(esc\(\s*)?S\.job\b/.test(l.replace(/encodeURIComponent\(S\.job\)/g,'')))return;
    raw++;console.log(`web/app.js:${i+1}: shows S.job without printName`)}
});
const ui=fs.readFileSync(root+'tab5/components/paddy_ui/paddy_ui.c','utf8');
ui.split('\n').forEach((l,i)=>{
  if(!/G\.st\.job/.test(l))return;
  if(/lab\(|labw\(|snprintf\(\s*(buf|out|t|b)\b/.test(l)&&!/jname\(\)/.test(l)&&!/pinfo_job|objs_job|thumb_get/.test(l)){raw++;console.log(`paddy_ui.c:${i+1}: draws G.st.job without jname()`)}
});
console.log(`names: ${n} examples, ${bad} failed; ${raw} places show a raw job name`);
process.exit(bad||raw?1:0);
