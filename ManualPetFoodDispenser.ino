/*
  ROBOARMY – Manual Pet Food Dispenser
  ESP32 + servo (GPIO 13) with a self-hosted dashboard.

  Endpoints (all served by this sketch, no other server needed):
    GET /                    -> dashboard page
    GET /servo?angle=VALUE   -> move servo (0-180)   [original endpoint, unchanged]
                                replies {"ok":true,"angle":110}
    GET /status              -> {"angle":..,"closed":..,"open":..,"ip":..,...}

  Libraries: WiFi (ESP32 core), ESP32Servo
*/

#include <WiFi.h>
#include <ESP32Servo.h>

// ---------- Wi-Fi (2.4 GHz only) ----------
const char* ssid     = "GlobeAtHome_3E7D2_2.4";   // your network name
const char* password = "28B42ABD";   // your password

// ---------- Servo ----------
const int servoPin = 13;
const int DEFAULT_ANGLE = 90;   // boot position + "Reset" button
// Gate positions used by the Open / Close buttons.
// Adjust these two numbers to match how YOUR gate is mounted.
const int CLOSED_ANGLE = 0;
const int OPEN_ANGLE   = 90;

WiFiServer server(80);
Servo myservo;
int servoAngle = DEFAULT_ANGLE;

// ---------- Dashboard page (HTML + CSS + JS stored in flash) ----------
const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="theme-color" content="#080d17">
<title>FEEDER Dashboard</title>
<style>
:root{
  --bg:#080d17; --panel:#0e1624; --panel2:#121c2e; --line:#1c2940; --line2:#27385a;
  --text:#e6edf7; --muted:#8393ad; --cyan:#22d3ee; --blue:#3b82f6; --green:#34d399;
  --amber:#fbbf24; --red:#f87171; --r:16px;
}
*{box-sizing:border-box;margin:0}
html{-webkit-text-size-adjust:100%}
body{background:var(--bg);color:var(--text);font:15px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;
  min-height:100vh;overflow-x:hidden;
  background-image:radial-gradient(900px 400px at 85% -10%,rgba(34,211,238,.07),transparent 70%)}
button{font:inherit;color:inherit;cursor:pointer}
:focus-visible{outline:2px solid var(--cyan);outline-offset:2px}
.wrap{max-width:1120px;margin:0 auto;padding:0 20px 40px}

/* header */
header{position:sticky;top:0;z-index:5;background:rgba(8,13,23,.85);backdrop-filter:blur(10px);
  border-bottom:1px solid var(--line)}
.bar{max-width:1120px;margin:0 auto;padding:12px 20px;display:flex;align-items:center;gap:14px;flex-wrap:wrap}
.brand{display:flex;align-items:center;gap:10px;margin-right:auto}
.logo{width:34px;height:34px;border-radius:10px;display:grid;place-items:center;
  background:linear-gradient(135deg,var(--cyan),var(--blue))}
.brand b{font-size:16px;letter-spacing:.04em}
.brand span{display:block;font-size:12px;color:var(--muted);line-height:1.2}
.pill{display:flex;align-items:center;gap:8px;padding:6px 12px;border:1px solid var(--line);
  border-radius:999px;background:var(--panel);font-size:13px;color:var(--muted);white-space:nowrap}
.pill strong{color:var(--text);font-weight:600}
.dot{width:8px;height:8px;border-radius:50%;background:var(--muted);flex:none}
.on .dot{background:var(--green);animation:pulse 2s infinite}
.off .dot{background:var(--red)}
@keyframes pulse{0%{box-shadow:0 0 0 0 rgba(52,211,153,.5)}70%{box-shadow:0 0 0 7px rgba(52,211,153,0)}100%{box-shadow:0 0 0 0 rgba(52,211,153,0)}}
.bars{display:flex;align-items:flex-end;gap:2px;height:12px}
.bars i{width:3px;background:var(--line2);border-radius:1px;transition:background .3s}
.bars i:nth-child(1){height:4px}.bars i:nth-child(2){height:7px}.bars i:nth-child(3){height:10px}.bars i:nth-child(4){height:12px}
.bars i.l{background:var(--cyan)}

/* intro */
.intro{padding:30px 0 18px}
.intro h1{font-size:26px;font-weight:650;letter-spacing:-.01em}
.intro p{color:var(--muted);margin-top:4px}

/* layout */
.cards{display:grid;grid-template-columns:repeat(4,1fr);gap:14px}
.main{display:grid;grid-template-columns:1.1fr .9fr;gap:14px;margin-top:14px}
.card{background:var(--panel);border:1px solid var(--line);border-radius:var(--r);padding:18px;
  transition:border-color .25s,transform .25s}
.card:hover{border-color:var(--line2)}
.stat .k{display:flex;align-items:center;gap:8px;color:var(--muted);font-size:13px}
.stat .k svg{width:16px;height:16px;stroke:var(--cyan)}
.stat .v{font-size:24px;font-weight:650;margin-top:10px;display:flex;align-items:center;gap:8px;
  font-variant-numeric:tabular-nums}
.stat .s{font-size:12.5px;color:var(--muted);margin-top:2px;min-height:19px}
.tag{width:9px;height:9px;border-radius:50%;background:var(--muted);transition:background .3s}
.tag.ok{background:var(--green)}.tag.bad{background:var(--red)}.tag.mv{background:var(--amber);animation:blink .8s infinite}
@keyframes blink{50%{opacity:.35}}
h2{font-size:15px;font-weight:600}
.sub{font-size:13px;color:var(--muted)}

/* control panel */
.ctrl{padding:22px}
.ctrl-head{display:flex;justify-content:space-between;align-items:flex-start;gap:10px}
.readout{display:flex;align-items:baseline;gap:4px;margin:20px 0 4px;font-variant-numeric:tabular-nums}
.readout #big{font-size:76px;font-weight:700;letter-spacing:-.03em;line-height:1}
.readout em{font-style:normal;font-size:30px;color:var(--cyan)}
.target{font-size:13px;color:var(--muted);min-height:20px}
.busy{display:inline-block;width:12px;height:12px;border:2px solid var(--line2);border-top-color:var(--cyan);
  border-radius:50%;vertical-align:-2px;margin-right:6px;animation:spin .7s linear infinite}
@keyframes spin{to{transform:rotate(360deg)}}
.sl{margin:22px 0 6px}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:44px;background:transparent;
  --p:50%;touch-action:pan-y;display:block}
input[type=range]::-webkit-slider-runnable-track{height:10px;border-radius:99px;
  background:linear-gradient(90deg,var(--blue),var(--cyan)) 0/var(--p) 100% no-repeat,#18243a}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:28px;height:28px;border-radius:50%;margin-top:-9px;
  background:#fff;border:6px solid var(--cyan);box-shadow:0 2px 10px rgba(34,211,238,.45);
  transition:transform .15s,box-shadow .15s}
input[type=range]:active::-webkit-slider-thumb{transform:scale(1.15);box-shadow:0 0 0 8px rgba(34,211,238,.15)}
input[type=range]::-moz-range-track{height:10px;border-radius:99px;background:#18243a}
input[type=range]::-moz-range-progress{height:10px;border-radius:99px;background:var(--cyan)}
input[type=range]::-moz-range-thumb{width:16px;height:16px;border-radius:50%;background:#fff;border:6px solid var(--cyan)}
.ticks{display:flex;justify-content:space-between;font-size:12px;color:var(--muted);padding:0 2px}
.btns{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;margin-top:20px}
.btn{min-height:50px;border-radius:12px;border:1px solid var(--line2);background:var(--panel2);font-weight:600;
  display:flex;align-items:center;justify-content:center;gap:8px;transition:transform .12s,background .2s,border-color .2s}
.btn:hover{border-color:var(--cyan);background:#15233a}
.btn:active{transform:scale(.97)}
.btn.pri{background:linear-gradient(135deg,var(--blue),#0891b2);border-color:transparent}
.btn.pri:hover{filter:brightness(1.1)}
.btn svg{width:18px;height:18px;stroke:currentColor;fill:none;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.alert{display:none;margin-top:16px;padding:10px 14px;border-radius:12px;font-size:13.5px;
  background:rgba(248,113,113,.1);border:1px solid rgba(248,113,113,.35);color:#fecaca}
.alert.show{display:block}

/* visualization */
.viz{display:flex;flex-direction:column}
.viz svg{width:100%;max-width:340px;margin:8px auto 0;display:block;overflow:visible}
.viz .gate,.viz .horn{transition:transform .5s cubic-bezier(.4,0,.2,1)}
.viz.mv .gate,.viz.mv .horn{transition-duration:.35s}
.viz.mv .servo-body{stroke:var(--amber)}
.note{font-size:12.5px;color:var(--muted);margin-top:auto;padding-top:12px;border-top:1px dashed var(--line);margin-top:12px}
.lbl{font-size:11px;fill:#8393ad}

/* log */
.log{margin-top:14px}
.log-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;gap:10px}
.log-head button{background:none;border:1px solid var(--line);border-radius:8px;padding:4px 10px;font-size:12.5px;color:var(--muted)}
.log-head button:hover{color:var(--text);border-color:var(--line2)}
ul{list-style:none;padding:0;max-height:260px;overflow:auto}
li{display:flex;gap:12px;align-items:baseline;padding:9px 0;border-top:1px solid var(--line);font-size:14px;
  animation:in .35s ease}
@keyframes in{from{opacity:0;transform:translateY(-4px)}}
li time{color:var(--muted);font-size:12.5px;min-width:76px;font-variant-numeric:tabular-nums}
li .d{width:7px;height:7px;border-radius:50%;background:var(--cyan);flex:none;position:relative;top:-1px}
li.ok .d{background:var(--green)}li.err .d{background:var(--red)}li.warn .d{background:var(--amber)}
.empty{color:var(--muted);padding:12px 0;border-top:1px solid var(--line);font-size:14px}
footer{text-align:center;color:var(--muted);font-size:12.5px;margin-top:26px}
footer b{color:#60a5fa;letter-spacing:.06em}

/* entrance (single orchestrated reveal) */
.rise{animation:rise .6s cubic-bezier(.2,.7,.2,1) both;animation-delay:calc(var(--i,0)*70ms)}
@keyframes rise{from{opacity:0;transform:translateY(12px)}}

@media (max-width:900px){.cards{grid-template-columns:repeat(2,1fr)}.main{grid-template-columns:1fr}}
@media (max-width:520px){
  .wrap{padding:0 14px 32px}.bar{padding:10px 14px}
  .cards{gap:10px}.card{padding:14px}.ctrl{padding:18px}
  .stat .v{font-size:20px}.readout #big{font-size:64px}
  .btns{grid-template-columns:1fr 1fr}.btns .btn:last-child{grid-column:1/-1}
  .pill.hide-s{display:none}
}
@media (prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important}}
</style>
</head>
<body>
<header><div class="bar">
  <div class="brand">
    <div class="logo"><svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="#06121f" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"><path d="M4 8h16l-3 12H7z"/><path d="M9 8V5h6v3"/></svg></div>
    <div><b>FEEDER</b><span>Pet Feeder Dashboard</span></div>
  </div>
  <div class="pill off" id="connPill"><span class="dot"></span><strong id="connTxt">Connecting…</strong></div>
  <div class="pill"><span class="bars" id="bars"><i></i><i></i><i></i><i></i></span><span id="wifiTxt">Wi-Fi</span></div>
  <div class="pill hide-s">Device <strong id="devId">—</strong></div>
</div></header>

<div class="wrap">
  <section class="intro rise">
    <h1>Smart Feeding Control</h1>
    <p>Manage your pet food dispenser with simple and precise servo control.</p>
  </section>

  <section class="cards">
    <div class="card stat rise" style="--i:1">
      <div class="k"><svg viewBox="0 0 24 24" fill="none" stroke-width="2" stroke-linecap="round"><path d="M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0"/><circle cx="12" cy="19" r="1"/></svg>Device connection</div>
      <div class="v"><span class="tag" id="connTag"></span><span id="c1">Checking…</span></div>
      <div class="s" id="c1s">Waiting for ESP32</div>
    </div>
    <div class="card stat rise" style="--i:2">
      <div class="k"><svg viewBox="0 0 24 24" fill="none" stroke-width="2" stroke-linecap="round"><circle cx="12" cy="12" r="9"/><path d="M12 12l5-4"/></svg>Servo position</div>
      <div class="v"><span id="c2">—</span></div>
      <div class="s">Last confirmed by ESP32</div>
    </div>
    <div class="card stat rise" style="--i:3">
      <div class="k"><svg viewBox="0 0 24 24" fill="none" stroke-width="2" stroke-linecap="round"><rect x="4" y="10" width="16" height="10" rx="2"/><path d="M8 10V7a4 4 0 0 1 8 0"/></svg>Gate status</div>
      <div class="v"><span class="tag" id="gateTag"></span><span id="c3">—</span></div>
      <div class="s" id="c3s">Based on servo position</div>
    </div>
    <div class="card stat rise" style="--i:4">
      <div class="k"><svg viewBox="0 0 24 24" fill="none" stroke-width="2" stroke-linecap="round"><rect x="7" y="7" width="10" height="10" rx="2"/><path d="M10 3v4M14 3v4M10 17v4M14 17v4M3 10h4M3 14h4M17 10h4M17 14h4"/></svg>Controller</div>
      <div class="v">ESP32 DevKit</div>
      <div class="s">Servo signal on GPIO 13</div>
    </div>
  </section>

  <section class="main">
    <div class="card ctrl rise" style="--i:5">
      <div class="ctrl-head">
        <div><h2>Servo control</h2><div class="sub">Set the gate angle from 0° to 180°</div></div>
      </div>
      <div class="readout"><span id="big">—</span><em>°</em></div>
      <div class="target" id="target"></div>
      <div class="sl">
        <input type="range" id="rng" min="0" max="180" step="1" value="90" aria-label="Servo angle in degrees">
        <div class="ticks"><span>0°</span><span>90°</span><span>180°</span></div>
      </div>
      <div class="btns">
        <button class="btn pri" id="bOpen"><svg viewBox="0 0 24 24"><path d="M5 12h14M13 6l6 6-6 6"/></svg>Open gate</button>
        <button class="btn" id="bClose"><svg viewBox="0 0 24 24"><path d="M6 6l12 12M18 6L6 18"/></svg>Close gate</button>
        <button class="btn" id="bReset"><svg viewBox="0 0 24 24"><path d="M4 12a8 8 0 1 0 3-6.2M4 4v4h4"/></svg>Reset to 90°</button>
      </div>
      <div class="alert" id="alert" role="alert"></div>
    </div>

    <div class="card viz rise" id="viz" style="--i:6">
      <h2>Dispenser</h2>
      <div class="sub">Live view of the commanded gate position</div>
      <svg viewBox="0 0 320 360" role="img" aria-label="Pet food dispenser illustration">
        <polygon points="60,24 260,24 200,170 120,170" fill="#0f1a2c" stroke="#2a4066" stroke-width="2" stroke-linejoin="round"/>
        <rect x="52" y="16" width="216" height="12" rx="6" fill="#16243b" stroke="#2a4066" stroke-width="2"/>
        <text class="lbl" x="160" y="96" text-anchor="middle">Hopper</text>
        <rect x="118" y="168" width="84" height="6" rx="2" fill="#16243b"/>
        <path d="M118 176v40M202 176v40" stroke="#2a4066" stroke-width="2" stroke-dasharray="3 4"/>
        <rect class="servo-body" x="208" y="156" width="64" height="36" rx="6" fill="#121c2e" stroke="#3b82f6" stroke-width="2"/>
        <text class="lbl" x="240" y="178" text-anchor="middle">Servo</text>
        <g class="gate" id="gate" style="transform-origin:200px 172px">
          <rect x="118" y="168" width="84" height="8" rx="3" fill="#22d3ee"/>
        </g>
        <text class="lbl" x="98" y="190" text-anchor="end">Gate</text>
        <g class="horn" id="horn" style="transform-origin:200px 172px">
          <rect x="196" y="140" width="8" height="32" rx="4" fill="#e6edf7"/>
        </g>
        <circle cx="200" cy="172" r="7" fill="#0e1624" stroke="#e6edf7" stroke-width="2"/>
        <path d="M92 292h136c-3 34-30 50-68 50s-65-16-68-50z" fill="#16243b" stroke="#2a4066" stroke-width="2" stroke-linejoin="round"/>
        <rect x="86" y="286" width="148" height="10" rx="5" fill="#1c2e4a" stroke="#2a4066" stroke-width="2"/>
        <text class="lbl" x="160" y="322" text-anchor="middle">Bowl</text>
      </svg>
      <div class="note" id="vizNote">Illustration follows the commanded servo angle. The prototype has no food sensor, so it does not show whether food was released.</div>
    </div>
  </section>

  <section class="card log rise" style="--i:7">
    <div class="log-head">
      <div><h2>Activity log</h2><div class="sub">This session only. Clears when you refresh the page.</div></div>
      <button id="clr">Clear</button>
    </div>
    <ul id="log"></ul>
    <div class="empty" id="logEmpty">No activity yet.</div>
  </section>

  <footer>Built by <b>KK</b> · Manual Pet Food Dispenser</footer>
</div>

<script>
(function(){
var $=function(i){return document.getElementById(i)};
var S={angle:null,closed:90,open:150,online:null,busy:false,pending:null,moveUntil:0,gate:null,shown:0,moveTimer:0};
var rng=$('rng');

function now(){return new Date().toLocaleTimeString([], {hour:'2-digit',minute:'2-digit',second:'2-digit'})}
function log(msg,type){
  var li=document.createElement('li');li.className=type||'';
  var t=document.createElement('time');t.textContent=now();
  var d=document.createElement('span');d.className='d';
  var m=document.createElement('span');m.textContent=msg;
  li.appendChild(t);li.appendChild(d);li.appendChild(m);
  var ul=$('log');ul.insertBefore(li,ul.firstChild);
  while(ul.children.length>40)ul.removeChild(ul.lastChild);
  $('logEmpty').style.display='none';
}
$('clr').onclick=function(){$('log').innerHTML='';$('logEmpty').style.display='block'};

function showErr(msg){var a=$('alert');a.textContent=msg;a.classList.add('show')}
function hideErr(){$('alert').classList.remove('show')}

function setFill(){rng.style.setProperty('--p',(rng.value/180*100)+'%')}

function tween(to){
  var from=S.shown,t0=performance.now(),dur=350,el=$('big'),el2=$('c2');
  if(from===to){el.textContent=to;el2.textContent=to+'°';return}
  (function f(t){
    var k=Math.min(1,(t-t0)/dur),v=Math.round(from+(to-from)*(1-Math.pow(1-k,3)));
    el.textContent=v;el2.textContent=v+'°';
    if(k<1)requestAnimationFrame(f);else S.shown=to;
  })(t0);
}

function gateState(){
  if(S.busy||Date.now()<S.moveUntil)return 'moving';
  return Math.abs(S.angle-S.closed)<=2?'closed':'open';
}

function render(){
  if(S.angle===null)return;
  tween(S.angle);
  var g=gateState();
  var tag=$('gateTag');
  tag.className='tag '+(g==='moving'?'mv':g==='open'?'ok':'');
  $('c3').textContent=g==='moving'?'Moving':g==='open'?'Open':'Closed';
  var amt=Math.abs(S.angle-S.closed);
  $('c3s').textContent=g==='open'?('Gate opened '+amt+'° from closed'):g==='closed'?'At closed position':'Servo is moving';
  var open=Math.min(amt,90)*0.9;
  $('gate').style.transform='rotate('+(-open)+'deg)';
  $('horn').style.transform='rotate('+(S.angle-90)+'deg)';
  $('viz').classList.toggle('mv',g==='moving');
  if(g!=='moving'){
    if(S.gate!==g&&S.gate!==null&&S.lastSettled!==g)log(g==='open'?'Gate opened':'Gate closed','ok');
    S.lastSettled=g;
  }
  S.gate=g;
}

function setOnline(ok,info){
  var changed=S.online!==ok;S.online=ok;
  $('connPill').className='pill '+(ok?'on':'off');
  $('connTxt').textContent=ok?'ESP32 connected':'Disconnected';
  $('connTag').className='tag '+(ok?'ok':'bad');
  $('c1').textContent=ok?'Connected':'Disconnected';
  $('c1s').textContent=ok?('Last reply '+now()):'No reply from ESP32';
  if(changed)log(ok?'Device connected':'Device disconnected',ok?'ok':'err');
  if(!ok){$('wifiTxt').textContent='Wi-Fi';var b=$('bars').children;for(var i=0;i<4;i++)b[i].className=''}
  if(ok&&info)wifi(info);
}
function wifi(j){
  var r=j.rssi,n=r>-55?4:r>-65?3:r>-75?2:1,b=$('bars').children;
  for(var i=0;i<4;i++)b[i].className=i<n?'l':'';
  $('wifiTxt').textContent=(j.ssid||'Wi-Fi')+' · '+r+' dBm';
}

function applyStatus(j){
  S.closed=j.closed;S.open=j.open;
  $('devId').textContent=j.id||'—';
  if(S.angle===null||(!S.busy&&j.angle!==S.angle)){
    S.angle=j.angle;if(document.activeElement!==rng||S.angle===null)rng.value=j.angle;
    setFill();
  }
  setOnline(true,j);render();
}

function send(a,opt){
  a=Math.round(Number(a));
  if(!(a>=0&&a<=180)){showErr('Angle must be between 0° and 180°.');return}
  opt=opt||{};
  if(S.busy){S.pending={a:a,log:opt.log||(S.pending&&S.pending.log)};return}
  S.busy=true;hideErr();
  $('target').innerHTML='<span class="busy"></span>Sending '+a+'°…';
  render();
  var c=new AbortController(),t=setTimeout(function(){c.abort()},3500),ok=false;
  fetch('/servo?angle='+a,{signal:c.signal,cache:'no-store'})
    .then(function(r){return r.json().then(function(j){if(!r.ok||!j.ok)throw new Error(j.error||'Rejected by ESP32');return j})})
    .then(function(j){
      ok=true;
      var d=Math.abs(j.angle-(S.angle===null?j.angle:S.angle));
      S.angle=j.angle;S.moveUntil=Date.now()+d*7+250;
      clearTimeout(S.moveTimer);S.moveTimer=setTimeout(render,d*7+300);
      if(opt.log)log('Servo position set to '+j.angle+'°');
      setOnline(true);$('target').textContent='';
    })
    .catch(function(e){
      var msg=e.name==='AbortError'?'The ESP32 did not reply in time. Check that it is powered and on the same Wi-Fi.':
        (e.message==='Failed to fetch'?'Could not reach the ESP32. Check Wi-Fi and power.':e.message);
      showErr(msg);log('Communication error','err');setOnline(false);$('target').textContent='';
    })
    .then(function(){
      clearTimeout(t);S.busy=false;
      var p=S.pending;S.pending=null;
      if(ok&&p&&(p.a!==S.angle||p.log))send(p.a,{log:p.log});else{rng.value=S.angle!==null?S.angle:rng.value;setFill();render()}
    });
}

/* slider: live preview + throttled sends */
var lastSend=0,tm=0;
rng.addEventListener('input',function(){
  setFill();$('target').textContent='Target '+rng.value+'°';
  var n=Date.now(),w=100-(n-lastSend);clearTimeout(tm);
  if(w<=0){lastSend=n;send(rng.value)}else tm=setTimeout(function(){lastSend=Date.now();send(rng.value)},w);
});
rng.addEventListener('change',function(){clearTimeout(tm);lastSend=Date.now();send(rng.value,{log:true})});

function go(a){rng.value=a;setFill();$('target').textContent='Target '+a+'°';send(a,{log:true})}
$('bOpen').onclick=function(){go(S.open)};
$('bClose').onclick=function(){go(S.closed)};
$('bReset').onclick=function(){go(90)};

/* status polling */
function poll(){
  if(document.hidden||S.busy)return;
  var c=new AbortController(),t=setTimeout(function(){c.abort()},3000);
  fetch('/status',{signal:c.signal,cache:'no-store'})
    .then(function(r){if(!r.ok)throw 0;return r.json()})
    .then(function(j){hideErrIfOk();applyStatus(j)})
    .catch(function(){setOnline(false)})
    .then(function(){clearTimeout(t)});
}
function hideErrIfOk(){if(S.online===false)hideErr()}
setInterval(poll,3000);poll();
document.addEventListener('visibilitychange',function(){if(!document.hidden)poll()});
setFill();
})();
</script>
</body>
</html>)rawliteral";

// ---------- helpers ----------
void sendJson(WiFiClient &c, int code, const String &body) {
  const char* msg = code == 200 ? "OK" : (code == 400 ? "Bad Request" : "Not Found");
  c.print("HTTP/1.1 " + String(code) + " " + msg + "\r\n");
  c.print("Content-Type: application/json\r\nCache-Control: no-store\r\nConnection: close\r\n");
  c.print("Content-Length: " + String(body.length()) + "\r\n\r\n");
  c.print(body);
}

void sendPage(WiFiClient &c) {
  c.print("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n");
  const size_t len = strlen_P(INDEX_HTML);
  char buf[1024];
  for (size_t pos = 0; pos < len; pos += sizeof(buf)) {
    size_t n = min(sizeof(buf), len - pos);
    memcpy_P(buf, INDEX_HTML + pos, n);
    c.write((const uint8_t*)buf, n);
  }
}

String statusJson() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  String id = "RA-" + mac.substring(8);
  String j = "{\"angle\":" + String(servoAngle);
  j += ",\"closed\":" + String(CLOSED_ANGLE);
  j += ",\"open\":" + String(OPEN_ANGLE);
  j += ",\"pin\":" + String(servoPin);
  j += ",\"id\":\"" + id + "\"";
  j += ",\"ssid\":\"" + WiFi.SSID() + "\"";
  j += ",\"rssi\":" + String(WiFi.RSSI());
  j += ",\"ip\":\"" + WiFi.localIP().toString() + "\"}";
  return j;
}

// ---------- setup ----------
void setup() {
  Serial.begin(115200);

  // Servo first, so the gate holds its default position right away
  myservo.attach(servoPin);
  myservo.write(servoAngle);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected.");
  Serial.print("ESP32 IP address: ");
  Serial.println(WiFi.localIP());
  Serial.println("Open http://" + WiFi.localIP().toString() + " in a browser on the same network.");

  server.begin();
}

// ---------- main loop ----------
void loop() {
  // Reconnect if Wi-Fi drops
  static unsigned long lastCheck = 0;
  if (millis() - lastCheck > 10000) {
    lastCheck = millis();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi lost, reconnecting...");
      WiFi.disconnect();
      WiFi.begin(ssid, password);
    }
  }

  WiFiClient client = server.available();
  if (!client) return;

  // Wait briefly for the request
  unsigned long t = millis();
  while (client.connected() && !client.available() && millis() - t < 1000) delay(1);
  if (!client.available()) { client.stop(); return; }

  String request = client.readStringUntil('\r');   // e.g. "GET /servo?angle=110 HTTP/1.1"

  // Discard the remaining headers
  t = millis();
  while (client.available() && millis() - t < 200) client.read();

  if (request.indexOf("/servo?angle=") != -1) {
    // Same endpoint as before, now with a validated JSON reply
    int s = request.indexOf("angle=") + 6;
    int e = request.indexOf(' ', s);
    String v = (e < 0) ? request.substring(s) : request.substring(s, e);
    v.trim();
    bool valid = v.length() > 0 && v.length() <= 3;
    for (unsigned int i = 0; i < v.length() && valid; i++) if (!isDigit(v[i])) valid = false;
    int angle = valid ? v.toInt() : -1;

    if (angle >= 0 && angle <= 180) {
      servoAngle = angle;
      myservo.write(servoAngle);
      Serial.println("Servo angle: " + String(servoAngle));
      sendJson(client, 200, "{\"ok\":true,\"angle\":" + String(servoAngle) + "}");
    } else {
      sendJson(client, 400, "{\"ok\":false,\"error\":\"Angle must be a whole number from 0 to 180\"}");
    }
  }
  else if (request.startsWith("GET /status")) {
    sendJson(client, 200, statusJson());
  }
  else if (request.startsWith("GET / ") || request.startsWith("GET /index")) {
    sendPage(client);
  }
  else if (request.startsWith("GET /favicon")) {
    client.print("HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n");
  }
  else {
    sendJson(client, 404, "{\"ok\":false,\"error\":\"Not found\"}");
  }

  client.flush();
  client.stop();
}