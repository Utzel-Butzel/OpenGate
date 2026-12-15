#pragma once
const char page[] PROGMEM = R"HTML(<!doctype html><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1">
<title>JURA E8 · OpenGate</title>
<style>body{font:16px/1.5 system-ui;color:#172e47;max-width:36rem;margin:6vh auto;padding:1rem}
h1{margin:.2em 0}dl{padding:1rem;background:#edf2f8;border-radius:1rem;display:grid;grid-template-columns:1fr auto;gap:.45rem}
dd{font-weight:bold;text-align:right}h2{font-size:1.15rem}</style>
<small>OPENGATE / COFFEE</small><h1>JURA E8</h1>
<p>Connecting…</p><main></main><a href="/status">View JSON</a>
<script>
const main=document.querySelector('main'),statusLine=document.querySelector('p');
function group(name,values){
 const title=document.createElement('h2'),list=document.createElement('dl');
 title.textContent=name;
 for(const [key,value] of Object.entries(values)){
  if(value==null||value==='')continue;
  const label=document.createElement('dt'),data=document.createElement('dd');
  label.textContent=key;data.textContent=value;list.append(label,data)
 }
 if(list.children.length)main.append(title,list)
}
async function refresh(){
 try{
  const r=await fetch('/status',{signal:AbortSignal.timeout(3000)});
  if(!r.ok)throw Error();
  const s=await r.json();main.replaceChildren();
  statusLine.textContent=(s.profile||'Identifying')+' · '+(s.connected?(s.status_detail||s.status):'Offline');
  if(s.connected){
   group('Machine',{'Current drink':s.current_product,'Total drinks':s.total_products});
   group('Drinks',s.drinks);group('Maintenance',s.maintenance)
  }
 }catch{main.replaceChildren();statusLine.textContent='Gate unreachable'}
 setTimeout(refresh,2000)
}
refresh();
</script>)HTML";
