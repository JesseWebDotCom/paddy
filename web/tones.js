'use strict';
// Every sound Paddy makes, and which printer change makes which one. Pure data and logic (no page, no
// audio), so app.js and a Node test (web/test_tones.js) both load it. The Tab5 has the same table in
// tab5/components/paddy_core; tools/parity.py fails when the two differ.
// A note is [hertz, start in seconds, length in seconds, optional loudness].
// The plate counts as safe to touch at or below this many degrees C (the Tab5 has PADDY_COOL_SAFE_C; tools/parity.py checks they match).
const SAFE_TOUCH_C=40;
const TONES={
 success:[[659,0,.12],[784,.11,.12],[988,.22,.3]],          // a print finished: a short chime
 warn:[[587,0,.14],[587,.22,.14]],                           // filament is running low, or Stop was held
 error:[[330,0,.22],[247,.2,.4]],                            // a command was refused
 tap:[[1200,0,.04,.06]],                                     // a button press (All taps only)
 started:[[523,0,.11],[659,.1,.1],[784,.2,.22]],             // a print started
 paused:[[698,0,.14],[523,.16,.26]],                         // the print paused, no error
 failed:[[392,0,.18],[330,.18,.18],[262,.36,.42]],           // the print failed
 runout:[[294,0,.2],[294,.26,.2],[220,.52,.38]],             // filament ran out, or another error paused it
 firstlayer:[[784,0,.09],[988,.11,.11]],                     // first layer done
 nearly:[[880,0,.1],[880,.14,.1],[1047,.28,.22]],            // nearly done
 cooled:[[784,0,.12],[988,.12,.12],[1175,.24,.12],[988,.36,.12],[1175,.48,.14],[1568,.62,.36]], // safe to touch after a good print: the jingle (never after a failed one)
 offline:[[440,0,.2],[330,.22,.32]],                         // the printer went offline
 online:[[330,0,.16],[440,.14,.24]],                         // the printer is back
 door:[[466,0,.15],[466,.2,.15],[466,.4,.15]],               // the door was opened
 ask:[[659,0,.14],[784,.18,.14],[659,.36,.2]],               // a question for you: plate clear? or a screen wants to join
 pairok:[[784,0,.12],[988,.11,.12],[1175,.22,.28]],          // this screen was approved
 pairno:[[392,0,.16],[294,.17,.32]],                         // this screen was refused
 signin:[[277,0,.16],[277,.2,.16]],                          // a wrong PIN
 update:[[880,0,.08],[1175,.1,.08],[880,.2,.08],[1175,.3,.08]] // a newer printer firmware is available
};
// In quiet hours only these play.
const QUIET_OK=['error','failed','runout','door'];
const VOLUMES={1:.35,2:.65,3:1};

const ACTIVE=p=>p==='printing'||p==='prepare'||p==='paused';
// The screen mode a state means, without the person's "Continue" on the low filament note.
function modeOf(d){
 if(!d||!d.online)return 'offline';
 if(d.phase==='paused')return d.error?'runout':'paused';
 if(d.phase==='printing'){const a=(d.trays||[]).find(t=>t.active);return a&&a.remain>=0&&a.remain<=12?'lowfil':'printing'}
 return {prepare:'heating',done:'done',failed:'failed'}[d.phase]||'idle';
}
// Remembers the last state and says which tone, if any, the new one calls for. One tone per change.
function makeToner(){
 let p=null,first=false,near=false,cool=false;
 return function next(d){
  const was=p;p=d;if(!was)return null;
  const m=modeOf(d),pm=modeOf(was);
  if(was.online&&!d.online)return 'offline';
  if(!was.online&&d.online)return 'online';
  if(!d.online)return null;
  if(!ACTIVE(was.phase)&&(d.phase==='printing'||d.phase==='prepare')){first=near=cool=false;return 'started'}
  if(!was.door&&d.door)return 'door';
  if(m==='runout'&&pm!=='runout')return 'runout';
  if(d.phase==='failed'&&was.phase!=='failed'){cool=false;return 'failed'}
  if(d.phase==='done'&&ACTIVE(was.phase)){cool=true;return 'success'}
  if(d.phase==='paused'&&was.phase==='printing'&&!d.error)return 'paused';
  if(m==='lowfil'&&pm!=='lowfil')return 'warn';
  if(d.phase==='printing'&&!first&&d.layer>=2){first=true;return 'firstlayer'}
  if(d.phase==='printing'&&!near&&(d.percent>=95||(d.percent>=50&&d.minutes>0&&d.minutes<=5))){near=true;return 'nearly'}
  if(cool&&(d.phase==='done'||d.phase==='idle')&&d.bed&&d.bed.now>0&&d.bed.now<=SAFE_TOUCH_C){cool=false;return 'cooled'}
  if(d.watch&&was.watch&&d.watch.alertAt&&d.watch.alertAt!==was.watch.alertAt)return d.watch.alert==='failing'?'failed':'warn';
  {const old=(was.issues||[]).map(i=>i.id),fresh=(d.issues||[]).filter(i=>!old.includes(i.id));if(fresh.length)return fresh.some(i=>i.level==='error')?'failed':'warn'} // a watchdog found something new
  if(!was.firmwareNew&&d.firmwareNew)return 'update';
  return null;
 };
}
// Does the Sounds setting, the quiet window and the tone's class let it play?
function allowed(setting,name,quiet){
 if(!TONES[name]||setting==='off')return false;
 if(name==='tap'&&setting!=='all')return false;
 return !quiet||QUIET_OK.includes(name);
}
if(typeof module!=='undefined')module.exports={SAFE_TOUCH_C,TONES,QUIET_OK,VOLUMES,modeOf,makeToner,allowed};
