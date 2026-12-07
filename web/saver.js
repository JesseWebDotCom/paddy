'use strict';
// The screen saver's rules, with no page and no timers, so app.js and the tests can both load it. The Tab5 has the same
// functions in tab5/components/paddy_core (paddy_idle_stage, paddy_saver_spot, paddy_saver_hop_ms); the tests make
// sure they give the same numbers.
//
// A word on burn-in: phones with OLED screens can burn an image in for good. The Tab5 is an IPS LCD and a browser can be
// on any screen. On an LCD the risk is image retention, a faint ghost of something lit for hours that fades after the
// screen shows something else. The cure is the same: never leave one picture lit. Stage 1 is the normal screen. Stage 2
// (after the idle delay) is a dim saver with a clock that hops to a new spot every 30 to 60 seconds. Stage 3 (after the
// screen-off delay, counted from the start of the saver) is a black screen.
const IDLE_MINUTES=[0,1,2,5,10,15,30]; // 0 is Never; the default is 5 (same as paddy_idle_clamp)
const OFF_MINUTES=[0,10,30,60];
const DIM_LEVELS={1:.05,2:.12,3:.25};
const offClamp=m=>OFF_MINUTES.includes(m)?m:30;
const dimClamp=l=>l>=1&&l<=3?l:2;
const mix32=v=>{v=Math.imul(v>>>0,2654435761)>>>0;v^=v>>>15;v=Math.imul(v,2246822519)>>>0;v^=v>>>13;return v>>>0};
// 'full', 'dim' or 'off'. blocked: only the live camera while a print runs (saverBlocked). keepDim: a print is running or an alert
// is waiting, so the screen never goes past dim (the clock still roams).
function stageFor(idleMin,offMin,inactiveMs,blocked,keepDim){
 if(blocked||idleMin<=0)return 'full';
 const dimAt=idleMin*60000;
 if(inactiveMs<dimAt)return 'full';
 if(offMin>0&&!keepDim&&inactiveMs-dimAt>=offMin*60000)return 'off';
 return 'dim';
}
// Where hop n puts a block of boxW by boxH on a screen of scrW by scrH: always fully on screen with a margin. The hops
// go round the four corners in the order top left, bottom right, top right, bottom left, and inside a corner the spot is
// random, so two hops in a row are always in different halves of the screen, far apart.
const CORNER_X=[0,1,1,0],CORNER_Y=[0,1,0,1];
function spot(n,boxW,boxH,scrW,scrH){
 const M=12,rx=Math.max(0,scrW-boxW-2*M),ry=Math.max(0,scrH-boxH-2*M),zw=Math.floor(rx*3/10),zh=Math.floor(ry*3/10),q=n%4;
 const px=mix32((n*2+1)>>>0)%(zw+1),py=mix32((n*2+77)>>>0)%(zh+1);
 return {x:M+(CORNER_X[q]?rx-zw+px:px),y:M+(CORNER_Y[q]?ry-zh+py:py)};
}
const hopMs=n=>30000+mix32((n+1000003)>>>0)%30001;
// The saver starts in every state: a dialog, a done or failed card, offline. Only the live camera while a print runs
// holds it off. Same as paddy_saver_blocked in the Tab5 core.
const saverBlocked=(cameraOpen,printRunning)=>!!(cameraOpen&&printRunning);
// Timed dialogs: toast 6 s, alert prompt 60 s, done card 60 s, sheet 30 s; the plate question, failed card and runout
// never close by themselves. quietMs counts from the dialog opening or the last touch. Same as paddy_dialog_* in the core.
const DIALOG_SECS={toast:6,alert:60,done:60,sheet:30};
const dialogSecs=k=>DIALOG_SECS[k]||0;
const dialogLeft=(k,quietMs)=>{const t=dialogSecs(k);if(!t)return -1;const tot=t*1000;return quietMs>=tot?0:Math.ceil((tot-quietMs)/1000)};
const dialogPct=(k,quietMs)=>{const t=dialogSecs(k);if(!t)return 0;const tot=t*1000;return quietMs>=tot?0:Math.floor((tot-quietMs)*100/tot)};
// The delay as set, 5 for anything else; a running print waits at least 10 minutes after the last touch (paddy_idle_clamp, paddy_saver_delay_min).
const idleClamp=m=>IDLE_MINUTES.includes(m)?m:5;
const saverDelayMin=(idleMin,printBusy)=>idleMin>0&&printBusy&&idleMin<10?10:idleMin;
// The clock screen never starts over the live camera, a sheet or dialog or the keyboard, help, or any alert (paddy_saver_held).
const saverHeld=(camera,overlay,help,alert,keyboard)=>!!(camera||overlay||help||alert||keyboard);
// The block drifts a few pixels each minute (no fade, no jump): centered, then a slow wander of at most 10 pixels across and 7 down.
const drift=min=>({x:Math.round(10*Math.sin(min*0.9)),y:Math.round(7*Math.cos(min*0.7))});
function driftPos(scrW,scrH,boxW,boxH,min){const d=drift(min);return {x:Math.max(0,Math.round((scrW-boxW)/2)+d.x),y:Math.max(0,Math.round((scrH-boxH)/2)+d.y)}}
if(typeof module!=='undefined')module.exports={idleClamp,saverDelayMin,saverHeld,drift,driftPos,saverBlocked,dialogSecs,dialogLeft,dialogPct,IDLE_MINUTES,OFF_MINUTES,DIM_LEVELS,offClamp,dimClamp,mix32,stageFor,spot,hopMs};
