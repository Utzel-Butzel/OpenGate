#pragma once
const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>NT-USB · OpenGate</title>
<style>
*{box-sizing:border-box}body{max-width:510px;margin:auto;padding:12vh 22px;background:#14181a;color:#f6faf8;font:16px/1.5 system-ui}
small{color:#92ddc5;letter-spacing:.15em}h1{font-size:2.1rem;line-height:1.2;margin:.35em 0 .8em}
section{padding:22px;background:#252b2e;border-radius:22px}output{display:block;font-weight:600;margin-bottom:20px}
button,a{display:block;width:100%;border:0;border-radius:12px;padding:14px;background:#92ddc5;color:#14251e;font:600 1rem system-ui;cursor:pointer;text-align:center;text-decoration:none}
a{background:#394144;color:inherit;margin-top:10px}button:disabled,a:not([href]){opacity:.45;cursor:default}
p{color:#bfc7c8}#error{color:#ffcca3}
</style><main><small>OPENGATE / AUDIO</small><h1>RØDE NT-USB</h1>
<section><output aria-live="polite">Checking USB…</output>
<button disabled>Listen</button><a>Download 10 s WAV</a><audio preload="none"></audio></section>
<p id="error" role="alert"></p>
<p>Use headphones to avoid feedback. Anyone on this network who can reach the Gate can listen. Only one stream can run at a time.</p>
<script>
const play=document.querySelector('button'), player=document.querySelector('audio'),
      save=document.querySelector('a'), state=document.querySelector('output'), error=document.querySelector('#error');
const stream=new URL('/live.wav',location.href);
stream.port='81';
const sample=new URL('/sample.wav',stream);
function stop(){
  if(!player.hasAttribute('src'))return;
  player.pause(); player.removeAttribute('src'); player.load();
  play.textContent='Listen';
}
function failed(){
  stop();
  error.textContent='Playback interrupted. Check the mic or try a WAV download.';
}
play.onclick=()=>{
  error.textContent='';
  if(player.hasAttribute('src')) { stop(); return; }
  save.removeAttribute('href');
  play.textContent='Stop listening';
  player.src=stream.href;
  player.play().catch(e=>{if(e.name!=='AbortError')failed()});
};
player.onended=stop;
player.onerror=failed;
window.addEventListener('pagehide',stop);
async function update(){
  try{
    const s=await (await fetch('/status',{cache:'no-store',signal:AbortSignal.timeout(3500)})).json();
    if(!s.ready)stop();
    const listening=player.hasAttribute('src');
    play.disabled=!s.ready || (s.streaming && !listening);
    if(s.ready && !s.streaming && !listening)save.href=sample.href;
    else save.removeAttribute('href');
    state.textContent=!s.started?'Check PSRAM and USB host':s.muted?'Muted at GPIO4':!s.ready?'Waiting for 48 kHz USB audio':
      (s.streaming?'Streaming':'Ready')+' · 48 kHz · 16 bit · '+(s.channels===1?'Mono':'Stereo');
  }catch{
    stop();play.disabled=true;save.removeAttribute('href');state.textContent='Gate unreachable';
  }
  setTimeout(update,1000);
}
update();
</script></main></html>)HTML";
