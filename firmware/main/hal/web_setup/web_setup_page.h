// The web setup page: one embedded file. Theme: AgentChan Night Lab, light first, dark follows the phone.
// Roles and values come from AgentChan/DESIGN.md; one accent (Save). Fonts fall back to the system's.
#pragma once

namespace web_setup {

inline constexpr char kPage[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>StackChan</title>
<style>
:root{--bg:#fcfdfe;--surface:#fff;--border:#d1d5dd;--text:#1e1f23;--muted:#565b64;--accent:#00976d;--accent-text:#006c4d;--accent-subtle:#d0fce7;--bad:#c0392b;--r:10px}
@media(prefers-color-scheme:dark){:root{--bg:#0e1013;--surface:#16191d;--border:#2a2f36;--text:#e8eaed;--muted:#9aa1ab;--accent:#00c28c;--accent-text:#5ee0b4;--accent-subtle:#0b2a21;--bad:#ff7a6b}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.4 "Space Grotesk",system-ui,sans-serif;padding:16px;max-width:560px;margin-inline:auto}
h1{font-size:20px;margin:4px 0 16px;display:flex;align-items:center;gap:8px}
.card{background:var(--surface);border:1px solid var(--border);border-radius:var(--r);padding:16px;margin-bottom:12px}
.card h2{font-size:14px;margin:0 0 12px;color:var(--muted);display:flex;align-items:center;gap:8px;font-weight:600;text-transform:uppercase;letter-spacing:.06em}
svg{width:20px;height:20px;stroke:currentColor;fill:none;stroke-width:2;stroke-linecap:round;stroke-linejoin:round;flex:none}
label{display:block;font-size:12px;color:var(--muted);margin:10px 0 4px}
input:not([type=checkbox]),select{width:100%;min-height:44px;padding:8px 12px;border:1px solid var(--border);border-radius:8px;background:var(--bg);color:var(--text);font:15px "JetBrains Mono",ui-monospace,monospace}
input[type=checkbox]{width:22px;height:22px;accent-color:var(--accent)}
select{font:15px "JetBrains Mono",ui-monospace,monospace;background:var(--bg);color:var(--text)}
input:focus,select:focus{outline:2px solid var(--accent);outline-offset:-1px}
.row{display:flex;gap:8px}.row>*{flex:1}
.bar{display:flex;gap:8px;align-items:center;margin-top:14px}
button{min-height:44px;min-width:44px;padding:0 16px;border-radius:8px;border:1px solid var(--border);background:var(--surface);color:var(--text);font:inherit;display:inline-flex;align-items:center;justify-content:center;gap:6px;cursor:pointer}
button.save{background:var(--accent);border-color:var(--accent);color:#fff}
button:disabled{opacity:.5}
button:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
.acts>button:not(#b_test){flex:1}
.tool{border-top:1px solid var(--border);margin-top:8px;padding-top:8px}.tool .bar{margin-top:0;justify-content:space-between}.tool input{margin-top:8px}.tool .pill{display:block}
.status{text-align:center}.status>:not(:empty){display:block;margin-top:8px}
.pill{font:13px "JetBrains Mono",ui-monospace,monospace;color:var(--muted);min-width:0;overflow-wrap:anywhere}
.pill.ok{color:var(--accent-text)}.pill.no{color:var(--bad)}
.sw{display:flex;align-items:center;justify-content:space-between;min-height:44px}
.mono{font-family:"JetBrains Mono",ui-monospace,monospace;font-size:14px;overflow-wrap:anywhere}
[hidden]{display:none!important}
.code{font:600 36px "JetBrains Mono",ui-monospace,monospace;letter-spacing:.2em;text-align:center}
.code:not(:empty){margin-top:12px}
a{color:var(--accent-text);display:flex;align-items:center;justify-content:center;gap:6px;min-height:44px}
summary{display:flex;align-items:center;gap:8px;min-height:44px;margin-top:8px;color:var(--muted);font-size:14px;cursor:pointer;list-style:none}
summary::-webkit-details-marker{display:none}
details[open]>summary{color:var(--text)}
.tag{display:inline-block;padding:2px 8px;border-radius:99px;background:var(--accent-subtle);color:var(--accent-text);font-size:12px}
</style></head><body>
<h1><svg viewBox="0 0 24 24"><rect x="4" y="6" width="16" height="13" rx="3"/><circle cx="9" cy="12" r="1"/><circle cx="15" cy="12" r="1"/><path d="M12 3v3"/></svg>StackChan <span class="tag" id="ip"></span></h1>

<div class="card" id="brain"><h2 title="Brain & OTA: firmware/config OTA endpoint and optional AgentChan host"><svg viewBox="0 0 24 24"><path d="M12 3a4 4 0 0 0-4 4 4 4 0 0 0-3 6 4 4 0 0 0 3 6 4 4 0 0 0 8 0 4 4 0 0 0 3-6 4 4 0 0 0-3-6 4 4 0 0 0-4-4z"/></svg>Brain &amp; OTA</h2>
<label title="Address of the AgentChan computer. Empty and Pair: find it">Brain IP</label><input id="b_host" inputmode="url" autocapitalize="none" spellcheck="false" placeholder="192.168.1.10">
<div class="bar acts"><button class="save" id="p_go" title="Pair with AgentChan. Empty host: find it"><svg viewBox="0 0 24 24"><path d="M9 15l6-6M10 6l2-2a5 5 0 0 1 7 7l-2 2M14 18l-2 2a5 5 0 0 1-7-7l2-2"/></svg>Pair</button><button id="p_x" title="Cancel pairing" hidden><svg viewBox="0 0 24 24"><path d="M6 6l12 12M18 6L6 18"/></svg>Cancel</button><button id="b_save" title="Save"><svg viewBox="0 0 24 24"><path d="M5 3h11l3 3v15H5zM8 3v5h7V3M8 21v-7h8v7"/></svg>Save</button><button id="b_test" title="Test OTA"><svg viewBox="0 0 24 24"><path d="M3 12h4l3-7 4 14 3-7h4"/></svg></button></div>
<div class="status"><span class="pill" id="p_res"></span><span class="pill" id="b_res"></span></div>
<div class="code" id="p_code" title="Enter this code in AgentChan"></div>
<a id="p_link" target="_blank" rel="noopener" title="Open AgentChan to enter the code" hidden><svg viewBox="0 0 24 24"><path d="M14 4h6v6M20 4l-9 9M18 14v6H4V6h6"/></svg>AgentChan</a>
<details><summary title="Ports, path, token"><svg viewBox="0 0 24 24"><path d="M4 7h10M18 7h2M4 17h2M10 17h10M16 4v6M8 14v6"/></svg>Advanced</summary>
<label title="Empty = built from the Brain IP">OTA endpoint</label><input id="b_ota_url" inputmode="url" autocapitalize="none" spellcheck="false" placeholder="automatic">
<div class="row"><div><label title="Pairing API">API port</label><input id="b_port" inputmode="numeric"></div><div><label title="OTA port">OTA port</label><input id="b_ota" inputmode="numeric"></div></div>
<label>OTA path</label><input id="b_path" autocapitalize="none" spellcheck="false">
<label>Token</label><input id="b_tok" autocapitalize="none" spellcheck="false" placeholder=""></details></div>

<div class="card" id="voice"><h2 title="Xiaozhi Voice: websocket endpoint (empty = use OTA reply)"><svg viewBox="0 0 24 24"><rect x="9" y="3" width="6" height="11" rx="3"/><path d="M5 11a7 7 0 0 0 14 0M12 18v3"/></svg>Xiaozhi Voice</h2>
<label title="ws:// or wss:// endpoint; empty uses URL from OTA">Server URL</label><input id="v_url" inputmode="url" autocapitalize="none" spellcheck="false" placeholder="ws://192.168.1.10:8099/xiaozhi/v1/">
<label>Token</label><input id="v_tok" autocapitalize="none" spellcheck="false">
<div class="bar"><button id="v_test" title="Test"><svg viewBox="0 0 24 24"><path d="M5 12l5 5 9-10"/></svg></button><button class="save" id="v_save" title="Save"><svg viewBox="0 0 24 24"><path d="M5 12l5 5 9-10"/></svg>Save</button><span class="pill" id="v_res"></span></div></div>

<div class="card" id="api"><h2 title="Robot API: the brain calls the robot here"><svg viewBox="0 0 24 24"><path d="M8 9l-4 3 4 3M16 9l4 3-4 3M14 6l-4 12"/></svg>Robot API</h2>
<div class="sw"><span class="pill" id="a_state"></span><button id="a_sw" title="Switch"><svg viewBox="0 0 24 24"><path d="M12 3v9M6.3 7a8 8 0 1 0 11.4 0"/></svg></button></div>
<div class="mono" id="a_ep"></div><div class="mono" id="a_tok"></div>
<div class="bar"><button id="a_test" title="Test each tool"><svg viewBox="0 0 24 24"><path d="M5 12l5 5L20 7"/></svg>Test</button><span class="pill" id="a_res"></span></div>
<div id="a_tools"></div></div>

<div class="card" id="dev"><h2 title="Device"><svg viewBox="0 0 24 24"><rect x="7" y="2" width="10" height="20" rx="2"/><path d="M11 18h2"/></svg>Device</h2>
<label title="Screen brightness">Brightness</label><input id="d_br" type="range" min="10" max="100" step="5">
<label>Timezone</label><select id="d_tz"></select>
<label title="Switch off after this long idle (0 = never)">Idle off, minutes</label><input id="d_idle" type="number" min="0" max="60" step="5" inputmode="numeric">
<div class="sw"><span title="Also switch off while charging">Off while charging</span><input type="checkbox" id="d_chg"></div>
<div class="bar"><button class="save" id="d_save" title="Save"><svg viewBox="0 0 24 24"><path d="M5 12l5 5 9-10"/></svg>Save</button><span class="pill" id="d_res"></span></div></div>

<div class="card" id="aud"><h2 title="Audio"><svg viewBox="0 0 24 24"><path d="M4 9v6h4l5 4V5L8 9H4z"/><path d="M16.5 8.5a5 5 0 0 1 0 7M19 6a8.5 8.5 0 0 1 0 12"/></svg>Audio</h2>
<label title="Speaker volume">Volume</label><input id="u_vol" type="range" min="0" max="100" step="5">
<div class="sw"><span title="Device echo cancel. Off: the robot does not listen while it speaks, so no barge-in.">Echo cancel</span><input type="checkbox" id="u_aec"></div>
<div class="sw"><span title="Talk over the robot to stop it. Needs echo cancel.">Barge-in</span><input type="checkbox" id="u_barge"></div>
<div class="sw"><span title="Barge-in is deaf this long after the robot starts to speak (ms, 0 to 10000)">Barge-in gap (ms)</span><input type="number" id="u_barge_gap" min="0" max="10000" step="250" style="width:5em"></div>
<div class="sw"><span title="Mic gain while the robot speaks (dB, 0 to 37). Lower stops its own voice from clipping the mic.">Mic while speaking (dB)</span><input type="number" id="u_mic_speak" min="0" max="37" step="1" style="width:5em"></div>
<div class="sw"><span title="Mic gain the rest of the time (dB, 0 to 37)">Mic while silent (dB)</span><input type="number" id="u_mic_silent" min="0" max="37" step="1" style="width:5em"></div>
<div class="bar"><button class="save" id="u_save" title="Save"><svg viewBox="0 0 24 24"><path d="M5 12l5 5 9-10"/></svg>Save</button><span class="pill" id="u_res"></span></div></div>

<div class="card" id="mot"><h2 title="Servo limits per mode: top speed (deg/s) and acceleration (deg/s2). Higher is faster but the servos leak noise into the head pads."><svg viewBox="0 0 24 24"><path d="M4 12h16M14 6l6 6-6 6"/></svg>Motion limits</h2>
<div class="row"><div><label>Mode</label></div><div><label title="Top speed, deg/s (10 to 300)">Speed °/s</label></div><div><label title="Acceleration, deg/s2 (10 to 2000)">Accel °/s²</label></div></div>
<div class="row"><div><span title="Standby, nothing in view">Idle</span></div><div><input type="number" id="m_idle_s" min="10" max="300" step="5" inputmode="numeric"></div><div><input type="number" id="m_idle_a" min="10" max="2000" step="10" inputmode="numeric"></div></div>
<div class="row"><div><span title="Listening, thinking or speaking">Talk</span></div><div><input type="number" id="m_talk_s" min="10" max="300" step="5" inputmode="numeric"></div><div><input type="number" id="m_talk_a" min="10" max="2000" step="10" inputmode="numeric"></div></div>
<div class="row"><div><span title="Following a face">Face</span></div><div><input type="number" id="m_face_s" min="10" max="300" step="5" inputmode="numeric"></div><div><input type="number" id="m_face_a" min="10" max="2000" step="10" inputmode="numeric"></div></div>
<div class="row"><div><span title="Following a hand or object">Object</span></div><div><input type="number" id="m_object_s" min="10" max="300" step="5" inputmode="numeric"></div><div><input type="number" id="m_object_a" min="10" max="2000" step="10" inputmode="numeric"></div></div>
<div class="row"><div><span title="Looking for a face">Search</span></div><div><input type="number" id="m_search_s" min="10" max="300" step="5" inputmode="numeric"></div><div><input type="number" id="m_search_a" min="10" max="2000" step="10" inputmode="numeric"></div></div>
<div class="bar"><button class="save" id="m_save" title="Save"><svg viewBox="0 0 24 24"><path d="M5 12l5 5 9-10"/></svg>Save</button><span class="pill" id="m_res"></span></div></div>

<div class="card" id="beh"><h2 title="Behaviour"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"/><path d="M8 14s1.5 2 4 2 4-2 4-2M9 9h.01M15 9h.01"/></svg>Behaviour</h2>
<div class="sw"><span title="Moves by itself when idle">Standby moves</span><input type="checkbox" id="h_standby"></div>
<div class="sw"><span title="Twice as often">Lively</span><input type="checkbox" id="h_lively"></div>
<div class="sw"><span title="Dim the screen in the dark">Auto-dim</span><input type="checkbox" id="h_dim"></div>
<div class="sw"><span title="Hide everything but alerts at night">Night dim</span><input type="checkbox" id="h_night"></div>
<div class="sw"><span title="After 2 minutes without interaction the robot stays silent on its own (no agent chime). Touch, wave, wake word or a screen tap ends it.">No talking when idle</span><input type="checkbox" id="h_quiet"></div>
<div class="sw"><span title="Seconds without interaction before it stops talking on its own (10 to 3600)">Quiet after (s)</span><input type="number" id="h_quiet_secs" min="10" max="3600" step="10" style="width:5em"></div>
<div class="sw"><span title="Show what it says">Subtitles</span><input type="checkbox" id="h_subs"></div>
<div class="sw"><span title="Camera and face following. Runs slower when idle; off frees RAM.">Face tracking</span><input type="checkbox" id="h_face"></div>
<div class="sw"><span title="Target face analysis rate (0.5 to 5 Hz). Lower leaves more CPU and PSRAM bandwidth for audio.">Face rate (Hz)</span><input type="number" id="h_face_hz" min="0.5" max="5" step="0.5" style="width:5em"></div>
<div class="sw"><span title="Hand wave notifies the agent / ends quiet mode. Off uses motion tracking and close-object curiosity instead (alarms still stop).">Wave triggers interaction</span><input type="checkbox" id="h_wave_interact"></div>
<div class="sw"><span title="Every 30 s while idle the robot takes a photo and asks the brain. A remark back within 10 s opens speech mode. Off by default.">Idle snapshot</span><input type="checkbox" id="h_idle_snapshot"></div>
<div class="sw"><span title="After an idle-snapshot remark opens speech, tracking keeps running for 10 s instead of pausing. On by default.">Keep tracking in glance talk</span><input type="checkbox" id="h_glance_keep"></div>
<div class="sw"><span title="Show the colour tracker camera view on the screen. Off at every boot.">Tracking view</span><input type="checkbox" id="h_debug_view"></div>
<div class="bar"><button class="save" id="h_save" title="Save"><svg viewBox="0 0 24 24"><path d="M5 12l5 5 9-10"/></svg>Save</button><span class="pill" id="h_res"></span></div></div>

<div class="card" id="net"><h2 title="Network: fixed IP"><svg viewBox="0 0 24 24"><path d="M2 9a15 15 0 0 1 20 0M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0M12 19.5h.01"/></svg>Network</h2>
<div class="sw"><span title="Off = the router picks the address (DHCP)">Fixed IP</span><input type="checkbox" id="n_fixed"></div>
<div id="n_f"><label>IP</label><input id="n_ip" inputmode="decimal" autocapitalize="none">
<label>Mask</label><input id="n_mask" inputmode="decimal" autocapitalize="none">
<label>Gateway</label><input id="n_gw" inputmode="decimal" autocapitalize="none">
<label title="Empty = the gateway answers">DNS</label><input id="n_dns" inputmode="decimal" autocapitalize="none"></div>
<div class="bar"><button class="save" id="n_save" title="Save"><svg viewBox="0 0 24 24"><path d="M5 12l5 5 9-10"/></svg>Save</button><span class="pill" id="n_res"></span></div></div>

<div class="card"><h2 title="Back to the M5 cloud"><svg viewBox="0 0 24 24"><path d="M3 12a9 9 0 1 0 3-6.7L3 8M3 3v5h5"/></svg>M5 cloud</h2>
<div class="bar"><button id="m5" title="Use M5 cloud"><svg viewBox="0 0 24 24"><path d="M3 12a9 9 0 1 0 3-6.7L3 8M3 3v5h5"/></svg></button><span class="pill" id="m5_res"></span></div></div>

<script>
const $=i=>document.getElementById(i);
let K=new URLSearchParams(location.search).get('k')||localStorage.getItem('k')||'';
if(location.search){localStorage.setItem('k',K);history.replaceState(null,'','/')}
async function api(p,b){
  const r=await fetch('/api/'+p,{method:b?'POST':'GET',headers:{'X-Key':K,'Content-Type':'application/json'},body:b?JSON.stringify(b):undefined});
  let j={};try{j=await r.json()}catch(e){}
  if(r.status==401||r.status==403){j.error=j.error||'locked';localStorage.removeItem('k')}
  return Object.assign({http:r.status},j)
}
function res(id,r,okText){const e=$(id);e.className='pill '+(r.ok?'ok':'no');e.textContent=r.ok?(okText||'ok'):(r.error||'failed')}
function busy(id,on){$(id).disabled=on}
async function load(){
  const s=await api('state');
  if(s.error){document.body.insertAdjacentHTML('beforeend','<p class="pill no">'+s.error+'</p>');return}
  $('ip').textContent=s.ip;
  brainView(s.brain);api('pair').then(p=>{if(p.step==='searching'||p.step==='waiting')pairView(p)});
  $('v_url').value=s.voice.url;$('v_tok').placeholder=s.voice.token_set?'saved':'';
  apiView(s.api);$('d_br').value=s.screen.brightness;fill(s);
}
function brainView(b){
  const u=(b.ota_url||'').match(/^http:\/\/([^\/:]+):(\d+)\/xiaozhi\/ota\/$/);
  const host=b.host||(u?u[1]:''),ota=!b.host&&u?+u[2]:b.ota_port;
  $('b_host').value=host;$('b_port').value=b.port;$('b_ota').value=ota;$('b_path').value=b.ota_path;$('b_tok').placeholder=b.token_set?'saved':'';
  $('b_ota_url').value=host&&b.ota_url==='http://'+host+':'+ota+b.ota_path?'':b.ota_url||'';
}
// Only the IP is needed; a pasted port or URL is taken apart.
function tidyHost(){
  const m=$('b_host').value.trim().replace(/^[a-z]+:\/\//i,'').match(/^([^\/:]*)(?::(\d+))?/);
  $('b_host').value=m[1];if(m[2])$('b_port').value=$('b_ota').value=m[2];
}
$('b_host').oninput=()=>$('b_ota_url').value='';
$('b_host').onchange=tidyHost;
let pt;
function pairView(p){
  const run=p.step==='searching'||p.step==='waiting';
  $('p_go').hidden=run;$('p_x').hidden=!run;
  $('p_code').textContent=p.step==='waiting'?p.code:'';
  $('p_link').hidden=p.step!=='waiting';$('p_link').href='http://'+p.host+':'+p.port+'/#settings/robots';
  const why={expired:'code expired',busy:'brain busy',unreachable:'brain unreachable'};
  const t={searching:'searching…',waiting:'waiting for the code',notfound:'no brain found, type its IP',paired:'paired '+p.device+', restart robot',failed:why[p.why]||'failed'};
  const e=$('p_res');e.textContent=t[p.step]||'';e.className='pill '+(p.step==='paired'?'ok':p.step==='failed'||p.step==='notfound'?'no':'');
  clearTimeout(pt);if(run)pt=setTimeout(pairPoll,1000);
  if(p.step==='paired')api('state').then(s=>{if(s.brain)brainView(s.brain)});
}
async function pairPoll(){
  let p;try{p=await api('pair')}catch(e){pt=setTimeout(pairPoll,2000);return}
  if(p.error){res('p_res',p);$('p_go').hidden=false;$('p_x').hidden=true;$('p_code').textContent='';$('p_link').hidden=true;return}
  pairView(p);
}
function apiView(a){
  $('a_state').textContent=a.tripped?'off, 3 bad tokens':(a.on?'on':'off');$('a_state').className='pill '+(a.on?'ok':a.tripped?'no':'');
  $('a_ep').textContent=a.on?'POST http://'+a.addr+'/mcp':'';$('a_tok').textContent=a.on?a.token:'';
}
const bodyB=()=>(tidyHost(),{ota_url:$('b_ota_url').value.trim(),host:$('b_host').value.trim(),port:+$('b_port').value,ota_port:+$('b_ota').value,ota_path:$('b_path').value.trim(),token:$('b_tok').value.trim()});
const bodyV=()=>({url:$('v_url').value.trim(),token:$('v_tok').value.trim()});
async function act(btn,res_id,path,body,okText){busy(btn,1);$(res_id).textContent='…';$(res_id).className='pill';try{res(res_id,await api(path,body),okText)}catch(e){res(res_id,{error:'no answer'})}busy(btn,0)}
$('b_test').onclick=()=>($('p_res').textContent='',act('b_test','b_res','brain/test',bodyB(),'reachable'));
$('b_save').onclick=()=>($('p_res').textContent='',act('b_save','b_res','brain/save',bodyB(),'saved'));
$('p_go').onclick=async()=>{
  busy('p_go',1);$('b_res').textContent='';
  try{const r=await api('pair/start',bodyB());if(r.ok)await pairPoll();else res('p_res',r)}catch(e){res('p_res',{error:'no answer'})}
  busy('p_go',0)
};
$('p_x').onclick=async()=>{clearTimeout(pt);await api('pair/cancel',{});pairView({step:'idle'})};
$('v_test').onclick=()=>act('v_test','v_res','voice/test',bodyV(),'handshake ok');
$('v_save').onclick=()=>act('v_save','v_res','voice/save',bodyV(),'saved');
$('m5').onclick=()=>act('m5','m5_res','m5',{},'M5 cloud active');
$('a_sw').onclick=async()=>{const on=$('a_state').textContent!=='on';apiView(await api('api',{on}))};
const rpc=(method,params)=>api('api/rpc',{jsonrpc:'2.0',id:1,method,params});
const why=r=>(r.error&&r.error.message)||r.error||'failed';
function toolRow(t){
  const p=(t.inputSchema&&t.inputSchema.properties)||{},keys=Object.keys(p);
  const d=document.createElement('div');d.className='tool';
  d.innerHTML='<div class="bar"><span class="mono"></span><button title="Run"><svg viewBox="0 0 24 24"><path d="M8 5l11 7-11 7z"/></svg></button></div><span class="pill"></span>';
  const name=d.querySelector('.mono'),b=d.querySelector('button'),out=d.querySelector('.pill');
  name.textContent=t.name.replace(/^self\./,'');name.title=t.description||'';
  let i;
  if(keys.length){
    i=document.createElement('input');i.placeholder=keys.join(', ');i.title='Arguments (JSON)';
    d.insertBefore(i,out)
  }
  b.onclick=async()=>{
    let args={};
    try{if(i&&i.value.trim())args=JSON.parse(i.value)}catch(e){out.className='pill no';out.textContent='arguments: bad JSON';return}
    b.disabled=true;out.className='pill';out.textContent='…';
    try{
      const r=await rpc('tools/call',{name:t.name,arguments:args}),c=r.result;
      out.className='pill '+(c&&!c.isError?'ok':'no');
      out.textContent=c?(c.content||[]).map(x=>x.text).join(' ')||'ok':why(r)
    }catch(e){out.className='pill no';out.textContent='no answer'}
    b.disabled=false
  };
  return d
}
$('a_test').onclick=async()=>{
  busy('a_test',1);$('a_tools').textContent='';$('a_res').className='pill';$('a_res').textContent='…';
  try{
    let cursor='',n=0;
    do{
      const r=await rpc('tools/list',cursor?{cursor}:{});
      if(!r.result)throw Error(why(r));
      r.result.tools.forEach(x=>{$('a_tools').appendChild(toolRow(x));n++});
      cursor=r.result.nextCursor||''
    }while(cursor);
    res('a_res',{ok:1},n+' tools')
  }catch(e){res('a_res',{error:e.message})}
  busy('a_test',0)
};
let t;$('d_br').oninput=e=>{clearTimeout(t);t=setTimeout(()=>api('screen',{brightness:+e.target.value}),200)};
function fill(s){
  const d=s.device;$('d_idle').value=d.idle_min;$('d_chg').checked=d.charge_off;
  $('d_tz').innerHTML=d.tz_list.map(t=>'<option value="'+t[1]+'">'+t[0]+'</option>').join('');$('d_tz').value=d.tz;
  const h=s.behaviour;['standby','lively','dim','night','quiet','subs','face','wave_interact','idle_snapshot','glance_keep','debug_view'].forEach(k=>$('h_'+k).checked=h[k]);$('h_quiet_secs').value=h.quiet_secs;$('h_face_hz').value=h.face_hz;
  const m=s.motion;['idle','talk','face','object','search'].forEach(k=>{$('m_'+k+'_s').value=m[k][0];$('m_'+k+'_a').value=m[k][1]});
  const u=s.audio;$('u_vol').value=u.volume;$('u_aec').checked=u.aec;$('u_barge').checked=u.barge;['barge_gap','mic_speak','mic_silent'].forEach(k=>$('u_'+k).value=u[k]);
  const n=s.net;$('n_fixed').checked=n.fixed;['ip','mask','gw','dns'].forEach(k=>$('n_'+k).value=n[k]);netView();
}
function netView(){$('n_f').style.display=$('n_fixed').checked?'':'none'}
$('n_fixed').onchange=netView;
$('d_save').onclick=()=>act('d_save','d_res','device',{tz:$('d_tz').value,idle_min:+$('d_idle').value,charge_off:$('d_chg').checked},'saved');
$('h_save').onclick=()=>act('h_save','h_res','behaviour',Object.assign(Object.fromEntries(['standby','lively','dim','night','quiet','subs','face','wave_interact','idle_snapshot','glance_keep','debug_view'].map(k=>[k,$('h_'+k).checked])),{quiet_secs:+$('h_quiet_secs').value,face_hz:+$('h_face_hz').value}),'saved');
$('m_save').onclick=()=>act('m_save','m_res','motion',Object.fromEntries(['idle','talk','face','object','search'].map(k=>[k,[+$('m_'+k+'_s').value,+$('m_'+k+'_a').value]])),'saved');
$('u_save').onclick=()=>act('u_save','u_res','audio',{volume:+$('u_vol').value,aec:$('u_aec').checked,barge:$('u_barge').checked,barge_gap:+$('u_barge_gap').value,mic_speak:+$('u_mic_speak').value,mic_silent:+$('u_mic_silent').value},'saved');
$('n_save').onclick=()=>act('n_save','n_res','net',{fixed:$('n_fixed').checked,ip:$('n_ip').value.trim(),mask:$('n_mask').value.trim(),gw:$('n_gw').value.trim(),dns:$('n_dns').value.trim()},'saved, the address may change');
load();
</script></body></html>)HTML";

}  // namespace web_setup
