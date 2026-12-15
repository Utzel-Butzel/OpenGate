#pragma once
const char page[] PROGMEM = R"HTML(<!doctype html><html lang="en"><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1">
<title>Stream Deck · OpenGate</title>
<style>
*{box-sizing:border-box}body{font:16px/1.5 system-ui;color:#172e47;max-width:38rem;margin:5vh auto;padding:1rem}
h1,h2{margin:.25rem 0}h2{font-size:1.2rem}section,details{margin-top:1rem;background:#edf2f8;padding:1rem;border-radius:1rem}
nav{display:grid;grid-template-columns:repeat(5,1fr);gap:.45rem;background:#13243c;padding:.8rem;border-radius:1rem}
button,input,select{border:1px solid #c1ccdf;font:inherit;border-radius:.65rem;padding:.65rem;background:white;color:inherit}
input,select{display:block;width:100%;margin-bottom:.65rem}button,summary{cursor:pointer;font-weight:600}
button{color:white;background:#225bae;border:0}nav button{background:#304768;padding:.25rem;aspect-ratio:1;min-width:0;overflow:hidden;text-overflow:ellipsis;font-size:clamp(.65rem,2.4vw,1rem)}
nav button.on{background:#07785a}nav button[aria-pressed=true]{outline:3px solid #94cdff}
output{display:block;position:sticky;bottom:1rem;background:#172e47;color:white;padding:.65rem;margin-top:1rem;border-radius:.65rem}output:empty{display:none}
small{color:#425a77}p{overflow-wrap:anywhere}
</style>
<small>OPENGATE / CONTROLS</small><h1>Stream Deck MK.2</h1>
<p id="status">Connecting…</p>
<section id="init" hidden>First setup erases the board’s icon partition. Hold BOOT and select
<button>Initialize storage</button></section>
<div id="editor" hidden>
<nav aria-label="Select key"></nav>
<section>
<h2>Key <span></span></h2>
<form id="key">
<label>Label<input name="label" maxlength=16 required></label>
<label>Icon (optional)<input type=file accept="image/png,image/jpeg,image/webp"></label>
<label>Action<select name="mode"><option value="none">Display only</option><option value="http">HTTP POST</option><option value="mqtt">MQTT publish</option></select></label>
<div id="action" hidden>
<label>Destination<input name="target" maxlength=200></label>
<label>Message<input name="payload" maxlength=200></label>
</div>
<p><small>Saving replaces the entire key. Enter the destination and icon again when editing. Hold BOOT while saving.</small></p>
<button>Save key</button>
</form>
</section>
<details><summary>MQTT broker</summary>
<form id="broker" autocomplete="off">
<p>Port 1883 · Hold BOOT while saving. Leave the address blank to disable MQTT.</p>
<label>Broker IPv4<input name="ip" placeholder="192.168.1.20" maxlength=15></label>
<label>Username<input name="user" maxlength=64></label>
<label>Password<input type=password name="password" maxlength=96></label>
<button>Save broker</button></form>
</details>
<p id="topic"></p>
</div>
<a href="/status">View JSON</a><output role=status></output>
<script>
const $=s=>document.querySelector(s), form=$('#key'), fields=form.elements, output=$('output');
let selected=0, keys=[];
function action(){
 const mode=fields.mode.value;
 $('#action').hidden=mode==='none';
 fields.target.required=mode!=='none';
 fields.target.placeholder=mode==='mqtt'?'studio/light/set':'http://192.168.1.20:8123/api/webhook/…'
}
fields.mode.onchange=action;
function choose(i){
 selected=i;
 form.reset();
 fields.label.value=keys[i]?.label||'';
 fields.mode.value=keys[i]?.mode||'none';
 action();
 $('span').textContent=i+1;
 $('#topic').textContent='Indicator · Send ON or OFF to opengate/deck/'+(i+1)+'/state';
 document.querySelectorAll('nav button').forEach((b,j)=>b.setAttribute('aria-pressed',j===i));
 output.textContent=''
}
for(let i=0;i<15;i++){
 const b=document.createElement('button');
 b.onclick=()=>choose(i);$('nav').append(b)
}
async function refresh(){
 try{
  const s=await (await fetch('/status',{signal:AbortSignal.timeout(4000)})).json();
  $('#status').textContent=s.usb+' · MQTT '+(s.mqtt?'online':'offline')+' · '+s.result;
  $('#init').hidden=s.mounted;$('#editor').hidden=!s.mounted;
  const first=!keys.length;keys=s.keys;
  keys.forEach((k,i)=>{
   const b=$('nav').children[i];
   b.textContent=k.label||i+1;b.title='Key '+(i+1)+' · '+(k.mode||'Unassigned');b.classList.toggle('on',k.on)
  });
  if(first)choose(0)
 }catch{$('#status').textContent='Gate unreachable'}
 setTimeout(refresh,2000)
}
async function post(path,data){
 try{
  const r=await fetch(path,{method:'POST',headers:{'X-OpenGate':'1'},body:data});
  output.textContent=await r.text();return r.ok
 }catch{output.textContent='Gate unreachable';return false}
}
$('#init button').onclick=()=>post('/initialize',new URLSearchParams());
$('#broker').onsubmit=async e=>{
 e.preventDefault();
 if(await post('/broker',new URLSearchParams(new FormData($('#broker')))))$('#broker').reset()
};
function render(label,image,on){
 const canvas=document.createElement('canvas');canvas.width=canvas.height=72;
 const c=canvas.getContext('2d');c.translate(72,72);c.rotate(Math.PI);
 c.fillStyle=on?'#07785a':'#172e47';c.fillRect(0,0,72,72);
 if(image){
  const scale=Math.min(60/image.width,42/image.height);
  c.drawImage(image,36-image.width*scale/2,24-image.height*scale/2,image.width*scale,image.height*scale)
 }
 c.textAlign='center';c.textBaseline='middle';c.font='bold 17px sans-serif';c.fillStyle='white';
 c.fillText(label,36,image?56:36,64);
 if(on){c.fillStyle='#82ffc2';c.fillRect(10,66,52,3)}
 return canvas.toDataURL('image/jpeg',.88).split(',')[1]
}
form.onsubmit=async e=>{
 e.preventDefault();
 const data=new URLSearchParams(new FormData(form)),file=$('[type=file]').files[0];
 data.set('key',selected+1);
 try{
  const image=file?await createImageBitmap(file):null;
  data.set('off',render(data.get('label'),image,false));data.set('on',render(data.get('label'),image,true));
  image?.close();await post('/key',data)
 }catch{output.textContent='Could not read the image'}
};
refresh();
</script></html>)HTML";
