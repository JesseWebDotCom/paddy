'use strict';
// Heating up, ready, hot and cool: the same rules as paddy_heat_feed in the Tab5 core (tab5/components/paddy_core), so both screens
// say and sound the same thing. No page and no timers: app.js and tools/web_check.js both load it.
// A heater is "there" when the rounded reading has reached the rounded target and held for two reports in a row (the printer overshoots
// and dips by a degree); the message shows the TARGET; a dip under the same target stays quiet; a changed target re-arms the tone; one tone
// plays when the LAST heating heater has got there.
const HEAT={NONE:0,WARMING:1,READY:2,HOT:3,COOLED:4,HOT_C:45,COOL_C:40,READY_MS:5000,REPORTS:2,START:3};
const heatNew=()=>({st:[0,0],until:[0,0],shown:[0,0],hold:[0,0],seen:[0,0],toned:[0,0]});
// mode: the print screen's mode; only 'idle' shows heat (a print has its own screens). Returns true when the success tone should play now.
function heatFeed(h,mode,bedNow,bedTgt,nozNow,nozTgt,nowMs){
 const cur=[bedNow,nozNow],tgt=[bedTgt,nozTgt],r=Math.round;let newly=false;
 for(let i=0;i<2;i++){
  if(mode!=='idle'){h.st[i]=HEAT.NONE;h.hold[i]=0;continue}
  if(h.st[i]===HEAT.COOLED){if(nowMs>=h.until[i])h.st[i]=HEAT.NONE;else continue}
  if(r(tgt[i])!==h.seen[i]){h.seen[i]=r(tgt[i]);h.hold[i]=0;h.toned[i]=0;if(h.st[i]===HEAT.WARMING||h.st[i]===HEAT.READY)h.st[i]=HEAT.NONE}
  let toHot=false;
  if(tgt[i]<=0){if(h.st[i]===HEAT.WARMING||h.st[i]===HEAT.READY)h.st[i]=HEAT.NONE;toHot=true}
  else{
   if(r(cur[i])>=r(tgt[i]))h.hold[i]++;else h.hold[i]=0;
   if(h.st[i]===HEAT.READY){if(nowMs>=h.until[i])h.st[i]=HEAT.NONE;else continue}
   if(h.st[i]===HEAT.WARMING){
    if(h.hold[i]>=HEAT.REPORTS){
     if(h.toned[i]===r(tgt[i]))h.st[i]=HEAT.NONE; // it dipped and came back: the same target does not announce itself twice
     else{h.st[i]=HEAT.READY;h.until[i]=nowMs+HEAT.READY_MS;h.shown[i]=r(tgt[i]);h.toned[i]=r(tgt[i]);newly=true}
    }
    continue;
   }
   if(cur[i]<tgt[i]-HEAT.START){h.st[i]=HEAT.WARMING;continue}
   toHot=true;
  }
  if(toHot){
   if(h.st[i]===HEAT.NONE&&cur[i]>HEAT.HOT_C)h.st[i]=HEAT.HOT;
   else if(h.st[i]===HEAT.HOT&&cur[i]<HEAT.COOL_C){h.st[i]=HEAT.COOLED;h.until[i]=nowMs+HEAT.READY_MS}
  }
 }
 const still=h.st[0]===HEAT.WARMING||h.st[1]===HEAT.WARMING;
 return newly&&!still;
}
if(typeof module!=='undefined')module.exports={HEAT,heatNew,heatFeed};
