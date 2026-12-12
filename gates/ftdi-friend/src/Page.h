#pragma once
const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>FTDI Friend · OpenGate</title>
<style>
*{box-sizing:border-box}body{max-width:480px;margin:9vh auto;padding:0 20px;font:16px/1.5 system-ui;color:#172e47;background:#edf2f8}
small{letter-spacing:.14em;font-weight:650}h1{margin:.25em 0}section{background:white;border-radius:20px;padding:20px;margin-top:22px}
code{font:600 1.2rem monospace;overflow-wrap:anywhere}select,button{padding:12px;border:1px solid #c1ccdf;border-radius:10px;font:inherit;background:white}
button{color:white;background:#235bae;border-color:#235bae;cursor:pointer}a{color:inherit}label{display:block;margin-bottom:8px}p{color:#485d76}
</style><small>OPENGATE / SERIAL</small><h1>FTDI Friend</h1>
<output aria-live="polite">Checking USB…</output>
<section><code></code><p id="traffic"></p>
<form><label for="baud">Baud rate · 8N1</label>
<select id="baud"><option>9600</option><option>19200</option><option>38400</option><option>57600</option><option>115200</option></select>
<button>Apply</button></form>
<p>Changing speed disconnects the current TCP client. Restarting restores 9600 baud.</p>
<a href="/status">View JSON</a></section>
<script>
const speed=document.querySelector('select'), state=document.querySelector('output'), traffic=document.querySelector('#traffic');
let first=true;
async function refresh(){
  try{
    const s=await (await fetch('/status',{cache:'no-store',signal:AbortSignal.timeout(3000)})).json();
    document.querySelector('code').textContent=location.hostname+':'+s.port;
    state.textContent=s.state+(s.baud?' · '+s.baud+' baud':'');
    traffic.textContent='From USB '+s.from_usb+' B · To USB '+s.to_usb+' B';
    if(first) speed.value=s.requested;
    first=false;
  }catch{state.textContent='Gate unreachable';traffic.textContent='';}
  setTimeout(refresh,1000);
}
document.querySelector('form').onsubmit=async e=>{
  e.preventDefault();
  try{
    const response=await fetch('/baud',{method:'POST',headers:{'X-OpenGate':'1'},body:new URLSearchParams({baud:speed.value})});
    if(!response.ok)throw Error();
    state.textContent='Speed requested';
  }catch{state.textContent='Could not set speed';}
};
refresh();
</script></html>)HTML";
