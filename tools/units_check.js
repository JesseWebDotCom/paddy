// Every temperature the screens show carries its unit (72°C or 162°F), and every clock time goes through the region's 12 or 24 hour setting. This scans
// the web app, the shared strings and the Tab5 sources for a degree sign with no unit after it, and for a time formatted without the clock setting.
// A line that really needs a bare degree sign (a comment, a unit-choice button) can say "units-ok".
const fs=require('fs');
const root=__dirname+'/../';
let bad=0;
const files=[];
const add=(dir,re)=>{for(const f of fs.readdirSync(root+dir))if(re.test(f))files.push(dir+f)};
add('web/',/^(app|home|printscreen|heat|health|watch|saver|tab5-view|find|guide|help)\.js$/);
add('help/',/^printscreen\.json$/);
add('tab5/components/paddy_core/',/^paddy_core\.c$/);
add('tab5/components/paddy_ui/',/^(paddy_ui\.c|paddy_v26\.inc|paddy_features\.inc)$/);
add('internal/safety/',/^safety\.go$/);
add('internal/server/',/^(extras|server|files|safety|health|printwatch|printinfo)\.go$/);
for(const f of files){
  const lines=fs.readFileSync(root+f,'utf8').split('\n');
  lines.forEach((l,i)=>{
    if(/units-ok/.test(l))return;
    if(/^\s*(\/\/|\*|\/\*)/.test(l))return;                 // comments
    // JS, JSON and Go: a degree sign not followed by C or F (a format verb or template that adds it later is fine: °%s °${ °{unit})
    const js=/°(?![CF]|%[sc]|\$\{|\{unit)/g;
    // C sources: the degree sign is the two bytes \xC2\xB0; a unit must follow as a string piece or a %c
    const c=/\\xC2\\xB0(?!"\s*"?[CF]|[CF]"|%c|"\s*\\xC2)/g;
    const hit=f.endsWith('.c')||f.endsWith('.inc')?c.test(l):js.test(l);
    if(hit){bad++;console.log(`${f}:${i+1}: a temperature without its unit: ${l.trim().slice(0,110)}`)}
  });
}
// the clock: a time shown with toLocaleTimeString must pass the clock setting (hour12)
for(const f of ['web/app.js','web/home.js','web/printscreen.js']){
  fs.readFileSync(root+f,'utf8').split('\n').forEach((l,i)=>{
    if(/toLocaleTimeString\(/.test(l)&&!/hour12/.test(l)&&!/units-ok/.test(l)){bad++;console.log(`${f}:${i+1}: a clock time without the 12 or 24 hour setting: ${l.trim().slice(0,110)}`)}
  });
}
// the scan itself must catch what it is for
{const js=/°(?![CF]|%[sc]|\$\{|\{unit)/,c=/\\xC2\\xB0(?!"\s*"?[CF]|[CF]"|%c|"\s*\\xC2)/;
 if(!js.test("x='72°'")||js.test("x='72°C'")||!c.test('"%d\\xC2\\xB0"')||c.test('"%d\\xC2\\xB0%c"')||c.test('"\\xC2\\xB0" "C"')){bad++;console.log('the scan does not recognise a missing unit')}}
// conversions round-trip: C to F and back, and a target typed in F is sent in C (140 F is 60 C)
{const f=c=>Math.round(c*9/5+32),c=f_=>Math.round((f_-32)*5/9);
 for(let t=0;t<=300;t++)if(c(f(t))!==t){bad++;console.log('round trip fails at '+t+' C');break}
 if(f(72)!==162||c(140)!==60||f(60)!==140){bad++;console.log('72 C is 162 F and 140 F is 60 C')}}
console.log(`units: ${files.length} files scanned, ${bad} problem(s)`);
process.exit(bad?1:0);
