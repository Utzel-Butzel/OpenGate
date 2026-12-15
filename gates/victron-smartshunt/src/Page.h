#pragma once
const char page[] PROGMEM = R"HTML(<!doctype html><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1">
<title>SmartShunt · OpenGate</title>
<style>body{font:16px/1.5 system-ui;color:#172e47;max-width:32rem;margin:6vh auto;padding:1rem}
h1{margin:.2em 0}main{display:grid;grid-template-columns:1fr 1fr;gap:.6rem}section,details{padding:1rem;background:#edf2f8;border-radius:1rem}
details{margin:1rem 0}strong{font-size:1.55rem;display:block}input,button{padding:.75rem;border-radius:.6rem;border:1px solid #bcc9da;font:inherit}
input{display:block;width:100%;box-sizing:border-box;margin-bottom:.75rem}button{background:#235bae;color:white}button+button{background:white;color:#235bae}</style>
<small>OPENGATE / ENERGY</small><h1>SmartShunt</h1><p>Connecting…</p>
<main></main><details><summary>Bluetooth settings</summary>
<form autocomplete=off><p>Use a private LAN. Enter Instant Readout details from VictronConnect and hold BOOT while saving or forgetting.</p>
<label>Bluetooth MAC<input name=mac placeholder="AA:BB:CC:DD:EE:FF" required></label>
<label>Encryption key<input name=key type=password minlength=32 maxlength=32 required></label>
<button>Save</button> <button type=button>Forget</button> <output></output></form></details>
<a href="/status">View JSON</a>
<script>
const form=document.querySelector('form'), main=document.querySelector('main');
async function send(data){
 const output=document.querySelector('output');
 try{
  const r=await fetch('/pair',{method:'POST',headers:{'X-OpenGate':'1'},body:data});
  output.textContent=await r.text();if(r.ok)form.reset()
 }catch{output.textContent='Gate unreachable'}
}
form.onsubmit=e=>{e.preventDefault();send(new URLSearchParams(new FormData(form)))};
form.querySelector('[type=button]').onclick=()=>send(new URLSearchParams({forget:1}));
let initial=true;
async function refresh(){
 const state=document.querySelector('p');
 try{
  const s=await (await fetch('/status',{signal:AbortSignal.timeout(3000)})).json();
  if(initial)document.querySelector('details').open=!s.configured;initial=false;
  state.textContent=s.state;main.replaceChildren();
  if(s.fresh)for(const [name,value,unit] of [['Voltage',s.voltage_V,'V'],['Current',s.current_A,'A'],['Charge',s.soc_percent,'%'],['Consumed',s.consumed_Ah,'Ah'],['Alarm bits',s.alarm_bits,'']]){
   const card=document.createElement('section'),n=document.createElement('strong');
   n.textContent=value==null?'—':value+' '+unit;card.append(name,n);main.append(card)
  }
 }catch{state.textContent='Gate unreachable';main.replaceChildren()}
 setTimeout(refresh,2000)
}
refresh();
</script>)HTML";
