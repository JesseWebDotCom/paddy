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
console.log(`web checks: ${bad} problem(s)`);
process.exit(bad?1:0);
