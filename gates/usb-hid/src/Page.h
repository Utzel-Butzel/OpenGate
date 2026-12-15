#pragma once
const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>USB HID to WiFi · OpenGate</title>
<link rel="icon" href="data:,">
<style>
*{box-sizing:border-box}body{max-width:780px;margin:6vh auto;padding:0 18px 4rem;background:#f4f6f7;color:#15242b;font:16px/1.45 system-ui,sans-serif}
header,.row{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px}
header{margin-bottom:28px}strong{font-weight:650}h1{font-size:clamp(26px,5vw,36px);letter-spacing:-.04em;margin:4px 0}
h2{font-size:19px;margin:0}small,p{color:#51616a;font-size:14px}p{margin:8px 0 16px}
section{padding:clamp(16px,4vw,26px);background:white;border:1px solid #dce2e5;border-radius:16px;margin:14px 0}
label{display:block;font-size:14px;font-weight:600}input,select,button{font:inherit;border:1px solid #c9d2d6;padding:11px 13px;border-radius:9px;color:inherit;background:white}
input,select{width:100%;margin:5px 0 14px;font-size:16px}button{cursor:pointer;font-weight:600;font-size:14px}
button:hover{border-color:#127162}button:disabled{opacity:.5;cursor:default}
.primary,[aria-pressed=true]{color:white;background:#09675b;border-color:#09675b}
#mode{font-size:13px;border-radius:30px;background:#dfe6ea;padding:6px 12px;font-weight:650}
#mode.active{background:#c9f3dc;color:#065542}#error{color:#962a1a}
#monitor{margin:18px 0 6px;padding:18px;border-radius:10px;color:#dcfff8;background:#112e30;overflow-wrap:anywhere}
#held{font:600 22px/1.5 ui-monospace,monospace}#event{color:#aed4cd;font:14px/1.5 ui-monospace,monospace;margin-top:8px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,210px),1fr));gap:0 16px}
fieldset{border:0;margin:0;padding:0;min-width:0}fieldset:disabled{opacity:.65}
</style>
<header><div><strong>OpenGate</strong><h1>USB HID to WiFi</h1></div><span id="mode">Locked</span></header>
<div id="error" role="alert"></div>
<section id="login"><form id="unlock">
<h2>Connect to this board</h2>
<p>Open the UART monitor at 115200 baud and tap RESET. Copy the new token printed at startup. Use a trusted LAN. Traffic is unencrypted.</p>
<label>Board token<input id="token" type="password" maxlength="32" minlength="32" required autocomplete="off"></label>
<button class="primary">Unlock</button></form></section>
<main hidden id="panel">
<section><div class="row"><h2 id="usb"></h2><small id="socket"></small></div>
<p>Actions send only saved messages. Live also shares all input with authenticated clients. Stop before typing anything private. Closing this page leaves the selected mode active.</p>
<div class="row" style="justify-content:flex-start">
<button data-mode="off">Stop</button><button data-mode="actions">Actions only</button><button data-mode="live">Go live</button></div>
<div id="monitor" hidden><div id="held"></div><div id="event"></div></div>
<p id="stats"></p></section>
<section><div class="row"><h2>Actions</h2><small id="result" role="status"></small></div>
<p>Use a key, button or wheel direction as a trigger. To learn its name, go live and press it once. Stop input to save or clear a slot.</p>
<form id="rule" autocomplete="off">
<div class="grid"><label>Slot<select id="slot" name="slot"></select></label>
<label>Trigger<input id="trigger" name="trigger" required maxlength="15" pattern="[A-Za-z0-9]+" placeholder="F5 or MouseLeft"></label></div>
<button type="button" id="learn" hidden>Use last press</button>
<fieldset id="editor">
<label>Action<select id="kind"><option value="http">HTTP POST</option><option value="mqtt">MQTT publish</option></select></label>
<div id="mqtt" hidden>
<label>Broker IPv4 · port 1883<input name="broker" placeholder="192.168.1.20" maxlength="15"></label>
<div class="grid"><label>Username (optional)<input name="user" maxlength="48"></label>
<label>Password (optional)<input name="password" type="password" maxlength="64"></label></div></div>
<label><span id="destination">Local webhook URL</span><input id="target" name="target" required maxlength="160" placeholder="http://192.168.1.20:8080/light"></label>
<label>Message<input name="payload" maxlength="160" placeholder="toggle"></label>
<small>Use a private IPv4 address. Saving replaces the slot. The board keeps credentials in flash. Saved targets and credentials are omitted from status responses.</small>
<div class="row" style="margin-top:16px"><button class="primary">Save action</button><button type="button" id="clear">Clear slot</button></div>
</fieldset></form></section></main>
<script>
const $=id=>document.getElementById(id)
let token='', socket, last='', mode='', busy=false
async function api(path,body){
  const res=await fetch(path,{headers:{'X-OpenGate-Token':token},method:body?'POST':'GET',
    body:body?new URLSearchParams(body):undefined,cache:'no-store',signal:AbortSignal.timeout(5000)})
  if(!res.ok){
    if(res.status===401){token='';$('panel').hidden=true;$('login').hidden=false;$('mode').textContent='Locked';closeStream()}
    throw Error(await res.text())
  }
  return res.json()
}
function closeStream(){
  if(socket){socket.onopen=socket.onclose=socket.onmessage=null;socket.close();socket=null}
  $('monitor').hidden=$('learn').hidden=true
  $('socket').textContent=$('held').textContent=$('event').textContent=last=''
}
function showState(s){
  $('held').textContent=[...s.modifiers,...s.keys,...s.buttons].join(' + ')||'No keys held'
}
function openStream(){
  socket=new WebSocket('ws://'+location.hostname+':81/')
  $('socket').textContent='Connecting…'
  socket.onopen=()=>socket.send(token)
  socket.onclose=()=>{socket=null;$('socket').textContent='Reconnecting…'}
  socket.onmessage=e=>{
    const v=JSON.parse(e.data)
    $('socket').textContent='Live stream'
    showState(v)
    $('event').textContent=v.type==='move'?'Δx '+v.dx+'   Δy '+v.dy:
      v.type==='state'?'Waiting for input':v.type+' · '+v.key+(v.wheel?' · '+v.wheel:'')
    if(['keydown','mousedown','wheel'].includes(v.type)){
      last=v.key
      $('learn').hidden=false
      $('learn').textContent='Use '+last+' as trigger'
    }
  }
}
function render(s){
  $('login').hidden=true
  mode=s.mode
  $('mode').textContent=({off:'Stopped',actions:'Actions only',live:'Live input'})[mode]
  $('mode').classList.toggle('active',mode!=='off')
  $('usb').textContent=s.usb+(s.wheel?' · Wheel supported':'')
  $('stats').textContent=s.result+' · '+s.dropped+' dropped reports · '+s.missed+' missed actions'
  document.querySelectorAll('[data-mode]').forEach(b=>{
    b.setAttribute('aria-pressed',mode===b.dataset.mode)
    b.disabled=b.dataset.mode!=='off'&&s.device==='none'
  })
  $('editor').disabled=mode!=='off'
  s.rules.forEach((r,i)=>{
    const text=(i+1)+' · '+(r.trigger?r.trigger+' / '+r.kind.toUpperCase():'Empty')
    if(!$('slot').options[i])$('slot').add(new Option(text,i+1))
    else if($('slot').options[i].text!==text)$('slot').options[i].text=text
  })
  if(mode==='live'){
    $('monitor').hidden=false
    if(!socket){showState(s);openStream()}
  }else closeStream()
  $('panel').hidden=false
}
async function refresh(){
  if(!token||busy)return
  busy=true
  try{render(await api("/status"))}
  catch(e){closeStream();$('error').textContent=e.message;if(token)$('mode').textContent='Offline'}
  finally{busy=false}
}
async function update(path,body){
  $('error').textContent=$('result').textContent=''
  try{
    await api(path,body)
    if(path==='/rule'){$('result').textContent=body.clear?'Slot cleared':'Action saved';$('rule').elements.password.value=''}
  }catch(e){$('error').textContent=e.message}
  await refresh()
}
$('unlock').onsubmit=e=>{e.preventDefault();token=$('token').value;$('token').value='';$('error').textContent='';refresh()}
document.querySelectorAll('[data-mode]').forEach(b=>b.onclick=()=>update('/mode',{mode:b.dataset.mode}))
$('learn').onclick=()=>{$('trigger').value=last}
$('kind').onchange=()=>{
  const mqtt=$('kind').value==='mqtt'
  $('mqtt').hidden=!mqtt
  $('rule').elements.broker.required=mqtt
  $('destination').textContent=mqtt?'Topic':'Local webhook URL'
  $('target').placeholder=mqtt?'workshop/light':'http://192.168.1.20:8080/light'
}
$('rule').onsubmit=e=>{
  e.preventDefault()
  const data=Object.fromEntries(new FormData(e.target))
  if($('kind').value==='http'){
    delete data.broker
    delete data.user
    delete data.password
  }
  update('/rule',data)
}
$('clear').onclick=()=>update('/rule',{slot:$('slot').value,clear:1})
setInterval(refresh,2000)
</script></html>)HTML";
