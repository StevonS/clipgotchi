// ============================================================================
//  Clipgotchi — the device page (served at 192.168.4.1 while WiFi is on)
//  Tabs: Clips, Settings, Character, Device. It talks to the /api/... handlers
//  in Clipgotchi.ino. Kept in a header: the Arduino IDE scans the .ino for
//  functions and can mistake JavaScript for C++.
// ============================================================================
#pragma once
#include <Arduino.h>

const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><title>Clipgotchi</title>
<style>*{box-sizing:border-box}body{font:16px system-ui,sans-serif;max-width:600px;margin:auto;padding:12px 14px 40px;background:#10131a;color:#f0f2f8}
h1{font-size:22px;margin:0}h2{font-size:17px;margin:0 0 10px}.card{background:#222838;padding:14px;border-radius:12px;margin:12px 0}
input,button,select{font-size:16px;min-height:44px;max-width:100%}input:not([type=checkbox]):not([type=range]):not([type=color]),select{background:#10131a;color:#f0f2f8;border:1px solid #3a4258;border-radius:8px;padding:0 10px;width:100%}
button{background:#3ddc97;border:0;border-radius:8px;padding:0 16px;color:#10131a;cursor:pointer;font-weight:600}button:disabled{opacity:.45}
button.alt{background:#3a4258;color:#f0f2f8}button.bad{background:#ff5a5a;color:#fff}button.sm{min-height:36px;padding:0 12px;font-size:14px}
a{color:#3ddc97}small,.dim{color:#8a93a8}input[type=checkbox]{width:22px;height:22px;min-height:0;vertical-align:middle;accent-color:#3ddc97}header{display:flex;align-items:center;gap:10px;margin:4px 0 10px}header canvas{width:40px;height:40px;image-rendering:pixelated}
#bat{margin-left:auto;font-size:14px;color:#8a93a8}
nav{display:flex;gap:6px;position:sticky;top:0;background:#10131a;padding:6px 0;z-index:5}nav button{flex:1;background:#222838;color:#f0f2f8;font-weight:500;padding:0 4px}nav button.on{background:#3ddc97;color:#10131a}
.tab{display:none}.tab.on{display:block}
.row{display:flex;align-items:center;gap:10px;padding:9px 0;border-bottom:1px solid #2a3040}.row:last-child{border:0}.row>label{flex:1}.row select,.row input[type=range]{width:55%;flex:none}
.g2{display:grid;grid-template-columns:1fr 1fr;gap:10px}.g2 label{display:flex;flex-direction:column;gap:4px;font-size:14px;color:#8a93a8}
.q{display:flex;gap:10px;align-items:center;padding:8px 0;border-bottom:1px solid #2a3040}.q canvas{width:96px;height:48px;background:#000;border-radius:4px;flex:none;image-rendering:pixelated}
.q .m{flex:1;min-width:0}.q input{min-height:36px;font-size:15px}.q .s{font-size:13px;color:#8a93a8;margin-top:3px}.q .s.ok{color:#3ddc97}.q .s.err{color:#ff8080}
.clip{display:flex;align-items:center;gap:10px;padding:8px 0;border-bottom:1px solid #2a3040}.clip img{width:80px;height:40px;border-radius:4px;background:#000;flex:none;object-fit:cover}.clip .t{flex:1;min-width:0;overflow-wrap:anywhere}
.star{background:none;color:#8a93a8;font-size:24px;padding:0 6px;min-height:40px;font-weight:400}.star.on{color:#ffcf5a}
.grp{margin:16px 0 4px;font-size:13px;text-transform:uppercase;letter-spacing:.06em;color:#3ddc97}.grp:first-child{margin-top:0}.help{font-size:13px;color:#8a93a8;margin:-4px 0 6px}
.row input[type=text]{width:55%;flex:none;min-height:40px}
progress{width:100%;height:10px}.bar{height:10px;background:#10131a;border-radius:5px;overflow:hidden}.bar i{display:block;height:100%;background:#3ddc97}
#grid{width:100%;max-width:400px;aspect-ratio:1;display:block;margin:8px auto;touch-action:none;border-radius:6px;cursor:crosshair}
.pal{display:flex;flex-wrap:wrap;gap:6px;margin:8px 0}.pal button{min-height:38px;padding:0 10px;font-size:13px;background:#3a4258;color:#f0f2f8;font-weight:500;display:flex;align-items:center;gap:6px}
.pal button.on{outline:3px solid #ffcf5a}.pal i{width:16px;height:16px;border-radius:3px;border:1px solid #0006;display:inline-block}
.moods{display:flex;gap:6px;flex-wrap:wrap}.moods button{min-height:36px;font-size:14px;background:#3a4258;color:#f0f2f8;font-weight:500}.moods button.on{background:#ffcf5a;color:#10131a}
.cols{display:grid;grid-template-columns:repeat(5,1fr);gap:6px;font-size:12px;color:#8a93a8}.cols label{display:flex;flex-direction:column;align-items:center;gap:3px}.cols input{width:100%;height:36px;border:0;background:none;padding:0}
.prev{display:flex;gap:8px;justify-content:space-between}.prev div{text-align:center;font-size:12px;color:#8a93a8}.prev canvas{width:64px;height:64px;image-rendering:pixelated;background:#10131a;border-radius:6px;display:block}
#toast{position:fixed;left:50%;bottom:16px;transform:translateX(-50%);background:#f0f2f8;color:#10131a;padding:10px 16px;border-radius:10px;font-size:15px;display:none;z-index:9;max-width:90%}
</style></head><body>
<header><canvas id=hpet width=16 height=16></canvas><h1>Clipgotchi</h1><span id=bat></span></header>
<nav><button data-t=clips class=on>Clips</button><button data-t=settings>Settings</button><button data-t=pet>Character</button><button data-t=device>Device</button></nav>

<div class="tab on" id=t-clips>
<section class=card><h2>Add videos</h2>
<input type=file id=vids accept="video/*" multiple>
<p><small>Pick one or several. Each is converted on this phone or computer, then sent to the player. On an iPhone, if you can't pick a video, open <b>http://192.168.4.1</b> in Safari instead.</small></p>
<div class=g2><label>Frame rate<select id=fps><option>12<option selected>15<option>20<option>24</select></label>
<label>Fit<select id=fit><option value=crop>Fill and crop<option value=box>Show bars</select></label></div>
<div id=queue></div>
<p><button id=go hidden>Convert and upload</button></p>
<p id=st class=dim></p><progress id=pr max=1 value=0 hidden></progress>
</section>
<section class=card><h2>On the player <small id=ccount></small></h2><div id=clips><small>Loading...</small></div></section>
<section class=card><h2>Already converted?</h2>
<input type=file id=tclp accept=.tclp multiple> <button id=tgo class=alt>Upload .tclp files</button><p id=tst class=dim></p></section>
</div>

<div class=tab id=t-settings>
<section class=card><h2>Settings</h2><div id=sets></div>
<p><button id=snd class=alt>Play a sound test</button></p>
<p><small>Changes are saved on the player straight away.</small></p></section>
</div>

<div class=tab id=t-pet>
<section class=card><h2>Make a character</h2>
<div class=g2><label>Start from<select id=from></select></label><label>Name<input id=pname maxlength=12 value=Buddy></label></div>
<div class=pal id=pal></div>
<canvas id=grid width=320 height=320></canvas>
<p><small>Draw the face with <b>Eye white</b> and <b>Pupil</b> in the two rows marked <b>eyes</b>, and the mouth on the row marked <b>mouth</b>. The other faces are made from your drawing; pick one below to touch it up.</small></p>
<div class=moods id=moods></div>
<p><button id=autoov class="alt sm">Redo the faces automatically</button> <button id=clr class="alt sm">Clear</button></p>
<h2>Colours</h2><div class=cols id=cols></div>
<h2 style="margin-top:14px">Preview</h2><div class=prev id=prev></div>
<p><label><input type=checkbox id=use checked> Use it on the player now</label></p>
<p><button id=psave>Save to player</button> <button id=pdel class=bad hidden>Remove custom</button></p><p id=pst class=dim></p>
</section></div>

<div class=tab id=t-device>
<section class=card><h2>Device</h2>
<div class=row><label>Battery</label><span id=d-bat></span></div>
<div class=row><label>Storage</label><span id=d-sd></span></div>
<div class=bar><i id=d-sdbar style="width:0"></i></div>
<div class=row><label>Pet</label><span id=d-pet></span></div>
<div class=row><label>Clock</label><span id=d-clock></span></div>
<div class=row><label>Firmware</label><span id=d-ver></span></div>
<p><button id=fin class=alt>Finish (turn off WiFi)</button></p></section>
<section class=card id=btcard hidden><h2>Battery tests</h2>
<p><small>Runs from Settings › Battery test on the player. Each line is one test: green is battery %, the dashed line is volts.</small></p>
<div id=btlist></div></section>
<section class=card><h2>Home WiFi, for online updates</h2>
<p id=hw-off hidden><small>Online updates aren't set up in this player's firmware. The other ways to update still work.</small></p>
<div id=hw-on>
<p><small>Saved here, the player can join your home WiFi to fetch new versions: <b>Settings › Update online</b>. Updates only come from the maker's GitHub, over a checked secure connection.</small></p>
<p id=hw-cur class=dim></p>
<div class=g2><label>Network<select id=hw-list><option value="">Tap Find networks</option></select></label><label>Or type its name<input id=hw-ssid maxlength=32 autocomplete=off></label></div>
<p><label class=dim style="display:flex;flex-direction:column;gap:4px;font-size:14px">Password<input id=hw-pass type=password maxlength=63 autocomplete=off></label></p>
<p><button id=hw-scan class=alt>Find networks</button> <button id=hw-save>Save</button> <button id=hw-forget class="alt sm" hidden>Forget</button></p>
<p id=hw-st class=dim></p></div></section>
<section class=card><h2>WiFi password</h2>
<p><small>The password for the player's own network. 8 to 32 characters. It's shown on the player's WiFi screen, and is used from the next time WiFi upload starts.</small></p>
<input id=wpass maxlength=32 autocomplete=off> <p><button id=wsave class=alt>Save password</button> <span id=wst class=dim></span></p></section>
<section class=card><h2>Start over</h2>
<p><button id=erase class=bad>Erase all clips</button> <button id=rsets class=alt>Reset settings</button></p>
<p><small>Reset settings keeps your pet, clips, custom character and WiFi password.</small></p><p id=est class=dim></p></section>
<section class=card><h2>Firmware update</h2>
<p><small>Only use this if you were sent a Clipgotchi update file (a <b>.bin</b>). Keep the player on or plugged in until it restarts. If anything goes wrong, the old firmware stays installed and your clips are kept.</small></p>
<input type=file id=fw accept=.bin> <button id=fwgo class=alt>Install update</button>
<p id=fwst class=dim></p><progress id=fwpr max=1 value=0 hidden></progress></section>
</div>
<div id=toast></div>

<script>
{
const $=id=>document.getElementById(id),W=160,H=80,RATE=8000,MAXLEN=60;
let state=null,soundInfo='';
const toast=t=>{const e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(toast.t);toast.t=setTimeout(()=>e.style.display='none',2600)};
const post=(url,data)=>fetch(url,{method:'POST',body:data}).then(async r=>{const t=await r.text();if(!r.ok)throw new Error(t||('error '+r.status));return t});
const form=o=>{const f=new URLSearchParams();for(const k in o)f.append(k,o[k]);return f};

// ---------------------------------------------------------------- tabs
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>{
  document.querySelectorAll('nav button').forEach(x=>x.classList.toggle('on',x==b));
  document.querySelectorAll('.tab').forEach(t=>t.classList.toggle('on',t.id=='t-'+b.dataset.t));
  if(b.dataset.t=='pet')redraw();
});

// ---------------------------------------------------------------- pets
const FIXED={k:'#1b1f2a',w:'#ffffff',e:'#000000',c:'#f7a1c4'};
function petRow(p,r,mood,blink){
  const closed=blink||mood=='sleep';
  if(r==6||r==7){const i=r-6;if(closed)return p.ov[i];if(mood=='happy')return p.ov[2+i]}
  if(r==9||r==10){const i=r-9;if(mood=='happy')return p.ov[4+i];if(mood=='sad')return p.ov[6+i];if(mood=='sleep')return p.ov[8+i]}
  return p.rows[r];
}
function pcol(p,ch){const c=p.colours;return FIXED[ch]||{b:c[0],l:c[1],a:c[2],g:c[3],m:c[4]}[ch]}
function drawPet(g,p,mood,blink,s,x=0,y=0){
  for(let r=0;r<16;r++){const row=petRow(p,r,mood,blink);for(let c=0;c<16;c++){const ch=row[c];if(ch=='.')continue;g.fillStyle=pcol(p,ch);g.fillRect(x+c*s,y+r*s,s,s)}}
}
const hex=c=>'#'+c.replace('#','');

// ---------------------------------------------------------------- state
async function load(){
  try{state=await fetch('/api/state',{cache:'no-store'}).then(r=>r.json())}catch(e){toast('Could not reach the player');return}
  state.pets.forEach(p=>p.colours=p.colours.map(hex));
  const b=state.battery,bt=b.usb?'USB':b.full?'Full':(b.charging?'⚡ ':'')+b.pct+'%';$('bat').textContent=bt;
  $('d-bat').textContent=b.usb?'On USB power':b.full?'Plugged in, full':(b.charging?'Charging, ':'')+b.pct+'%  ('+(b.mv/1000).toFixed(2)+' V)';
  if(state.sd){const t=state.sd.total,u=state.sd.used;$('d-sd').textContent=((t-u)/1e9).toFixed(1)+' GB free of '+(t/1e9).toFixed(1)+' GB';$('d-sdbar').style.width=(100*u/t).toFixed(1)+'%'}
  else $('d-sd').textContent='No SD card';
  const pt=state.pet;$('d-pet').textContent='Level '+pt.level+', fun '+pt.fun+'%, '+pt.watched+' clips watched';
  $('d-ver').textContent='v'+state.version;
  $('d-clock').textContent=state.clockSet?'Set from this phone':'Not set';
  if(document.activeElement!=$('wpass'))$('wpass').value=state.wifiPass||'';
  $('hw-off').hidden=!!state.onlineUpdates;$('hw-on').hidden=!state.onlineUpdates;
  $('hw-cur').textContent=state.homeSsid?'Saved network: '+state.homeSsid:'No home WiFi saved yet.';$('hw-forget').hidden=!state.homeSsid;
  const hp=$('hpet').getContext('2d');hp.clearRect(0,0,16,16);drawPet(hp,state.pets[state.settings.chr]||state.pets[0],'ok',false,1);
  showClips();showSettings();petSources();
  $('pdel').hidden=!state.hasCustom;
}

// ---------------------------------------------------------------- clips on the player
// Thumbnails, fetched one at a time (the player answers one request at a time) and kept.
const thumbs={};let thumbQ=Promise.resolve();
function thumb1(im,url){
  if(thumbs[url]){im.src=thumbs[url];return}
  im.style.visibility='hidden';
  thumbQ=thumbQ.then(()=>fetch(url).then(r=>{if(!r.ok)throw 0;return r.blob()}).then(b=>{thumbs[url]=URL.createObjectURL(b);im.src=thumbs[url];im.style.visibility=''}).catch(()=>{}));
}
function showClips(){
  const box=$('clips');box.innerHTML='';
  const nf=state.clips.filter(c=>c.fav).length;$('ccount').textContent='('+state.clips.length+(nf?', '+nf+' starred':'')+')';
  if(!state.clips.length){box.innerHTML='<small>No clips yet.</small>';return}
  for(const c of state.clips){
    const d=document.createElement('div');d.className='clip';
    const im=document.createElement('img');im.alt='';thumb1(im,'/api/thumb?f='+encodeURIComponent(c.file)+'&k='+c.kb);
    const s=document.createElement('span');s.className='t';s.textContent=c.title+' ';const k=document.createElement('small');k.textContent=c.kb+' KB';s.append(k);
    const st=document.createElement('button');st.className='star'+(c.fav?' on':'');st.textContent=c.fav?'★':'☆';st.title=c.fav?'Unstar':'Star';
    st.onclick=async()=>{try{toast(await post('/api/fav',form({f:c.file,on:c.fav?0:1})));c.fav=!c.fav;st.className='star'+(c.fav?' on':'');st.textContent=c.fav?'★':'☆'}catch(e){toast(e.message)}};
    const del=document.createElement('button');del.className='bad sm';del.textContent='Delete';
    del.onclick=async()=>{if(!confirm('Delete "'+c.title+'"?'))return;try{toast(await post('/delete',form({f:c.file})))}catch(e){toast(e.message)}load()};
    d.append(im,s,st,del);box.append(d);
  }
}
$('tgo').onclick=async()=>{
  const fs=[...$('tclp').files];if(!fs.length){$('tst').textContent='Choose .tclp files first.';return}
  $('tgo').disabled=true;let ok=0;
  for(const [i,f] of fs.entries()){
    $('tst').textContent='Sending '+(i+1)+' of '+fs.length+': '+f.name;
    const fd=new FormData();fd.append('f',f,f.name);
    try{await post('/upload',fd);ok++}catch(e){toast(f.name+': '+e.message)}
  }
  $('tst').textContent='Uploaded '+ok+' of '+fs.length+'.';$('tgo').disabled=false;$('tclp').value='';load();
};

// ---------------------------------------------------------------- video queue
// Each video: a row with a preview and an editable title. Converted one at a time.
let queue=[];
const msg=t=>$('st').textContent=t;
function seek(v,t){return new Promise(r=>{const d=()=>{v.removeEventListener('seeked',d);r()};v.addEventListener('seeked',d);v.currentTime=Math.min(t,Math.max(0,v.duration-0.05))})}
function draw(g,v){
  g.fillStyle='#000';g.fillRect(0,0,W,H);
  const vw=v.videoWidth,vh=v.videoHeight,s=$('fit').value=='crop'?Math.max(W/vw,H/vh):Math.min(W/vw,H/vh),w=vw*s,h=vh*s;
  g.imageSmoothingQuality='high';g.drawImage(v,(W-w)/2,(H-h)/2,w,h);
}
function openVideo(url){
  const v=document.createElement('video');v.muted=true;v.playsInline=true;v.preload='auto';v.src=url;
  return new Promise((ok,no)=>{v.onloadeddata=()=>ok(v);v.onerror=()=>no(new Error('cannot open'))}).then(async v=>{await v.play().catch(()=>{});v.pause();return v});
}
async function thumb(q){
  try{const v=await openVideo(q.url);q.dur=v.duration;await seek(v,Math.min(0.5,v.duration/2));draw(q.cv.getContext('2d'),v);v.removeAttribute('src');v.load();
    q.st.textContent=q.dur.toFixed(1)+' s'+(q.dur>MAXLEN?', only the first '+MAXLEN+' s are used':'');q.ok=true}
  catch(e){q.st.textContent='This browser cannot open this video. Try an MP4.';q.st.className='s err';q.ok=false}
}
$('vids').onchange=async()=>{
  for(const f of $('vids').files){
    const q={file:f,url:URL.createObjectURL(f),done:false};
    const row=document.createElement('div');row.className='q';
    q.cv=document.createElement('canvas');q.cv.width=W;q.cv.height=H;
    const m=document.createElement('div');m.className='m';
    q.title=document.createElement('input');q.title.maxLength=40;q.title.value=f.name.replace(/\.[^.]+$/,'').replace(/[_-]+/g,' ').slice(0,40);
    q.st=document.createElement('div');q.st.className='s';q.st.textContent='Opening...';
    const x=document.createElement('button');x.className='alt sm';x.textContent='✕';x.title='Remove';
    x.onclick=()=>{if($('go').disabled)return;queue=queue.filter(z=>z!=q);row.remove();URL.revokeObjectURL(q.url);updGo()};
    m.append(q.title,q.st);row.append(q.cv,m,x);$('queue').append(row);q.row=row;queue.push(q);
  }
  $('vids').value='';updGo();
  for(const q of queue)if(q.ok===undefined)await thumb(q);
  updGo();
};
$('fit').onchange=async()=>{for(const q of queue)if(q.ok&&!q.done){const v=await openVideo(q.url);await seek(v,Math.min(0.5,v.duration/2));draw(q.cv.getContext('2d'),v);v.removeAttribute('src');v.load()}};
function updGo(){const n=queue.filter(q=>q.ok&&!q.done).length;$('go').hidden=!n;$('go').textContent=n>1?'Convert and upload all '+n:'Convert and upload'}

// Sound, two ways:
//  1. decode the file directly (fast);
//  2. if the browser can't, play the video once and record its sound as it plays.
// Either way the samples are then shaped here (mono, 8 kHz, cut rumble, level the
// volume), the same on every browser.
function decode(buf){
  const AC=window.AudioContext||window.webkitAudioContext,ac=new AC();
  return new Promise((ok,no)=>{const p=ac.decodeAudioData(buf,ok,no);if(p&&p.then)p.then(ok,no)}).finally(()=>{if(ac.close)ac.close()});
}
function shape(chs,len,sr,start,dur){
  const want=Math.floor(dur*RATE),step=sr/RATE,out=new Float32Array(want),a=Math.exp(-2*Math.PI*250/RATE);
  let raw=0;for(const ch of chs)for(let j=0;j<Math.min(len,Math.floor((start+dur)*sr));j+=7)raw=Math.max(raw,Math.abs(ch[j]));
  soundInfo+=', loudest '+raw.toFixed(3);
  let pin=0,pout=0;
  for(let i=0;i<want;i++){
    const s0=Math.floor(start*sr+i*step),s1=Math.min(len,Math.floor(start*sr+(i+1)*step));
    let v=0,n=0;
    for(let j=s0;j<s1;j++){for(const ch of chs)v+=ch[j];n+=chs.length}
    v=n?v/n:0;
    const y=a*(pout+v-pin);pin=v;pout=y;out[i]=y;           // high-pass: tiny speakers can't do bass
  }
  const mags=Array.from(out,Math.abs).sort((x,y)=>x-y),ref=Math.max(mags[Math.floor(mags.length*0.995)]||0,1e-4);
  const k=0.9/ref,u=new Uint8Array(want);
  for(let i=0;i<want;i++){const v=Math.tanh(out[i]*k)*127;u[i]=Math.max(0,Math.min(255,Math.round(128+v)))}
  return u;
}
async function audio(buf,start,dur){
  const d=await decode(buf),chs=[];
  for(let c=0;c<Math.min(2,d.numberOfChannels);c++)chs.push(d.getChannelData(c));
  soundInfo=d.sampleRate+' Hz, '+d.numberOfChannels+' ch, '+d.duration.toFixed(1)+' s';
  return shape(chs,d.length,d.sampleRate,start,dur);
}
// The recorder: one hidden player wired through a muted audio graph. Phones only let
// a page play sound right after a tap, so the Convert tap "unlocks" it; after that the
// same player is reused for every video in the queue, with nothing else running while
// it records. A short or empty recording is retried once.
let rc=null;
function recorderUnlock(url){
  const AC=window.AudioContext||window.webkitAudioContext;if(!AC)return;
  if(!rc){
    const ctx=new AC(),el=document.createElement('video');el.playsInline=true;el.preload='auto';
    const src=ctx.createMediaElementSource(el),sp=ctx.createScriptProcessor(4096,2,2),mute=ctx.createGain();
    mute.gain.value=0;src.connect(sp);sp.connect(mute);mute.connect(ctx.destination);
    rc={ctx,el,L:[],R:[],on:false};
    sp.onaudioprocess=e=>{if(!rc.on)return;const ib=e.inputBuffer;rc.L.push(new Float32Array(ib.getChannelData(0)));rc.R.push(new Float32Array(ib.getChannelData(ib.numberOfChannels>1?1:0)))};
  }
  rc.el.muted=false;rc.el.volume=1;rc.el.src=url;
  const p=rc.el.play();if(rc.ctx.resume)rc.ctx.resume();      // inside the tap
  if(p&&p.then)p.then(()=>rc.el.pause()).catch(()=>{});
}
async function record(url,dur,show){
  if(!rc)throw new Error('this browser cannot record sound');
  const el=rc.el;if(el.src!=url){el.src=url;await new Promise(r=>{el.onloadeddata=r;setTimeout(r,3000)})}
  const once=async()=>{
    rc.L=[];rc.R=[];el.currentTime=0;await el.play();rc.on=true;
    let last=-1,moved=performance.now();
    while(true){
      await new Promise(r=>setTimeout(r,100));
      const t=el.currentTime;if(t!=last){last=t;moved=performance.now()}
      show(t);
      if(t>=dur||el.ended)break;
      if(performance.now()-moved>4000){rc.on=false;el.pause();throw new Error('playback stalled')}
    }
    rc.on=false;el.pause();
    const n=rc.L.reduce((t,b)=>t+b.length,0),l=new Float32Array(n),r=new Float32Array(n);let o=0;
    for(let i=0;i<rc.L.length;i++){l.set(rc.L[i],o);r.set(rc.R[i],o);o+=rc.L[i].length}
    return{chs:[l,r],len:n,sr:rc.ctx.sampleRate};
  };
  const good=c=>{if(c.len<c.sr*dur*0.8)return false;let loud=0;for(let j=0;j<c.len;j+=13)if(Math.abs(c.chs[0][j])>0.003)loud++;return loud>c.len/13/100};
  let c=null;
  try{c=await once()}catch(e){c=null}
  if(!c||!good(c)){await new Promise(r=>setTimeout(r,200));try{c=await once()}catch(e){if(!c)throw e}}
  return c;
}
function text40(s){const b=new Uint8Array(40);for(let i=0;i<Math.min(40,s.length);i++){const c=s.charCodeAt(i);b[i]=c>=32&&c<127?c:63}return b}
function pack(frames,a,fps,title,ref){
  const h=new ArrayBuffer(128),v=new DataView(h);
  [84,67,76,80].forEach((c,i)=>v.setUint8(i,c));
  v.setUint8(4,1);v.setUint8(5,fps);v.setUint16(6,W,true);v.setUint16(8,H,true);
  v.setUint32(10,frames.length,true);v.setUint32(14,RATE,true);v.setUint32(18,a.length,true);
  new Uint8Array(h,22,40).set(text40(title));new Uint8Array(h,62,40).set(text40(ref));
  const parts=[h,a];
  for(const f of frames){const l=new ArrayBuffer(4);new DataView(l).setUint32(0,f.length,true);parts.push(l,f)}
  return new Blob(parts);
}
const slug=s=>(s||'').replace(/[^A-Za-z0-9 _()-]+/g,'').trim().replace(/\s+/g,'_').slice(0,50)||'clip';
function uniqueName(t,taken){let b=slug(t),n=b+'.tclp',i=2;while(taken.has(n.toLowerCase()))n=b+'_'+(i++)+'.tclp';taken.add(n.toLowerCase());return n}
const silent=a=>{let loud=0;for(const v of a)if(Math.abs(v-128)>4)loud++;return loud<a.length/100};

$('go').onclick=()=>{                                  // not async: the recorder must be unlocked inside the tap
  const todo=queue.filter(q=>q.ok&&!q.done);if(!todo.length)return;
  try{recorderUnlock(todo[0].url)}catch(e){}
  runQueue(todo);
};
async function runQueue(todo){
  $('go').disabled=true;$('vids').disabled=true;$('pr').hidden=false;
  const taken=new Set((state?state.clips:[]).map(c=>c.file.toLowerCase()));
  const fps=+$('fps').value;let ok=0;
  for(const [qi,q] of todo.entries()){
    const pre=(todo.length>1?'Video '+(qi+1)+' of '+todo.length+': ':''),set=(t,cls)=>{q.st.textContent=t;q.st.className='s'+(cls?' '+cls:'');msg(pre+t)};
    const part=(p)=>$('pr').value=(qi+p)/todo.length;
    q.row.scrollIntoView({block:'nearest'});
    try{
      const n=Math.max(1,Math.floor(Math.min(MAXLEN,q.dur)*fps)),dur=n/fps;
      // 1. sound
      let a=null,note='';soundInfo='';
      set('Reading the sound...');
      try{a=await audio(await q.file.arrayBuffer(),0,dur);if(silent(a))a=null}catch(e){a=null}
      if(!a){
        try{const c=await record(q.url,dur,t=>{set('Recording the sound: '+t.toFixed(1)+' of '+dur.toFixed(1)+' s');part(0.3*Math.min(1,t/dur))});
          soundInfo='recorded while playing, '+c.sr+' Hz, '+(c.len/c.sr).toFixed(1)+' s';a=shape(c.chs,c.len,c.sr,0,dur);if(silent(a))note='no sound came through ('+soundInfo+')'}
        catch(e){a=null;note='no sound: '+(e&&e.message||e)}
      }
      if(!a)a=new Uint8Array(Math.floor(dur*RATE)).fill(128);
      // 2. pictures
      const v=await openVideo(q.url),c=document.createElement('canvas');c.width=W;c.height=H;
      const g=c.getContext('2d'),pg=q.cv.getContext('2d'),frames=[];
      for(let i=0;i<n;i++){
        await seek(v,i/fps);draw(g,v);
        const b=await new Promise(r=>c.toBlob(r,'image/jpeg',0.7));
        frames.push(new Uint8Array(await b.arrayBuffer()));
        part(0.3+0.6*i/n);
        if(i%5==0){set('Frame '+(i+1)+' of '+n);pg.drawImage(c,0,0)}
      }
      v.removeAttribute('src');v.load();
      // 3. send
      const blob=pack(frames,a,fps,q.title.value||'clip',''),name=uniqueName(q.title.value,taken);
      set('Sending '+Math.round(blob.size/1024)+' KB...');part(0.95);
      const fd=new FormData();fd.append('f',blob,name);
      await post('/upload',fd);
      q.done=true;ok++;q.title.disabled=true;set('Added'+(note?', but '+note:''),note?'err':'ok');
    }catch(e){set('Failed: '+(e&&e.message||e),'err')}
  }
  $('pr').hidden=true;$('go').disabled=false;$('vids').disabled=false;updGo();
  msg(todo.length>1?'Done: '+ok+' of '+todo.length+' added.':(ok?'Done.':''));
  load();
}

// ---------------------------------------------------------------- settings
// [key, label, kind, options or range, help]
const VOLS=Array.from({length:10},(_,i)=>String(i+1));
const SETS=()=>{const o=state.options;return[
  ['Pet',[['chr','Character','select',state.pets.map((p,i)=>i==state.customIndex?p.name+' (custom)':p.name)],
          ['petName','Name','text',null,'Shown on the home screen. Leave empty to use the character\'s name.'],
          ['petOn','Pet','toggle',null,'Off: a plain clip player with no pet, hearts or levels.'],
          ['difficulty','Pet needs','select',o.difficulty,'How fast it gets bored: Relaxed is half as fast, Needy twice as fast.']]],
  ['Sound',[['volume','Volume','range',[0,state.settings.maxVol]],['maxVol','Max volume','range',[1,10],'The volume can never go above this.'],
          ['wakeVol','Wake volume','select',['Keep the last volume',...VOLS]],['crush','8-bit sound','toggle'],['beeps','Beeps','toggle']]],
  ['Screen',[['quality','Quality','select',o.quality],['tint','Tint','select',o.tint],['flip','Flip screen','toggle',null,'Turns the picture upside down.'],
          ['listView','Clip list','select',o.listView,'Previews shows a picture of each clip.'],['clock','Clock','select',o.clock,'Set from this phone each time the page opens.']]],
  ['Playback',[['order','Play order','select',o.order],['favOnly','Stars only','toggle',null,'Random, auto-next and shuffle only pick starred clips.'],
          ['autoNext','Auto-next','toggle'],['loopClip','Loop clip','toggle',null,'Repeats a clip until you press NEXT.'],
          ['showTitle','Show title','toggle',null,'The caption at the start of each clip.'],
          ['lock','Button lock','toggle',null,'Buttons lock 4 s into a clip. Hold BACK to unlock.']]],
  ['Power',[['sleep','Sleep after','select',o.sleep],['saver','Battery saver','toggle',null,'Below 20%: sleeps after 30 s and plays half the frames.'],
          ['lowWarn','Low battery warning','select',o.lowWarn]]]]};
function showSettings(){
  const box=$('sets'),s=state.settings;box.innerHTML='';
  for(const[g,items]of SETS()){
    const h=document.createElement('div');h.className='grp';h.textContent=g;box.append(h);
    for(const[k,label,kind,opt,help]of items){
      const row=document.createElement('div');row.className='row';
      const l=document.createElement('label');l.textContent=label;row.append(l);let el;
      if(kind=='select'){el=document.createElement('select');opt.forEach((n,i)=>{const x=document.createElement('option');x.value=i;x.textContent=n;el.append(x)});el.value=s[k];el.onchange=()=>saveSetting(k,el.value)}
      else if(kind=='toggle'){el=document.createElement('input');el.type='checkbox';el.checked=!!s[k];el.onchange=()=>saveSetting(k,el.checked?1:0)}
      else if(kind=='range'){el=document.createElement('input');el.type='range';el.min=opt[0];el.max=opt[1];el.value=s[k];const b=document.createElement('b');b.textContent=' '+s[k];l.append(b);
        el.oninput=()=>b.textContent=' '+el.value;el.onchange=()=>saveSetting(k,el.value)}
      else{el=document.createElement('input');el.type='text';el.maxLength=12;el.value=s[k]||'';el.placeholder=(state.pets[s.chr]||{}).name||'';el.onchange=()=>saveSetting(k,el.value.trim())}
      row.append(el);box.append(row);
      if(help){const p=document.createElement('div');p.className='help';p.textContent=help;box.append(p)}
    }
  }
}
async function saveSetting(k,v){
  state.settings[k]=v;
  try{await post('/api/settings',form({[k]:v}));toast('Saved')}catch(e){toast('Not saved: '+e.message)}
  if(['chr','maxVol','petName','petOn'].includes(k))load();
}
$('snd').onclick=()=>post('/api/sound','').then(()=>toast('Listen to the player')).catch(e=>toast(e.message));

// ---------------------------------------------------------------- character maker
// Pixel letters, as the firmware uses them.
const TOOLS=[['.','Erase'],['k','Outline'],['b','Body'],['l','Highlight'],['w','Eye white'],['e','Pupil'],['c','Cheek'],['m','Mouth'],['a','Accent'],['g','Face panel']];
const MOODS=[['ok','Normal'],['blink','Blink'],['happy','Happy'],['sad','Sad'],['sleep','Asleep']];
// which expression rows each face uses: [grid row, index into ov]
const MOOD_ROWS={ok:[],blink:[[6,0],[7,1]],happy:[[6,2],[7,3],[9,4],[10,5]],sad:[[9,6],[10,7]],sleep:[[6,0],[7,1],[9,8],[10,9]]};
const COLS=[['Body',0],['Highlight',1],['Accent',2],['Face panel',3],['Mouth',4]];
const BLANK=['................','.....kkkkkk.....','...kkbbbbbbkk...','..kbbllbbbbbbk..','..kbllbbbbbbbk..','.kbbbbbbbbbbbbk.','.kbbweebbweebbk.','.kbbeeebbeeebbk.','.kbcbbbbbbbbcbk.','.kbbbbbmmbbbbbk.','.kbbbbbbbbbbbbk.','..kbbbbbbbbbbk..','..kbbbbbbbbbbk..','...kkbbbbbbkk...','.....kkkkkk.....','................'];
let ed={rows:BLANK.map(r=>r.split('')),ov:[],colours:['#8fd3ff','#d6f0ff','#ffb347','#14202c','#7a2e3a']},tool='b',mood='ok',ovEdited=false;
const edPet=()=>({rows:ed.rows.map(r=>r.join('')),ov:ed.ov.map(r=>r.join('')),colours:ed.colours});

// Makes the four other faces from the drawing: eyes from the Eye white/Pupil pixels on
// the eye rows, mouth from the Mouth pixels on the mouth row.
function autoFaces(){
  const R=ed.rows.map(r=>r.slice()),bgOf=row=>{let b=0,g=0;for(const ch of row){if(ch=='b')b++;if(ch=='g')g++}return g>b?'g':'b'};
  const isEye=ch=>ch=='w'||ch=='e',eye=[];for(let c=0;c<16;c++)eye[c]=isEye(R[6][c])||isEye(R[7][c]);
  const spans=[];for(let c=0;c<16;c++)if(eye[c]){let e=c;while(e+1<16&&eye[e+1])e++;spans.push([c,e]);c=e}
  const b6=bgOf(R[6]),b7=bgOf(R[7]),b9=bgOf(R[9]),b10=bgOf(R[10]);
  const closed6=R[6].slice(),closed7=R[7].slice(),happy6=R[6].slice(),happy7=R[7].slice();
  for(const[s,e]of spans)for(let c=s;c<=e;c++){
    closed6[c]=b6;closed7[c]='k';                       // closed: a line low down
    const end=c==s||c==e,wide=e-s>=2;
    happy6[c]=wide?(end?b6:'k'):'k';happy7[c]=wide&&end?'k':b7;   // happy: an arch, up high
  }
  let M=[];for(let c=0;c<16;c++)if(R[9][c]=='m')M.push(c);
  const mouthRow=M.length?9:10;if(!M.length)for(let c=0;c<16;c++)if(R[10][c]=='m')M.push(c);
  const clear=(row,bg)=>row.map(ch=>ch=='m'?bg:ch);
  const put=(row,cols)=>{for(const c of cols)if(c>=0&&c<16&&row[c]!='k'&&row[c]!='.')row[c]='m';return row};
  let h9,h10,s9,s10,z9,z10;
  if(M.length){
    const lo=Math.min(...M),hi=Math.max(...M),wide=[lo-1,...M,hi+1];
    h9=put(clear(R[9],b9),wide);h10=put(clear(R[10],b10),M);
    s9=put(clear(R[9],b9),M);s10=put(clear(R[10],b10),[lo-1,hi+1]);
    z9=clear(R[9],b9);z10=put(clear(R[10],b10),M);
    if(mouthRow==10){s9=clear(R[9],b9);s10=put(clear(R[10],b10),M)}
  }else{h9=s9=z9=R[9];h10=s10=z10=R[10]}
  ed.ov=[closed6,closed7,happy6,happy7,h9,h10,s9,s10,z9,z10].map(r=>r.slice());
}
autoFaces();

// the palette and colour pickers
function buildTools(){
  const pal=$('pal');pal.innerHTML='';
  for(const[k,n]of TOOLS){const b=document.createElement('button');const i=document.createElement('i');
    i.style.background=k=='.'?'repeating-conic-gradient(#555 0 25%,#999 0 50%) 0 0/8px 8px':pcol(edPet(),k);b.append(i,n);b.classList.toggle('on',k==tool);b.onclick=()=>{tool=k;buildTools()};pal.append(b)}
}
function buildCols(){
  const box=$('cols');box.innerHTML='';
  for(const[n,i]of COLS){const l=document.createElement('label'),c=document.createElement('input');c.type='color';c.value=ed.colours[i];
    c.oninput=()=>{ed.colours[i]=c.value;buildTools();redraw()};l.append(c,n);box.append(l)}
}
function buildMoods(){
  const box=$('moods');box.innerHTML='';
  for(const[k,n]of MOODS){const b=document.createElement('button');b.textContent=n;b.classList.toggle('on',k==mood);b.onclick=()=>{mood=k;buildMoods();redraw()};box.append(b)}
}
// The grid: in Normal you edit the whole sprite; in another face only its expression rows.
const grid=$('grid'),gg=grid.getContext('2d'),CS=20;
function editable(r){return mood=='ok'||MOOD_ROWS[mood].some(x=>x[0]==r)}
function cellRow(r){if(mood=='ok')return ed.rows[r];const m=MOOD_ROWS[mood].find(x=>x[0]==r);return m?ed.ov[m[1]]:ed.rows[r]}
function redraw(){
  const p=edPet();
  gg.fillStyle='#323a4c';gg.fillRect(0,0,320,320);
  for(let r=0;r<16;r++)for(let c=0;c<16;c++){
    const ch=cellRow(r)[c];
    if(ch=='.'){gg.fillStyle=(r+c)%2?'#3a4256':'#323a4c'}else gg.fillStyle=pcol(p,ch);
    gg.fillRect(c*CS,r*CS,CS,CS);
    if(!editable(r)){gg.fillStyle='rgba(16,19,26,.6)';gg.fillRect(c*CS,r*CS,CS,CS)}
  }
  gg.strokeStyle='rgba(255,255,255,.07)';gg.lineWidth=1;
  for(let i=1;i<16;i++){gg.beginPath();gg.moveTo(i*CS+.5,0);gg.lineTo(i*CS+.5,320);gg.moveTo(0,i*CS+.5);gg.lineTo(320,i*CS+.5);gg.stroke()}
  gg.strokeStyle='#ffcf5a';gg.setLineDash([4,3]);gg.strokeRect(1,6*CS+1,318,2*CS-2);gg.strokeStyle='#ff8fb0';gg.strokeRect(1,9*CS+1,318,2*CS-2);gg.setLineDash([]);
  gg.font='11px system-ui';gg.fillStyle='#ffcf5a';gg.fillText('eyes',3,6*CS-3);gg.fillStyle='#ff8fb0';gg.fillText('mouth',3,9*CS-3);
  drawPreviews();
}
let painting=false;
function paintAt(e){
  const b=grid.getBoundingClientRect(),c=Math.floor((e.clientX-b.left)/b.width*16),r=Math.floor((e.clientY-b.top)/b.height*16);
  if(c<0||c>15||r<0||r>15||!editable(r))return;
  const row=cellRow(r),old=row[c];if(old==tool)return;row[c]=tool;
  if(mood!='ok')ovEdited=true;
  else if(!ovEdited)autoFaces();
  else if(!'wem'.includes(old)&&!'wem'.includes(tool)){            // outline/body changes on a face row reach the other faces too
    const ROWOV={6:[0,2],7:[1,3],9:[4,6,8],10:[5,7,9]};
    for(const i of ROWOV[r]||[])if(!'wem'.includes(ed.ov[i][c]))ed.ov[i][c]=tool;
  }
  redraw();
}
grid.onpointerdown=e=>{painting=true;grid.setPointerCapture(e.pointerId);paintAt(e)};
grid.onpointermove=e=>{if(painting)paintAt(e)};
grid.onpointerup=grid.onpointercancel=()=>painting=false;
$('autoov').onclick=()=>{ovEdited=false;autoFaces();redraw();toast('Faces remade from your drawing')};
$('clr').onclick=()=>{if(!confirm('Clear the drawing?'))return;ed.rows=Array.from({length:16},()=>Array(16).fill('.'));ovEdited=false;autoFaces();redraw()};

// live previews of every face, the way the player shows them
const PV=[['ok','Normal'],['happy','Happy'],['sad','Sad'],['sleep','Asleep']];
(()=>{const box=$('prev');for(const[k,n]of PV){const d=document.createElement('div'),c=document.createElement('canvas');c.width=c.height=16;c.dataset.m=k;d.append(c,n);box.append(d)}})();
let blinkOn=false;
function drawPreviews(){const p=edPet();document.querySelectorAll('#prev canvas').forEach(c=>{const g=c.getContext('2d');g.clearRect(0,0,16,16);drawPet(g,p,c.dataset.m,c.dataset.m=='ok'&&blinkOn,1)})}
const blinkT=setInterval(()=>{const t=$('t-pet');if(!t)return clearInterval(blinkT);blinkOn=!blinkOn;if(t.classList.contains('on'))drawPreviews();setTimeout(()=>{blinkOn=false},180)},2400);

function petSources(){
  const sel=$('from'),cur=sel.value;sel.innerHTML='';
  const o=document.createElement('option');o.value='blank';o.textContent='Blank blob';sel.append(o);
  state.pets.forEach((p,i)=>{const x=document.createElement('option');x.value=i;x.textContent=p.name+(i==state.customIndex?' (your custom)':'');sel.append(x)});
  sel.value=cur||'blank';
  if(!petSources.once){petSources.once=true;if(state.hasCustom){sel.value=state.customIndex;loadFrom(state.customIndex)}}
}
function loadFrom(v){
  if(v=='blank'){ed.rows=BLANK.map(r=>r.split(''));ovEdited=false;autoFaces()}
  else{const p=state.pets[v];ed.rows=p.rows.map(r=>r.split(''));ed.ov=p.ov.map(r=>r.split(''));ed.colours=p.colours.slice();ovEdited=true;
    if(v==state.customIndex)$('pname').value=p.name}
  buildTools();buildCols();redraw();
}
$('from').onchange=e=>loadFrom(e.target.value);

function petText(){
  const name=($('pname').value||'Buddy').replace(/[^\x20-\x7e]/g,'').trim().slice(0,12)||'Buddy',p=edPet();
  return ['CLIPGOTCHI-PET 1',name,...p.rows,...p.ov,p.colours.map(c=>c.replace('#','').toUpperCase()).join(' ')].join('\n')+'\n';
}
$('psave').onclick=async()=>{
  $('psave').disabled=true;$('pst').textContent='Saving...';
  try{$('pst').textContent=await post('/api/pet',form({pet:petText(),use:$('use').checked?1:0}))+'. '+($('use').checked?'It\'s on the player now.':'Pick it under Settings > Character.');await load()}
  catch(e){$('pst').textContent=e.message}
  $('psave').disabled=false;
};
$('pdel').onclick=async()=>{if(!confirm('Remove your custom character from the player?'))return;try{toast(await post('/api/pet/delete',''))}catch(e){toast(e.message)}load()};
buildTools();buildCols();buildMoods();redraw();

// ---------------------------------------------------------------- device
$('fin').onclick=async()=>{if(!confirm('Turn off WiFi on the player? This page will stop working.'))return;
  try{await post('/api/finish','')}catch(e){}document.body.innerHTML='<h1>All done</h1><p>The player has turned its WiFi off. You can close this page.</p>'};
$('fwgo').onclick=()=>{
  const f=$('fw').files[0],st=$('fwst'),pr=$('fwpr');
  if(!f){st.textContent='Choose the .bin file first.';return}
  if(!/\.bin$/i.test(f.name)){st.textContent='That isn\'t a .bin file.';return}
  if(!confirm('Install '+f.name+'? The player will restart when it finishes.'))return;
  $('fwgo').disabled=true;pr.hidden=false;
  const fd=new FormData();fd.append('fw',f,f.name);
  const x=new XMLHttpRequest();x.open('POST','/update?size='+f.size);
  x.upload.onprogress=e=>{if(e.lengthComputable){pr.value=e.loaded/e.total;st.textContent='Sending: '+Math.round(e.loaded/e.total*100)+'%'}};
  x.onload=()=>{if(x.status==200&&x.responseText.startsWith('ok:')){pr.value=1;st.textContent='Installed v'+x.responseText.slice(3)+'. The player is restarting and the WiFi will drop. Your clips and settings are kept.'}
    else{st.textContent=x.responseText||'Update failed.';$('fwgo').disabled=false}};
  x.onerror=()=>{st.textContent='Connection lost. If the player restarted, the update probably worked: check the version under Settings.';$('fwgo').disabled=false};
  x.send(fd);
};

// ---------------------------------------------------------------- battery test logs
function parseLog(t){
  const rows=[],meta={},end={};
  for(const line of t.split('\n')){
    if(line.startsWith('# end')){line.split(',').slice(1).forEach(kv=>{const[k,v]=kv.split('=');end[k]=v});continue}
    if(line.startsWith('#')){line.split(',').slice(1).forEach(kv=>{const[k,v]=kv.split('=');meta[k]=v});continue}
    const c=line.split(',');if(c.length<8||isNaN(+c[0]))continue;
    rows.push({t:+c[0],mv:+c[3],pct:+c[4]});
  }
  return{rows,meta,end};
}
const hm=s=>Math.floor(s/3600)+'h '+String(Math.floor(s%3600/60)).padStart(2,'0')+'m';
function chartSvg(rows){
  if(rows.length<2)return'<p><small>Not enough data yet.</small></p>';
  const W=300,H=110,T=rows[rows.length-1].t||1,x=t=>(t/T*W).toFixed(1);
  const lo=Math.min(...rows.map(r=>r.mv)),hi=Math.max(...rows.map(r=>r.mv)),span=Math.max(50,hi-lo);
  const pct=rows.map(r=>x(r.t)+','+(H-r.pct/100*H).toFixed(1)).join(' ');
  const mv=rows.map(r=>x(r.t)+','+(H-(r.mv-lo)/span*H*0.9-H*0.05).toFixed(1)).join(' ');
  return '<svg viewBox="-1 -4 '+(W+2)+' '+(H+8)+'" role="img" aria-label="Battery over time" style="width:100%;background:#10131a;border-radius:6px">'+
    '<polyline fill="none" stroke="#3ddc97" stroke-width="2" points="'+pct+'"/><polyline fill="none" stroke="#ffcf5a" stroke-width="1.5" stroke-dasharray="4 3" points="'+mv+'"/></svg>'+
    '<div style="display:flex;justify-content:space-between;font-size:12px;color:#8a93a8"><span>0</span><span>'+hm(T)+'</span></div>';
}
async function showLogs(){
  let list=[];try{list=await fetch('/api/battlogs',{cache:'no-store'}).then(r=>r.json())}catch(e){return}
  $('btcard').hidden=!list.length;const box=$('btlist');box.innerHTML='';
  for(const l of list.sort((a,b)=>b.file.localeCompare(a.file))){
    const d=document.createElement('div');d.style.cssText='border-top:1px solid #2a3040;padding:10px 0';box.append(d);
    let text='';try{text=await fetch('/api/battlog?f='+encodeURIComponent(l.file),{cache:'no-store'}).then(r=>r.text())}catch(e){}
    const{rows,meta,end}=parseLog(text),last=rows[rows.length-1]||{},first=rows[0]||{};
    const h=document.createElement('p');h.style.margin='0 0 6px';
    h.innerHTML='<b></b> <small></small><br><small></small>';
    h.children[0].textContent=l.file+' · '+(meta.mode||'?');
    h.children[1].textContent=end.reason?'('+end.reason+')':'(still running or stopped early)';
    h.children[3].textContent=hm(last.t||0)+', '+(first.pct??'?')+'% → '+(last.pct??'?')+'%, '+((first.mv||0)/1000).toFixed(2)+' V → '+((last.mv||0)/1000).toFixed(2)+' V'+(end.clips?', '+end.clips+' clips':'');
    d.append(h);
    const c=document.createElement('div');c.innerHTML=chartSvg(rows);d.append(c);
    const a=document.createElement('a');a.textContent='Download CSV';a.href=URL.createObjectURL(new Blob([text],{type:'text/csv'}));a.download=l.file;a.style.marginRight='14px';
    const del=document.createElement('button');del.className='bad sm';del.textContent='Delete';
    del.onclick=async()=>{if(!confirm('Delete '+l.file+'?'))return;try{toast(await post('/api/battlog/delete',form({f:l.file})))}catch(e){toast(e.message)}showLogs()};
    const row=document.createElement('p');row.style.margin='8px 0 0';row.append(a,del);d.append(row);
  }
}
document.querySelector('nav button[data-t=device]').addEventListener('click',showLogs);

// The phone's clock sets the player's clock.
post('/api/time',form({t:Math.floor(Date.now()/1000),tz:-new Date().getTimezoneOffset()})).catch(()=>{}).finally(load);
$('hw-scan').onclick=async()=>{$('hw-st').textContent='Looking... (a few seconds)';$('hw-scan').disabled=true;
  try{const l=await fetch('/api/scan',{cache:'no-store'}).then(r=>r.json());const s=$('hw-list');s.innerHTML='';
    const o=document.createElement('option');o.value='';o.textContent=l.length?'Pick your network':'None found';s.append(o);
    for(const n of l){const x=document.createElement('option');x.value=n;x.textContent=n;s.append(x)}$('hw-st').textContent=''}
  catch(e){$('hw-st').textContent='Couldn\'t scan. If this page stopped working, rejoin the player\'s WiFi.'}$('hw-scan').disabled=false};
$('hw-list').onchange=()=>{if($('hw-list').value)$('hw-ssid').value=$('hw-list').value};
$('hw-save').onclick=async()=>{const ss=$('hw-ssid').value.trim(),pw=$('hw-pass').value;
  if(!ss){$('hw-st').textContent='Pick or type your network\'s name.';return}
  try{$('hw-st').textContent=await post('/api/homewifi',form({ssid:ss,pass:pw}));$('hw-pass').value='';load()}catch(e){$('hw-st').textContent=e.message}};
$('hw-forget').onclick=async()=>{try{$('hw-st').textContent=await post('/api/homewifi/forget','')}catch(e){$('hw-st').textContent=e.message}load()};
$('wsave').onclick=async()=>{const p=$('wpass').value;
  if(p.length<8||p.length>32){$('wst').textContent='Use 8 to 32 characters.';return}
  try{$('wst').textContent=await post('/api/wifipass',form({pass:p}))}catch(e){$('wst').textContent=e.message}};
$('erase').onclick=async()=>{if(!confirm('Erase ALL clips from the player? This can\'t be undone.'))return;
  try{$('est').textContent=await post('/api/erase','')}catch(e){$('est').textContent=e.message}load()};
$('rsets').onclick=async()=>{if(!confirm('Put every setting back to how it shipped?'))return;
  try{$('est').textContent=await post('/api/reset-settings','')}catch(e){$('est').textContent=e.message}load()};
const pollT=setInterval(()=>{if(!$('go'))return clearInterval(pollT);if(!document.hidden&&!$('go').disabled)fetch('/api/state',{cache:'no-store'}).then(r=>r.json()).then(s=>{const b=s.battery;$('bat').textContent=b.usb?'USB':b.full?'Full':(b.charging?'⚡ ':'')+b.pct+'%'}).catch(()=>{})},30000);
}
</script></body></html>)HTML";
