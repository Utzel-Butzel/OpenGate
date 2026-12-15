#pragma once
const char page[] PROGMEM = R"HTML(<!doctype html><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1">
<title>EnOcean USB 300 · OpenGate</title>
<style>body{font:17px/1.6 system-ui;color:#172e47;max-width:32rem;margin:10vh auto;padding:1rem}
section{padding:1rem;background:#edf2f8;border-radius:1rem}code{font-size:1.2rem}</style>
<small>OPENGATE / ESP3</small><h1>EnOcean USB 300</h1>
<section><code></code><p></p><output></output></section>
<p>One raw TCP client · 57600 baud · 8N1</p><a href="/status">View JSON</a>
<script>
async function poll(){
 const state=document.querySelector('p'), counts=document.querySelector('output');
 try{
  const s=await (await fetch('/status',{signal:AbortSignal.timeout(3000)})).json();
  document.querySelector('code').textContent=location.hostname+':'+s.port;
  state.textContent=s.state;
  counts.textContent='From USB '+s.from_usb+' B · To USB '+s.to_usb+' B';
 }catch{state.textContent='Gate unreachable';counts.textContent=''}
 setTimeout(poll,1200);
}
poll();
</script>)HTML";
