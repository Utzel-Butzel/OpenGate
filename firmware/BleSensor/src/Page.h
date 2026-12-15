#pragma once
static const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>OpenGate · Sensors</title>
<style>
*{box-sizing:border-box}body{max-width:760px;margin:auto;padding:32px 18px;font:16px/1.5 system-ui;color:#172e32;background:#f2f6f5}
a,header{color:#006f5a}header{font-weight:750;display:flex;justify-content:space-between}
article,form{padding:18px;border:1px solid #d6e0de;border-radius:16px;background:white;margin-top:16px}
h1,h2,p{margin:6px 0}h1{margin-top:24px}h2{font-size:18px}p,label{color:#456069}
dl{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:15px;margin-bottom:0}
dt{font-size:14px;color:#456069}dd{font-size:23px;margin:0;font-variant-numeric:tabular-nums}
input,button{padding:10px;font:inherit;border:1px solid #638680;border-radius:8px;margin:8px 0;max-width:100%}
button{color:white;background:#006f5a;cursor:pointer}button+button{background:white;color:#006f5a}
output,label{display:block}
</style>
<header>OpenGate <a href="/status">JSON</a></header>
<h1 id="title">Bluetooth sensors</h1><p id="state" role="status">Connecting…</p>
<main></main>
<form><h2>Bluetooth address</h2><p id="filter"></p>
<label for="mac">Hold BOOT on the board while saving or clearing.</label>
<input id="mac" maxlength="17" placeholder="AA:BB:CC:DD:EE:FF" autocomplete="off">
<button>Save</button> <button type="button" id="clear">Clear</button><output></output></form>
<script>
const $=s=>document.querySelector(s), main=$('main')
const labels={
 temperature_C:['Temperature',' °C'],temperature_F:['Temperature',' °F'],humidity_percent:['Humidity',' %'],
 pressure_Pa:['Air pressure',' Pa'],battery_mV:['Battery',' mV'],tx_dBm:['Transmit power',' dBm'],
 x_mg:['Acceleration X',' mg'],y_mg:['Acceleration Y',' mg'],z_mg:['Acceleration Z',' mg'],
 movement_count:['Movement count',''],sequence:['Sequence',''],battery_percent:['Battery',' %'],
 voltage_V:['Voltage',' V'],charge_percent:['Charge',' %'],specific_gravity:['Specific gravity',' SG']
}
function add(parent,tag,text){
 const node=document.createElement(tag)
 node.textContent=text
 parent.append(node)
 return node
}
function show(s){
 const card=add(main,'article','')
 add(card,'h2',(s.color?s.color+' · ':'')+s.mac)
 add(card,'p',s.age_s+' s ago · '+s.rssi_dBm+' dBm')
 if(s.sensor_error)add(card,'p','Temperature and humidity unavailable. Check the sensor.')
 const grid=add(card,'dl','')
 for(const [key,[label,unit]] of Object.entries(labels)){
  if(s[key]===undefined)continue
  const cell=add(grid,'div','')
  add(cell,'dt',label)
  add(cell,'dd',s[key]+unit)
 }
}
let timer,request
async function refresh(){
 clearTimeout(timer)
 request?.abort()
 const current=request=new AbortController()
 const timeout=setTimeout(()=>current.abort(),6000)
 try{
  const response=await fetch('/status',{signal:current.signal})
  if(!response.ok)throw Error()
  const data=await response.json()
  if(request!==current)return
  $('#title').textContent=data.name
  $('#filter').textContent=data.filter?'Selected sensor · '+data.filter:
    data.requiresAddress?'Enter your monitor’s address.':'Listening for all matching sensors.'
  $('#state').textContent=!data.scanning?'Bluetooth scan unavailable. Restart the board.':
   data.requiresAddress&&!data.filter?'Setup required':data.sensors.length?'Live readings · Hidden after 60 s without an update':'Waiting for a broadcast…'
  main.replaceChildren()
  data.sensors.forEach(show)
 }catch{
  if(request!==current)return
  main.replaceChildren()
  $('#state').textContent='Connection lost. Retrying…'
 }finally{
  clearTimeout(timeout)
  if(request===current)timer=setTimeout(refresh,3000)
 }
}
async function configure(values){
 try{
  const r=await fetch('/sensor',{method:'POST',headers:{'X-OpenGate':'1'},body:new URLSearchParams(values)})
  $('output').textContent=await r.text()
  if(r.ok){$('#mac').value='';main.replaceChildren();refresh()}
 }catch{$('output').textContent='Could not reach the board.'}
}
$('form').onsubmit=e=>{e.preventDefault();configure({mac:$('#mac').value.trim()})}
$('#clear').onclick=()=>configure({forget:1})
refresh()
</script></html>)HTML";
