#pragma once

const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>PL81 PRO · OpenGate</title>
<style>
*{box-sizing:border-box}body{max-width:510px;margin:auto;padding:10vh 20px;background:#17191b;color:#faf8f3;font:16px/1.5 system-ui}
small{color:#ffcf88;letter-spacing:.14em}h1{margin:.25em 0}p{color:#d7d7d7}
fieldset{background:#292c30;border:0;border-radius:20px;padding:24px;margin:20px 0}
label{display:flex;justify-content:space-between}input,button{width:100%;accent-color:#ffcf88}
input{margin:12px 0 24px}button{border:0;border-radius:12px;padding:14px;background:#ffcf88;color:#23190b;font:600 1rem system-ui;cursor:pointer}
fieldset:disabled{opacity:.55}output{color:#ffcf88}
</style><main><small>OPENGATE / LIGHTING</small><h1>NEEWER PL81 PRO</h1>
<p id="reading">Checking USB…</p>
<form><fieldset disabled>
<label for="brightness">Brightness <span></span></label>
<input id="brightness" type="range" min="0" max="100" value="10">
<label for="temperature">Color temperature <span></span></label>
<input id="temperature" type="range" min="0" max="18" value="9">
<button>Apply</button>
</fieldset></form>
<output aria-live="polite"></output>
<p>0% dims the light to black. USB stays powered.</p></main>
<script>
const form=document.querySelector('form'), controls=document.querySelector('fieldset'),
  b=document.querySelector('#brightness'), t=document.querySelector('#temperature'),
  reading=document.querySelector('#reading'), message=document.querySelector('output');
let editing=false, sending=false, refreshing=false, revision=0;
const kelvin=()=>2900+Math.round(t.value*4100/18);
function labels(){
  b.labels[0].querySelector('span').textContent=b.value+'%';
  t.labels[0].querySelector('span').textContent=kelvin()+' K';
  t.setAttribute('aria-valuetext',kelvin()+' kelvin');
}
function show(data){
  controls.disabled=!data.ready;
  reading.textContent=data.ready?'Lamp · '+data.brightness+'% · '+data.kelvin+' K':data.state;
  if(!data.ready){editing=false;message.textContent='';return}
  if(!editing){
    b.value=data.brightness;
    t.value=Math.round((data.kelvin-2900)*18/4100);
    labels();
  }
}
form.oninput=()=>{editing=true;message.textContent='';labels()};
async function refresh(){
  if(sending||refreshing)return;
  refreshing=true;
  const request=++revision;
  try {
    const r=await fetch('/status',{signal:AbortSignal.timeout(3000)});
    if(!r.ok)throw Error();
    const data=await r.json();
    if(request===revision)show(data);
  }catch{if(request===revision)show({state:'Gate unavailable'})}
  finally{refreshing=false}
}
form.onsubmit=async event=>{
  event.preventDefault();
  if(controls.disabled)return;
  ++revision;
  sending=true;
  controls.disabled=true;
  message.textContent='Waiting for the light…';
  try {
    const r=await fetch('/api/light',{method:'POST',headers:{'X-OpenGate':'1'},
      body:new URLSearchParams({brightness:b.value,kelvin:kelvin()}),signal:AbortSignal.timeout(4000)});
    const data=await r.json();
    if(r.ok){editing=false;show(data);message.textContent='Confirmed by the light'}
    else message.textContent=data.error;
  }catch{message.textContent='No confirmation. Check the light.'}
  finally{sending=false}
};
labels();refresh();setInterval(refresh,2000);
</script></html>)HTML";
