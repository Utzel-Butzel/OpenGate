#pragma once
const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Ulanzi D100H Dial · OpenGate</title><link rel="icon" href="data:,">
<style>
*{box-sizing:border-box}body{max-width:780px;margin:5vh auto;padding:0 16px 3rem;background:#f4f6f7;color:#15242b;font:16px/1.45 system-ui,sans-serif}
header,.row{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px}
h1{font-size:clamp(25px,5vw,36px);letter-spacing:-.04em;margin:3px 0}h2{font-size:19px;margin:0}
small,p{color:#51616a;font-size:14px}p{margin:8px 0 15px}
section{padding:clamp(14px,4vw,24px);background:white;border:1px solid #dce2e5;border-radius:16px;margin:14px 0}
label{display:block;font-size:14px;font-weight:600}input,select,button{font:inherit;border:1px solid #c9d2d6;padding:10px 12px;border-radius:9px;color:inherit;background:white}
input,select{width:100%;margin:5px 0 14px;font-size:16px}button{cursor:pointer;font-weight:600;font-size:14px}
button:hover{border-color:#127162}button:disabled{opacity:.5;cursor:default}
.primary,[aria-pressed=true]{color:white;background:#09675b;border-color:#09675b}
#link{font-size:14px;border-radius:18px;background:#dfe6ea;padding:6px 12px;font-weight:650}
#link.active{background:#c9f3dc;color:#065542}
#controls{display:grid;grid-template-columns:repeat(5,1fr);gap:7px;margin:16px 0}
#controls button{padding:10px 2px}#controls span{display:block;font:12px/1.8 ui-monospace,monospace}
#controls .recent{box-shadow:inset 0 -4px #23be9e}
[role=status]{margin-top:12px;font-size:14px;color:#09675b}
[role=status]:empty{display:none}[role=status].error{color:#962a1a}
#stats{margin-bottom:0}fieldset{border:0;padding:0;margin:0;min-width:0}
@media(max-width:580px){#controls{grid-template-columns:repeat(2,1fr)}}
</style>
<header><div><strong>OpenGate</strong><h1>Ulanzi D100H Dial</h1></div><span id="link">Checking…</span></header>
<p>Hold <strong>BOOT</strong> on the board for pairing and settings changes. Use a trusted network. Traffic is unencrypted.</p>
<section><p id="help">Choose a free slot on the dial. Hold its Bluetooth button for three seconds until the light flashes. Keep other dials out of pairing mode.</p>
<div class="row"><button id="pair" disabled>Pair dial</button><button id="feedback" disabled>Tactile feedback</button></div>
<p id="ack"></p><div role="status" id="deviceNote"></div></section>
<section><div class="row"><h2 id="last">Waiting for input</h2><button id="learn" disabled>Use last input</button></div>
<div id="controls"></div><small id="result"></small><p id="stats"></p></section>
<section><h2 id="title">Assign action</h2>
<p>Select a control above. Saving replaces its action. Enter the full settings each time, including any broker password.</p>
<form id="editor" autocomplete="off">
<label>Action<select id="kind"><option value="http">HTTP POST</option><option value="mqtt">MQTT publish</option></select></label>
<fieldset id="mqtt" hidden disabled>
<label>Broker IPv4 · port 1883<input name="broker" placeholder="192.168.1.20" maxlength="15" required></label>
<label>Username (optional)<input name="user" maxlength="48" autocomplete="username"></label>
<label>Password (optional)<input name="password" type="password" maxlength="64" autocomplete="new-password"></label>
</fieldset>
<label><span id="targetLabel">Webhook URL</span><input id="target" name="target" placeholder="http://192.168.1.20:8123/api/webhook/scene" required maxlength="160"></label>
<label>Message<input name="payload" maxlength="160"></label>
<div class="row"><button class="primary" id="save" disabled>Save action</button><button type="button" id="clear" disabled>Clear action</button></div>
</form><div role="status" id="ruleNote"></div></section>
<script>
const $=id=>document.getElementById(id)
const labels={key1:'Key 1',key2:'Key 2',key3:'Key 3',key4:'Key 4',key5:'Key 5',key6:'Key 6',key7:'Key 7',press:'Dial press',cw:'↻ CW',ccw:'↺ CCW'}
let selected='key1', state
function choose(key){
  if(selected!==key)$('ruleNote').textContent=''
  selected=key
  $('title').textContent='Assign action · '+labels[key]
  for(const button of $('controls').children)button.setAttribute('aria-pressed',button.value===key)
  $('clear').disabled=state.controls[key].action==='off'
}
for(const [key,label] of Object.entries(labels)){
  const b=document.createElement('button')
  b.value=key
  b.append(label,document.createElement('span'))
  b.onclick=()=>choose(key)
  b.disabled=true
  $('controls').append(b)
}
async function refresh(){
  try{
    const response=await fetch('/status',{cache:'no-store'})
    if(!response.ok)throw Error()
    state=await response.json()
    $('link').textContent=state.bluetooth
    $('link').classList.toggle('active',state.connected)
    $('pair').textContent=state.paired?'Forget dial':'Pair dial'
    $('help').hidden=state.paired
    $('pair').disabled=$('feedback').disabled=$('save').disabled=false
    $('feedback').textContent='Turn feedback '+(state.haptic?'off':'on')
    $('ack').textContent='Tactile feedback '+(state.haptic?'on':'off')+(state.confirmed?' · confirmed':' · awaiting dial')
    $('last').textContent=state.last?'Last input · '+labels[state.last]:'Waiting for input'
    $('learn').disabled=!state.last
    $('result').textContent=state.result
    $('stats').textContent=state.sequence+' inputs · '+state.dropped+' dropped events · '+state.missed+' skipped actions'
    for(const b of $('controls').children){
      const c=state.controls[b.value]
      b.disabled=false
      b.lastChild.textContent=c.count+' · '+c.action.toUpperCase()
      b.classList.toggle('recent',state.last===b.value)
    }
    choose(selected)
  }catch{
    $('link').textContent='Board unreachable'
    $('link').classList.remove('active')
  }
  setTimeout(refresh,600)
}
async function post(path,data,message){
  const note=$(path==='/rule'?'ruleNote':'deviceNote')
  try{
    const response=await fetch(path,{method:'POST',headers:{'X-OpenGate':'1'},body:new URLSearchParams(data)})
    if(!response.ok)throw Error(await response.text())
    note.className=''
    note.textContent=message
    return true
  }catch(error){
    note.className='error'
    note.textContent=error.message
  }
}
$('pair').onclick=()=>{
  if(!state.paired)post('/pair',{},'Pairing requested. Watch the connection status.')
  else if(confirm('Forget this dial and restart the board? Saved actions will remain.'))post('/pair',{forget:1},'Restarting…')
}
$('feedback').onclick=()=>post('/haptic',{enabled:state.haptic?0:1},'Feedback preference saved.')
$('learn').onclick=()=>choose(state.last)
$('kind').onchange=()=>{
  const mqtt=$('kind').value==='mqtt'
  $('mqtt').disabled=$('mqtt').hidden=!mqtt
  $('targetLabel').textContent=mqtt?'Topic':'Webhook URL'
  $('target').placeholder=mqtt?'studio/level':'http://192.168.1.20:8123/api/webhook/scene'
  $('target').value=''
}
$('editor').onsubmit=async event=>{
  event.preventDefault()
  const data=new FormData($('editor'))
  data.set('trigger',selected)
  if(await post('/rule',data,labels[selected]+' saved.'))$('editor').elements.password.value=''
}
$('clear').onclick=()=>post('/rule',{trigger:selected,clear:1},labels[selected]+' cleared.')
refresh()
</script></html>)HTML";
