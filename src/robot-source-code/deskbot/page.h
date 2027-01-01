#pragma once
#include <Arduino.h>
// The phone control page. Served by the robot itself; nothing is sent to the internet.
const char PAGE_HTML[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><title>Deskbot</title>
<style>
:root{color-scheme:dark}*{box-sizing:border-box}body{margin:0;font:16px system-ui,sans-serif;background:#14110f;color:#f3ede4;padding:16px;max-width:520px;margin:auto}
h1{font-size:20px;margin:4px 0 12px}h2{font-size:13px;text-transform:uppercase;letter-spacing:.08em;color:#b9ab98;margin:22px 0 8px}
.card{background:#211c18;border-radius:14px;padding:14px}
button,.btn{font:inherit;border:0;border-radius:10px;padding:12px 14px;background:#3a312a;color:inherit;min-height:44px}
button.on{background:#e07a3f;color:#14110f}button:active{transform:scale(.97)}
.row{display:flex;gap:8px;flex-wrap:wrap}.row>*{flex:1 1 auto}
input[type=range]{width:100%;height:36px}textarea{width:100%;font:inherit;border-radius:10px;border:0;padding:10px;background:#14110f;color:inherit}
canvas{width:100%;border-radius:10px;background:#000;display:block;touch-action:none}label{display:block;font-size:13px;color:#b9ab98;margin-top:8px}
[hidden]{display:none!important}#gal{display:grid;grid-template-columns:repeat(auto-fill,minmax(98px,1fr));gap:8px;margin-top:10px;max-height:430px;overflow-y:auto}
#gal button{padding:0 0 6px;font-size:12px;overflow:hidden;background:#14110f;border:2px solid #3a312a}#gal button.on{border-color:#e07a3f;color:inherit}#gal i{display:block;aspect-ratio:4/3;background:#000;margin-bottom:5px}
#status{font-size:13px;color:#b9ab98;min-height:18px}details{margin-top:18px}summary{color:#b9ab98}
</style></head><body>
<h1>🤖 <span id="name">Deskbot</span></h1><div id="status"></div>
<div class="card" id="tocard" hidden><div class="row"><button id="toMe" class="on">This robot</button><button id="toPartner">Their robot</button><button id="toBoth">Both</button></div>
<div id="linkst" style="font-size:13px;color:#b9ab98;margin-top:8px"></div>
<div class="row" style="margin-top:8px"><button id="poke">♥ Send a poke to their robot</button></div></div>

<div id="xshow" hidden><h2>Animations and faces</h2><div class="card">
<div class="row"><button id="tabA" class="on">Animations</button><button id="tabF">Faces</button><button id="lucky">Surprise me</button></div>
<div id="gal"></div><div style="font-size:13px;color:#b9ab98;margin-top:8px">Tap one to play it on the robot. A face stays for a few seconds. To keep a mood, use the Face section below.</div></div></div>

<h2>Send a picture</h2><div class="card">
<canvas id="cv" width="280" height="240"></canvas>
<div class="row" style="margin-top:10px"><label class="btn" style="text-align:center;color:inherit;margin:0">Choose photo<input id="file" type="file" accept="image/*" hidden></label>
<button id="draw">Draw</button><button id="clear">Clear</button><button id="send" class="on">Send</button></div><div id="picst" role="status" style="font-size:15px;min-height:20px;margin-top:8px"></div>
<label>Zoom<input id="zoom" type="range" min="1" max="4" step="0.01" value="1"></label>
<div style="font-size:13px;color:#b9ab98">Drag the picture to position it. In Draw mode, draw with your finger.</div></div>

<div id="xalbum" hidden><h2>Our photos</h2><div class="card"><div id="acount" style="margin-bottom:10px"></div>
<div class="row"><label class="btn on" id="addl" style="text-align:center;margin:0">Add photos<input id="afiles" type="file" accept="image/*" multiple hidden></label><button id="ashow">Show album</button></div>
<div id="apics" style="display:flex;flex-wrap:wrap;gap:6px;margin-top:10px"></div><div id="ast" role="status" style="font-size:15px;min-height:20px;margin-top:8px"></div>
<div style="font-size:13px;color:#b9ab98">You can pick several at once. Each is cropped to fit the robot's wide screen.</div></div></div>

<h2>Say something</h2><div class="card"><textarea id="txt" rows="2" maxlength="160" placeholder="miss you ♥"></textarea>
<div class="row" style="margin-top:8px"><button id="sendtxt" class="on">Show text</button></div></div>

<h2>Face</h2><div class="card"><div class="row" id="moods"></div>
<div class="row" style="margin-top:8px"><button data-mode="eyes">Eyes</button><button data-mode="image">Picture</button><button data-mode="text">Text</button><button data-mode="count">Countdown</button><button data-mode="album" id="albumb" hidden>Our photos</button></div></div>

<h2>Countdown</h2><div class="card"><div class="row"><input id="cdate" type="date" max="2037-12-31" style="font:inherit;border-radius:10px;border:0;padding:10px;background:#14110f;color:inherit"><input id="clabel" maxlength="24" placeholder="until Lisbon" style="font:inherit;border-radius:10px;border:0;padding:10px;background:#14110f;color:inherit;min-width:0"></div>
<div class="row" style="margin-top:8px"><button id="cshow" class="on">Show the countdown</button></div><div id="cnote" style="font-size:13px;color:#b9ab98;margin-top:6px"></div></div>

<h2>Move</h2><div class="card">
<label>Turn<input id="pan" type="range" min="-60" max="60" value="0"></label>
<label>Nod<input id="nod" type="range" min="-25" max="25" value="0"></label>
<div class="row" style="margin-top:8px"><button data-g="yes">Nod yes</button><button data-g="no">Shake no</button><button data-g="hello">Hello</button><button data-g="love">♥ Love</button></div>
<div class="row" style="margin-top:8px"><button id="center">Centre</button><button id="idle">Look around: on</button></div></div>

<div id="xarms" hidden><h2>Arms</h2><div class="card"><div class="row"><button data-a="wave">Wave</button><button data-a="hug">Hug</button><button data-a="cheer">Cheer</button><button data-a="rest">Rest</button></div></div></div>
<div id="xglow" hidden><h2>Base light</h2><div class="card"><div class="row" id="glows"></div></div></div>
<div id="xdrive" hidden><h2>Drive</h2><div class="card"><div class="row" style="align-items:center"><div id="pad" style="width:150px;height:150px;flex:none;border-radius:50%;background:#14110f;position:relative;touch-action:none"><i id="knob" style="position:absolute;width:50px;height:50px;border-radius:50%;background:#e07a3f;left:50px;top:50px;pointer-events:none"></i></div>
<div><label>Spin<input id="spin" type="range" min="-100" max="100" value="0"></label><div id="edge" style="font-size:13px;color:#b9ab98"></div></div></div></div></div>

<details><summary>Calibrate (do once after building)</summary><div class="card" style="margin-top:8px">
<div style="font-size:13px;color:#b9ab98">Press Centre, then nudge the trims until the head faces dead ahead and level. If an axis moves the wrong way, flip it.</div>
<label>Turn trim <span id="ptv"></span><input id="ptrim" type="range" min="-330" max="330" step="5" value="0"></label>
<label>Nod trim <span id="ntv"></span><input id="ntrim" type="range" min="-330" max="330" step="5" value="0"></label>
<div class="row" style="margin-top:8px"><button id="pinv">Flip turn</button><button id="ninv">Flip nod</button></div></div></details>

<details><summary>Quiet hours (sleepy face, no moving, no sound)</summary><div class="card" style="margin-top:8px">
<div class="row"><label style="margin:0">From<input id="qfrom" type="time" value="23:00" style="width:100%;font:inherit;border-radius:10px;border:0;padding:10px;background:#14110f;color:inherit"></label><label style="margin:0">Until<input id="qto" type="time" value="07:30" style="width:100%;font:inherit;border-radius:10px;border:0;padding:10px;background:#14110f;color:inherit"></label></div>
<div class="row" style="margin-top:8px"><button id="qsave" class="on">Save</button><button id="qoff">Turn off</button></div><div id="qnote" style="font-size:13px;color:#b9ab98;margin-top:6px"></div></div></details>

<details><summary>Pair two robots (so they can reach each other from anywhere)</summary><div class="card" style="margin-top:8px">
<div style="font-size:13px;color:#b9ab98">Type the same secret code into both robots. Use something long that nobody could guess: anyone who knows the code could send things to your robots. Leave empty to turn the link off.</div>
<label>Pair code<input id="pcode" style="width:100%;font:inherit;border-radius:10px;border:0;padding:10px;background:#14110f;color:inherit" maxlength="24" autocapitalize="off" autocomplete="off" placeholder="8-24 letters, digits, dashes"></label>
<div class="row" style="margin-top:8px"><button id="pgen">Make a random code</button><button id="psave" class="on">Save</button></div></div></details>

<script>
const $=s=>document.querySelector(s),st=$('#status');let S={},to='me';
const PP=p=>p.replace('/api/','/api/partner/'),P=p=>to==='partner'?PP(p):p;
// send to this robot, their robot, or both (mirror)
async function send(p,d){if(to!=='partner')await post(p,d);if(to!=='me')await post(PP(p),d);}
const hm=v=>{const[a,b]=v.split(':');return a*60+ +b;},mh=m=>String(Math.floor(m/60)).padStart(2,'0')+':'+String(m%60).padStart(2,'0');
async function post(p,d){const b=new URLSearchParams(d||{});try{const r=await fetch(p,{method:'POST',body:b});const j=await r.json();if(r.ok){S=j;sync();st.textContent='';}else st.textContent=j.error||'Failed';}catch(e){st.textContent='Robot not reachable. Same WiFi?';}}
function sync(){$('#xarms').hidden=!S.arms;$('#xglow').hidden=!S.glow;$('#xdrive').hidden=!S.drive;$('#edge').textContent=S.drive?(S.edge?'Edge of the desk ahead: that direction is blocked.':'Hold the pad to drive. Let go to stop.'):'';
$('#tocard').hidden=!S.pair;if(!S.pair)to='me';$('#toMe').classList.toggle('on',to==='me');$('#toPartner').classList.toggle('on',to==='partner');$('#toBoth').classList.toggle('on',to==='both');
 $('#cnote').textContent=S.cdAt>0?(S.timeOk?(S.days===-2?'Countdown over':S.days===0?'Today!':S.days+(S.days===1?' day':' days')+' to go'+(S.cdLabel?' '+S.cdLabel:'')):'Waiting for the robot to fetch the time…'):'';
 $('#qnote').textContent=S.quietFrom>=0&&S.quietFrom!==S.quietTo?'Quiet from '+mh(S.quietFrom)+' until '+mh(S.quietTo)+(S.quiet?'. Quiet now.':'.'):'Quiet hours are off.';
 $('#linkst').textContent=!S.link?'Link: connecting…':S.partnerAgo<0?'Link up. Their robot has not been heard yet.':S.partnerAgo<150?'Link up. Their robot is online.':'Link up. Their robot was last heard '+Math.round(S.partnerAgo/60)+' min ago.';
 if(document.activeElement!==$('#pcode'))$('#pcode').value=S.pair||'';$('#name').textContent=S.name||'Deskbot';document.title=S.name||'Deskbot';
 document.querySelectorAll('[data-mode]').forEach((b,i)=>b.classList.toggle('on',i===S.mode));
 document.querySelectorAll('[data-mood]').forEach(b=>b.classList.toggle('on',b.dataset.mood===S.mood&&S.mode===0));
 $('#albumb').hidden=!S.album;$('#xalbum').hidden=S.album===undefined;$('#acount').textContent=(S.album||0)+(S.album===1?' photo':' photos')+' on the robot'+(S.album?', room for '+(AMAX-S.album)+' more':'')+'.';$('#ashow').disabled=!S.album;$('#ashow').textContent=S.mode===4?'Next photo':'Show album';$('#idle').textContent='Look around: '+(S.idle?'on':'off');$('#ptrim').value=S.panTrim;$('#ntrim').value=S.nodTrim;$('#ptv').textContent=S.panTrim;$('#ntv').textContent=S.nodTrim;}
fetch('/api/shows').then(r=>r.ok?r.json():null).then(j=>{if(!j)return;const A=j.acts.length,all=j.acts.concat(j.faces),pics=j.pics===all.length,rows=Math.ceil(all.length/j.cols);
 const tiles=all.map((n,i)=>{const b=document.createElement('button');if(i<13)b.style.order=1;if(pics){const p=document.createElement('i');p.style.background='#000 url(/gallery.webp?v='+j.tag+') '+i%j.cols/(j.cols-1)*100+'% '+Math.floor(i/j.cols)/(rows-1)*100+'% / '+j.cols*100+'% '+rows*100+'%';b.append(p);}
  b.append(n.replace(/([a-z])([A-Z])/g,'$1 $2'));b.onclick=()=>{tiles.forEach(t=>t.classList.toggle('on',t===b));post('/api/show',{n});};$('#gal').append(b);return b;});
 const tab=f=>{tiles.forEach((t,i)=>t.hidden=(i>=A)!==f);$('#tabA').classList.toggle('on',!f);$('#tabF').classList.toggle('on',f);$('#gal').scrollTop=0;};
 $('#tabA').onclick=()=>tab(false);$('#tabF').onclick=()=>tab(true);tab(false);
 $('#lucky').onclick=()=>{const i=Math.floor(Math.random()*all.length);tab(i>=A);tiles[i].click();$('#gal').scrollTop=tiles[i].offsetTop-$('#gal').offsetTop-60;};$('#xshow').hidden=false;}).catch(()=>{});
['happy','neutral','sleepy','surprised','love','wink','sad'].forEach(m=>{const b=document.createElement('button');b.textContent=m;b.dataset.mood=m;b.onclick=()=>send('/api/mood',{m});$('#moods').append(b);});
document.querySelectorAll('[data-mode]').forEach(b=>b.onclick=()=>post('/api/mode',{m:b.dataset.mode}));
document.querySelectorAll('[data-g]').forEach(b=>b.onclick=()=>send('/api/gesture',{g:b.dataset.g}));
let mt;function move(){clearTimeout(mt);mt=setTimeout(()=>send('/api/move',{pan:$('#pan').value,nod:$('#nod').value}),to==='me'?60:250);}
$('#pan').oninput=move;$('#nod').oninput=move;
$('#center').onclick=()=>{$('#pan').value=0;$('#nod').value=0;move();};
$('#idle').onclick=()=>post('/api/config',{idle:S.idle?0:1});
$('#ptrim').onchange=e=>post('/api/config',{panTrim:e.target.value});$('#ntrim').onchange=e=>post('/api/config',{nodTrim:e.target.value});
$('#pinv').onclick=()=>post('/api/config',{panInv:S.panInv?0:1});$('#ninv').onclick=()=>post('/api/config',{nodInv:S.nodInv?0:1});
$('#sendtxt').onclick=()=>send('/api/text',{t:$('#txt').value});
$('#cshow').onclick=()=>{const v=$('#cdate').value;if(!v){st.textContent='Pick a date first';return;}const[y,mo,d]=v.split('-').map(Number);post('/api/countdown',{at:Math.round(new Date(y,mo-1,d).getTime()/1000),day:Date.UTC(y,mo-1,d)/864e5,label:$('#clabel').value});};
function tzList(){const off=t=>-new Date(t*1000).getTimezoneOffset(),out=[];let t=Math.floor(Date.now()/1000),o=off(t);for(let i=0;i<800&&out.length<6;i++){const t2=t+86400,o2=off(t2);if(o2!==o){let lo=t,hi=t2;while(hi-lo>1){const m=Math.floor((lo+hi)/2);if(off(m)===o)lo=m;else hi=m;}out.push(hi+','+o2);o=o2;}t=t2;}return out.join(';');}
$('#qsave').onclick=()=>post('/api/config',{quietFrom:hm($('#qfrom').value),quietTo:hm($('#qto').value),tz:-new Date().getTimezoneOffset(),tzs:tzList()});$('#qoff').onclick=()=>post('/api/config',{quietFrom:-1,quietTo:-1});
document.querySelectorAll('[data-a]').forEach(b=>b.onclick=async()=>{if(to!=='partner')await post('/api/arms',{g:b.dataset.a});if(to!=='me')await post('/api/partner/gesture',{g:b.dataset.a});});
[['ff9040','Warm'],['ff3070','Pink'],['40a0ff','Blue'],['40ff90','Green'],['ffffff','White'],['000000','Off']].forEach(([c,n])=>{const b=document.createElement('button');b.textContent=n;b.onclick=()=>post('/api/glow',{c});$('#glows').append(b);});
const pad=$('#pad'),knob=$('#knob');let pv=[0,0],held=false,dt=null;
function padSet(e){const r=pad.getBoundingClientRect();let x=(e.clientX-r.left-75)/50,y=(e.clientY-r.top-75)/50;const m=Math.hypot(x,y);if(m>1){x/=m;y/=m;}pv=[x,y];knob.style.left=(50+x*50)+'px';knob.style.top=(50+y*50)+'px';}
function driveTick(){const w=+$('#spin').value/100;if(!held&&!w){clearInterval(dt);dt=null;}fetch('/api/drive',{method:'POST',body:new URLSearchParams({x:pv[0].toFixed(2),f:(-pv[1]).toFixed(2),w:w.toFixed(2)})}).then(r=>r.json()).then(j=>{S.edge=j.edge;$('#edge').textContent=j.edge?'Edge of the desk ahead: that direction is blocked.':'Hold the pad to drive. Let go to stop.';}).catch(()=>{});}
function driveGo(){if(!dt)dt=setInterval(driveTick,150);}
pad.onpointerdown=e=>{held=true;pad.setPointerCapture(e.pointerId);padSet(e);driveGo();};pad.onpointermove=e=>{if(held)padSet(e);};
pad.onpointerup=pad.onpointercancel=()=>{held=false;pv=[0,0];knob.style.left='50px';knob.style.top='50px';};
$('#spin').oninput=driveGo;$('#spin').onchange=()=>{$('#spin').value=0;};
$('#toMe').onclick=()=>{to='me';sync();};$('#toPartner').onclick=()=>{to='partner';sync();};$('#toBoth').onclick=()=>{to='both';sync();};
$('#poke').onclick=()=>post('/api/partner/poke');
$('#pgen').onclick=()=>{const a='abcdefghjkmnpqrstuvwxyz23456789',r=crypto.getRandomValues(new Uint8Array(16));$('#pcode').value=[...r].map((v,i)=>(i&&i%4==0?'-':'')+a[v%a.length]).join('');};
$('#psave').onclick=()=>post('/api/pair',{code:$('#pcode').value});
setInterval(()=>{if(S.pair)fetch('/api/state').then(r=>r.json()).then(j=>{S=j;sync();}).catch(()=>{});},5000);
let CW=280,CH=240,MONO=0;
// picture editor: canvas the size of the robot's screen, photo with drag + zoom, or finger drawing
const cv=$('#cv'),cx=cv.getContext('2d');let img=null,ox=0,oy=0,drawing=false,last=null;
function paint(){if(drawing)return;cx.fillStyle='#000';cx.fillRect(0,0,CW,CH);if(!img)return;const z=+$('#zoom').value,s=Math.max(CW/img.width,CH/img.height)*z,w=img.width*s,h=img.height*s;
 ox=Math.min(0,Math.max(CW-w,ox));oy=Math.min(0,Math.max(CH-h,oy));cx.drawImage(img,ox,oy,w,h);}
$('#file').onchange=e=>{const f=e.target.files[0];if(!f)return;const i=new Image();i.onload=()=>{img=i;drawing=false;$('#draw').classList.remove('on');$('#zoom').value=1;const s=Math.max(CW/i.width,CH/i.height);ox=(CW-i.width*s)/2;oy=(CH-i.height*s)/2;paint();};i.onerror=()=>picSay('This photo could not be opened. Try another one.');picSay('');e.target.value='';i.src=URL.createObjectURL(f);};
$('#zoom').oninput=paint;
$('#draw').onclick=()=>{drawing=!drawing;$('#draw').classList.toggle('on',drawing);};
$('#clear').onclick=()=>{img=null;inked=false;picSay('');cx.fillStyle='#000';cx.fillRect(0,0,CW,CH);};
function pos(e){const r=cv.getBoundingClientRect();return[(e.clientX-r.left)*CW/r.width,(e.clientY-r.top)*CH/r.height];}
cv.onpointerdown=e=>{cv.setPointerCapture(e.pointerId);last=pos(e);};
cv.onpointermove=e=>{if(!last)return;const p=pos(e);if(drawing){inked=true;cx.strokeStyle='#fff';cx.lineWidth=Math.max(2,CH/48);cx.lineCap='round';cx.beginPath();cx.moveTo(last[0],last[1]);cx.lineTo(p[0],p[1]);cx.stroke();}else if(img){ox+=p[0]-last[0];oy+=p[1]-last[1];paint();}last=p;};
cv.onpointerup=cv.onpointercancel=()=>last=null;
function dither(d,W,H){const g=new Float32Array(W*H);for(let i=0;i<W*H;i++)g[i]=.3*d[4*i]+.59*d[4*i+1]+.11*d[4*i+2];for(let y=0;y<H;y++)for(let x=0;x<W;x++){const i=y*W+x,n=g[i]<128?0:255,e=g[i]-n;g[i]=n;if(x+1<W)g[i+1]+=e*7/16;if(y+1<H){if(x)g[i+W-1]+=e*3/16;g[i+W]+=e*5/16;if(x+1<W)g[i+W+1]+=e/16;}d[4*i]=d[4*i+1]=d[4*i+2]=n;}}
async function sendPic(to){let W=CW,H=CH,src=cx;if(to==='partner'){W=140;H=120;const t=document.createElement('canvas');t.width=W;t.height=H;src=t.getContext('2d');src.fillStyle='#000';src.fillRect(0,0,W,H);const k=Math.min(W/CW,H/CH);src.drawImage(cv,(W-CW*k)/2,(H-CH*k)/2,CW*k,CH*k);}
 const im=src.getImageData(0,0,W,H),d=im.data,o=new Uint8Array(W*H*2);if(MONO&&to!=='partner'){dither(d,W,H);cx.putImageData(im,0,0);}
 for(let i=0,j=0;i<d.length;i+=4,j+=2){const v=((d[i]&0xF8)<<8)|((d[i+1]&0xFC)<<3)|(d[i+2]>>3);o[j]=v&255;o[j+1]=v>>8;}
 const fd=new FormData();fd.append('f',new Blob([o]),'face.raw');st.textContent='Sending…';
 try{const r=await fetch(to==='partner'?'/api/partner/image':'/api/image',{method:'POST',body:fd});const j=await r.json();if(r.ok){S=j;sync();}st.textContent=r.ok?'Sent ✓':(j.error||'Failed');return r.ok||(r.status===503?'wait':false);}catch(e){st.textContent='Robot not reachable. Same WiFi?';return false;}}
async function sendWait(to){const end=Date.now()+90000;for(;;){const k=await sendPic(to);if(k!=='wait')return k;if(Date.now()>end)return false;
 picSay('The robot is offline right now. Trying again by itself, keep this page open.');await new Promise(r=>setTimeout(r,4000));}}
// photo album: each photo is cropped to the robot's screen here, sent as a small JPEG and kept on the robot
const AMAX=60,aSay=t=>{$('#ast').textContent=t;};let aBusy=false;
function aCrop(f){return new Promise((ok,no)=>{const i=new Image(),u=URL.createObjectURL(f);i.onerror=()=>{URL.revokeObjectURL(u);no();};i.onload=()=>{const c=document.createElement('canvas');c.width=CW;c.height=CH;const s=Math.max(CW/i.width,CH/i.height),w=i.width*s,h=i.height*s,x=c.getContext('2d');
  x.imageSmoothingQuality='high';x.fillStyle='#000';x.fillRect(0,0,CW,CH);x.drawImage(i,(CW-w)/2,(CH-h)*.35,w,h);URL.revokeObjectURL(u);c.toBlob(b=>b?ok([c,b]):no(),'image/jpeg',.88);};i.src=u;});}   // tall photos: a little above the middle, where faces are
async function aSend(b,n,what){const end=Date.now()+90000;for(;;){let m='The robot did not answer.',again=true;
  try{const fd=new FormData();fd.append('n',n);fd.append('f',b,'photo.jpg');const r=await fetch('/api/album',{method:'POST',body:fd}),j=await r.json();if(r.ok&&j.album>=n){S=j;sync();return '';}m=j.error||'Failed';again=r.status>=500;}catch(e){}
  if(!again||Date.now()>end)return m;aSay(what+': '+m+' Trying again, keep this page open.');await new Promise(r=>setTimeout(r,4000));}}   // the same number again, so a photo never lands twice
$('#afiles').onchange=async e=>{const fs=[...e.target.files];e.target.value='';if(!fs.length||aBusy)return;aBusy=true;$('#afiles').disabled=true;$('#addl').style.opacity=.5;$('#apics').textContent='';let good=0,skip=0,bad='';
 try{const q=await fetch('/api/state'),j=await q.json();if(!q.ok)bad=j.error||'Robot not reachable.';else{S=j;sync();}}catch(x){bad='Robot not reachable.';}
 for(let i=0;i<fs.length&&!bad;i++){const what='Photo '+(i+1)+' of '+fs.length;if(S.album>=AMAX){bad='The album is full ('+AMAX+' photos).';break;}aSay(what+': sending…');let c,b;try{[c,b]=await aCrop(fs[i]);}catch(x){skip++;continue;}
  c.style.cssText='width:96px;height:72px;border-radius:8px;opacity:.4';$('#apics').append(c);bad=await aSend(b,S.album+1,what);if(bad)c.remove();else{c.style.opacity=1;good++;}}
 aBusy=false;$('#afiles').disabled=false;$('#addl').style.opacity=1;aSay((good?good+(good===1?' photo':' photos')+' added ✓ ':'')+(skip?skip+' could not be opened. ':'')+bad);};
$('#ashow').onclick=()=>post('/api/mode',{m:'album'});
let inked=false;function picSay(t){$('#picst').textContent=t;}
$('#send').onclick=async()=>{const b=$('#send');if(b.disabled)return;if(!img&&!inked){picSay('First tap Choose photo, or tap Draw and draw something.');return;}
 const t0=Date.now(),tick=()=>{b.textContent='Sending… '+Math.round((Date.now()-t0)/1000)+'s';};b.disabled=true;tick();picSay('This can take about 10 seconds. Keep this page open.');const iv=setInterval(tick,500);let ok=true;
 try{if(to!=='me')ok=await sendWait('partner');if(ok&&to!=='partner')ok=await sendWait('me');}catch(e){ok=false;st.textContent='Could not send it. Try again.';}
 clearInterval(iv);b.disabled=false;b.textContent='Send';picSay(ok?'Sent ✓ Look at the robot.':st.textContent);};
cx.fillStyle='#000';cx.fillRect(0,0,280,240);fetch('/api/state').then(r=>r.json()).then(j=>{S=j;if(S.w){CW=S.w;CH=S.h;MONO=S.mono;cv.width=CW;cv.height=CH;cx.fillStyle='#000';cx.fillRect(0,0,CW,CH);if(S.nodUp){$('#nod').max=S.nodUp;$('#nod').min=-S.nodDown;}}
 if(S.tz!==undefined&&(S.tz!==-new Date().getTimezoneOffset()||S.tzs!==tzList()))post('/api/config',{tz:-new Date().getTimezoneOffset(),tzs:tzList()});
 if(S.quietFrom>=0){$('#qfrom').value=mh(S.quietFrom);$('#qto').value=mh(S.quietTo);}if(S.cdLabel)$('#clabel').value=S.cdLabel;if(S.cdDay>0){const d=new Date(S.cdDay*864e5);$('#cdate').value=d.getUTCFullYear()+'-'+String(d.getUTCMonth()+1).padStart(2,'0')+'-'+String(d.getUTCDate()).padStart(2,'0');}else if(S.cdAt>0){const d=new Date(S.cdAt*1000);$('#cdate').value=d.getFullYear()+'-'+String(d.getMonth()+1).padStart(2,'0')+'-'+String(d.getDate()).padStart(2,'0');}
 sync();$('#pan').value=S.pan;$('#nod').value=S.nod;});
</script></body></html>)HTML";
