// Runs the shared touch table (help/gesture-table.json) through web/gesture.js, the same table tab5/tests/test_gesture.c runs,
// and checks the page controller on top: a swipe or a long press lets no click through, a tap does, a double tap lets one.
//   node tools/gesture_test.js
const fs=require('fs');
const T=JSON.parse(fs.readFileSync(__dirname+'/../help/gesture-table.json','utf8'));
const {Gest,Hold,Wheel,Controller,GK}=require(__dirname+'/../web/gesture.js');
let bad=0,checks=0;
const ok=(c,m)=>{checks++;if(!c){bad++;console.log('FAIL '+m)}};
const quiet=c=>c.quiet!==undefined&&c.quiet>=0;
for(const k of Object.keys(T.constants))ok(GK[k]===T.constants[k],'constant '+k);
for(const c of T.cases){
 if(c.hold){
  const h=new Hold();let fired=false;
  for(const[t,x,y,d]of c.path){if(h.feed(t,x,y,!!d).fired)fired=true}
  ok(fired===!!c.fired,c.name+': fired '+fired);
  continue;
 }
 // 1) the pure rules
 const g=new Gest(T.width);if(quiet(c))g.quiet(c.quiet);
 const got=[],clicks=[],wantPass=[];let ti=0;
 for(const[t,x,y,d]of c.path){
  const ev=g.feed(t,x,y,!!d);
  for(const e of ev){if(e==='press')continue;got.push(e);if(e==='tap')clicks.push(g.clickOk(t,7))}
  if(!d)wantPass.push(ev.includes('tap')?clicks[clicks.length-1]===true:false);
 }
 ok(got.join(' ')===c.expect,c.name+': got "'+got.join(' ')+'" expected "'+c.expect+'"');
 ok(JSON.stringify(clicks)===JSON.stringify(c.clicks||[]),c.name+': clicks '+JSON.stringify(clicks));
 // 2) the controller: the native click after each release passes only for an allowed tap, and pages go to the pager
 const pages=[];let pressed=0;
 const ct=new Controller({now:()=>0,scale:()=>1,onPress:()=>pressed++,onUnpress:()=>pressed--});
 const pager={onPage:d=>pages.push(d)};
 if(quiet(c))ct.notifyWake(c.quiet);
 const passes=[];
 for(const[t,x,y,d]of c.path){ct.pointer(t,x,y,!!d,'btn',pager);if(!d)passes.push(ct.click(t+1,true))}
 ok(JSON.stringify(passes)===JSON.stringify(wantPass),c.name+': click passes '+JSON.stringify(passes)+' want '+JSON.stringify(wantPass));
 const wantPages=got.filter(e=>e==='page_left'||e==='page_right').map(e=>e==='page_left'?1:-1);
 ok(JSON.stringify(pages)===JSON.stringify(wantPages),c.name+': pages '+JSON.stringify(pages));
}
// the debug log records decisions and is a capped ring
{const ct=new Controller({now:()=>5,scale:()=>1});ct.pointer(0,10,10,true,'a');ct.pointer(40,10,10,false,'a');ct.click(41,true);ct.click(42,true);
 ok(ct.log.some(e=>e.kind==='tap')&&ct.log.some(e=>e.kind==='click-swallowed'),'log has tap and swallowed click: '+JSON.stringify(ct.log));
 for(let i=0;i<500;i++)ct.note('x');ok(ct.log.length===ct.cap,'ring buffer is capped');}
// a keyboard click (no pointer) always passes
{const ct=new Controller({now:()=>0,scale:()=>1});ok(ct.click(0,false)===true,'keyboard click passes')}
// distances scale with the stage: at half size, a 6 px wobble is 12 px of design, so it is not a tap
{const ct=new Controller({now:()=>0,scale:()=>.5});ct.pointer(0,100,100,true,'a');ct.pointer(30,106,100,true,'a');const r=ct.pointer(60,106,100,false,'a');ok(!r.includes('tap'),'scaled wobble is not a tap')}
// wheel and trackpad: one page per gesture, however long the coasting lasts; vertical movement never pages; a new gesture after a quiet gap pages again
{const w=new Wheel(),q=GK.wheelQuietMs;let t=1000,pages=[];
 for(let i=0;i<40;i++){const r=w.feed(t,i<10?30:3,2);if(r)pages.push(r);t+=16}
 ok(pages.length===1&&pages[0]===1,'one trackpad swipe pages once, got '+JSON.stringify(pages));
 t+=q+1;pages=[];for(let i=0;i<10;i++){const r=w.feed(t,-30,0);if(r)pages.push(r);t+=16}
 ok(pages.length===1&&pages[0]===-1,'the next gesture pages back, got '+JSON.stringify(pages));
 t+=q+1;pages=[];for(let i=0;i<20;i++){const r=w.feed(t,2,60);if(r)pages.push(r);t+=16}
 ok(pages.length===0,'vertical scrolling does not page');
 t+=q+1;ok(w.feed(t,GK.wheelMin-1,0)===0&&w.feed(t+10,1,0)===1,'a small nudge adds up to a page at wheelMin');
 t+=q+30;ok(w.feed(t,GK.wheelMin,0)===1&&w.feed(t+q-5,GK.wheelMin,0)===0,'events closer than wheelQuietMs stay one gesture');}
console.log('gesture: '+checks+' checks, '+bad+' failed');
process.exit(bad?1:0);
