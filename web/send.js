/* The phone page behind the QR code on the Find screen: paste a link or choose a file, and Paddy adds it to the library. */
const H={'X-Paddy':'1','Content-Type':'application/json'};
const $=id=>document.getElementById(id);
// plain begin
// What to show for a failed request: the server's own sentence when it is one, otherwise a sentence that says what to try.
function plain(text,status){
  const t=String(text||'').trim();
  if(status===401)return 'Sign in first.';
  if(status===413)return 'That file is too big for Paddy. Try a smaller one.';
  if(status===502||status===503||status===504)return 'Paddy could not be reached. Check that it is running, then try again.';
  if(!t||t.length>240||/[<>]/.test(t)||/^\d{3}\b/.test(t)||/^http:/i.test(t))return 'That did not work. Reload the page and try again.';
  return t;
}
// plain end
const say=(id,t,cls)=>{$(id).innerHTML='';if(!t)return;const d=document.createElement('div');d.className='msg '+(cls||'');d.textContent=t;$(id).appendChild(d)};
async function api(path,opt){
  const r=await fetch(path,opt);
  if(r.status===401){show(false);throw new Error('Sign in first.')}
  const t=await r.text();
  if(!r.ok)throw new Error(plain(t,r.status));
  try{return JSON.parse(t)}catch(e){return {}}
}
function show(authed){$('login').classList.toggle('hide',authed);$('main').classList.toggle('hide',!authed)}
async function start(){
  try{
    const s=await (await fetch('/api/session')).json();
    show(!!s.authed||s.open===true);
    if(s.authed||s.open)sites();
  }catch(e){show(false)}
}
async function sites(){
  try{
    const r=await api('/api/sites');
    $('sites').innerHTML='';
    r.sites.forEach(s=>{const a=document.createElement('a');a.href=s.url;a.target='_blank';a.rel='noopener';a.textContent=s.name;$('sites').appendChild(a)});
  }catch(e){}
}
$('pingo').onclick=async()=>{
  say('loginmsg','');
  try{
    const r=await fetch('/api/login',{method:'POST',headers:H,body:JSON.stringify({pin:$('pin').value,name:'Phone'})});
    if(!r.ok){say('loginmsg',r.status===401?'That PIN is not right.':plain(await r.text(),r.status),'bad');return}
    $('pin').value='';start();
  }catch(e){say('loginmsg','Could not reach Paddy.','bad')}
};
$('pick').onclick=()=>$('file').click();
$('file').onchange=async()=>{
  const f=$('file').files[0];if(!f)return;
  say('upmsg','Sending '+f.name+'...');
  const fd=new FormData();fd.append('file',f);
  try{
    const r=await fetch('/api/library/upload',{method:'POST',headers:{'X-Paddy':'1'},body:fd});
    const t=await r.text();
    if(r.status===401){show(false);return}
    if(!r.ok)say('upmsg',plain(t,r.status),'bad');
    else say('upmsg','Added '+f.name.replace(/\.gcode\.3mf$|\.3mf$/i,'')+' to the library. Open it on the Paddy screen to check it.','ok');
  }catch(e){say('upmsg','The upload stopped. Try again.','bad')}
  $('file').value='';
};
$('go').onclick=async()=>{
  const u=$('link').value.trim();
  if(!u){say('linkmsg','Paste a link first.','warn');return}
  $('go').disabled=true;say('linkmsg','Fetching...');
  try{
    const r=await api('/api/library/fetch',{method:'POST',headers:H,body:JSON.stringify({url:u})});
    say('linkmsg',r.message,r.saved?'ok':'warn');
    if(r.saved)$('link').value='';
  }catch(e){say('linkmsg',e.message,'bad')}
  $('go').disabled=false;
};
start();
