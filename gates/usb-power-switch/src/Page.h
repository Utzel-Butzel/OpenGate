#pragma once

const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>USB Power Switch · OpenGate</title>
<style>
*{box-sizing:border-box}body{max-width:480px;margin:0 auto;padding:10vh 20px;background:#f3f5fa;color:#162338;font:16px/1.5 system-ui}
small{font-weight:700;letter-spacing:.14em;color:#3159ce}h1{font-size:clamp(1.7rem,7vw,2.2rem);margin:.2em 0 .7em}
section{padding:24px;border:1px solid #dfe4ed;border-radius:20px;background:white}
output{display:block;font-weight:650;font-size:1.75rem}output[data-on=true]{color:#08724b}
p{color:#495975}section p{margin:.5em 0 1.4em}div{display:flex;gap:12px}
button{flex:1;padding:16px 4px;border:0;border-radius:12px;background:#224bd0;color:white;cursor:pointer;font:600 1rem system-ui}
button+button{background:#192941}button:disabled{opacity:.45;cursor:default}
</style>
<main><small>OPENGATE</small><h1>USB Power Switch</h1>
<section><output aria-live="polite">Checking…</output>
<p id="note">Reading the switch state.</p>
<div><button id="on" disabled>Turn on</button><button id="off">Turn off</button></div></section>
<p>This shows the enable signal, not a voltage reading. Resetting the board or losing Wi-Fi turns the switch off.</p>
</main>
<script>
const state=document.querySelector('output'), note=document.querySelector('#note');
const on=document.querySelector('#on'), off=document.querySelector('#off');
let busy=false, pending;
async function update(action){
  if(busy) return;
  const controller=new AbortController();
  pending?.abort();
  pending=controller;
  if(action) {
    busy=true;
    on.disabled=off.disabled=true;
    state.textContent='Sending…';
  }
  const timer=setTimeout(()=>controller.abort(),4000);
  try {
    const options={signal:controller.signal,cache:'no-store'};
    if(action) Object.assign(options,{method:'POST',headers:{'X-OpenGate':'1'}});
    const response=await fetch(action?'/api/power/'+action:'/status',options);
    if(!response.ok && response.status!==409) throw Error();
    const data=await response.json();
    if(controller!==pending) return;
    state.dataset.on=data.enabled;
    state.textContent=data.fault?'Fault · Off':data.enabled?'On':'Off';
    note.textContent=data.fault?'Disconnect the load and check the wiring. Press Turn off to clear the fault.':
      response.status===409?'Could not enable the switch. Check Wi-Fi.':'USB output · 5 V nominal';
    on.disabled=data.fault || data.enabled;
  } catch {
    if(controller!==pending) return;
    state.dataset.on=false;
    state.textContent='State unknown';
    note.textContent='Check Wi-Fi and the load. The output may still be on.';
    on.disabled=true;
  } finally {
    clearTimeout(timer);
    if(controller===pending){ busy=false; off.disabled=false; pending=null; }
  }
}
on.onclick=()=>update('on');
off.onclick=()=>update('off');
update();
setInterval(()=>{if(!pending) update()},3000);
</script></html>)HTML";
