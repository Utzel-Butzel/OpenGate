#pragma once
namespace esphome::rtl_radio {
inline constexpr char page[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>RTL-SDR · OpenGate</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;padding:24px 16px 48px;max-width:860px;background:#0b141a;color:#ecf6f7;font:16px/1.5 system-ui}
header,.row,form{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap}
header{color:#8faaa9;font-size:13px;font-weight:600;letter-spacing:.08em;border-bottom:1px solid #293941;padding-bottom:14px}
h1{font-size:clamp(28px,6vw,42px);letter-spacing:-.04em;margin:20px 0 0}h2{font-size:19px;margin:0 0 10px}
p{color:#adc1c6;margin:8px 0}section{margin-top:24px}b,#state{color:#65dfbf}#state{letter-spacing:0}
form{justify-content:flex-start;margin:22px 0}input,button,code{font:inherit;border:1px solid #3c525e;color:inherit;background:#13252e;border-radius:8px;padding:10px 14px}
input,code,.axis,#rate{font:15px ui-monospace,monospace;font-variant-numeric:tabular-nums}input{width:9em}button{cursor:pointer;font-weight:600}button:hover{border-color:#65dfbf}button:disabled{opacity:.55;cursor:default}
#tune{background:#65dfbf;color:#09241f;border:0}code{user-select:all;display:block;overflow-wrap:anywhere;color:#90ebd5}
canvas{display:block;width:100%;height:160px;background:#101e27}#water{height:110px;border-top:1px solid #32434d}
.axis{display:flex;justify-content:space-between;color:#abc1ca;padding:8px 0;font-size:12px}
footer{border-top:1px solid #293941;margin-top:28px;padding-top:20px}#error{color:#ffb890}a{color:#90ebd5}
</style>
<header>OPENGATE / RTL-SDR <span id="state" role="status">Connecting…</span></header>
<main><div id="direct">
<div class="row"><h1 id="freq">Live spectrum</h1><span id="rate"></span></div>
<p id="owner">Waiting for the receiver</p>
<form id="controls"><label>Center <input type="number" step="0.000001" min="24" max="1766" id="mhz" required value="99.5"> MHz</label><button id="tune" disabled>Tune</button></form>
<canvas id="trace" width="1024" height="200" aria-label="Relative signal level across the selected band"></canvas>
<canvas id="water" width="512" height="110" aria-label="Spectrum history, newest at the top"></canvas>
<div class="axis"><span id="low"></span><span id="center"></span><span id="high"></span></div>
<section><h2>Listen on Mac with Gqrx</h2>
<p>In <a href="https://github.com/gqrx-sdr/gqrx/releases">Gqrx</a>, open Configure I/O devices. Choose Other and paste this device string.</p>
<code id="address"></code>
<p>Set input rate to <b>250000</b> samples/s. Start the receiver and choose WFM (mono) for a local FM broadcast. Gqrx controls tuning while connected.</p></section>
</div>
<section id="linux" hidden><h1>USB/IP for Linux</h1>
<p>Run these commands on your Linux computer. Use the bus ID in the list to attach the receiver.</p>
<code id="list"></code><p>Replace BUSID with the listed bus ID.</p><code id="attach"></code><p>Detach the receiver before changing modes.</p></section>
<p id="error" role="alert"></p>
<footer><div class="row"><h2>Receiver mode</h2><button id="switch" disabled>Switch mode</button></div>
<p>Switching restarts the Gate. The selected mode stays active after a reboot. Use a trusted network.</p></footer>
</main>
<script>
const el=id=>document.getElementById(id);
el('address').textContent='rtl_tcp='+location.hostname+':1234';
el('list').textContent='sudo modprobe vhci-hcd && usbip list -r '+location.hostname;
el('attach').textContent='sudo usbip attach -r '+location.hostname+' -b BUSID';
const trace=el('trace').getContext('2d'), water=el('water').getContext('2d');
const n=512, win=Array.from({length:n},(_,i)=>.5-.5*Math.cos(2*Math.PI*i/(n-1)));
function spectrum(bytes){
  const r=new Float32Array(n), q=new Float32Array(n), db=new Float32Array(n);
  for(let i=0,j=0;i<n;i++){
    r[j]=(bytes[2*i]-127.5)*win[i];q[j]=(bytes[2*i+1]-127.5)*win[i];
    let bit=n>>1;while(bit&&(j&bit)){j^=bit;bit>>=1}j|=bit;
  }
  for(let len=2;len<=n;len*=2)for(let k=0;k<len/2;k++){
    const a=-2*Math.PI*k/len,c=Math.cos(a),s=Math.sin(a);
    for(let i=k;i<n;i+=len){
      const j=i+len/2,x=r[j]*c-q[j]*s,y=r[j]*s+q[j]*c;
      r[j]=r[i]-x;q[j]=q[i]-y;r[i]+=x;q[i]+=y;
    }
  }
  for(let i=0;i<n;i++)db[(i+n/2)%n]=20*Math.log10(Math.max(.001,Math.hypot(r[i],q[i]))/(127.5*(n-1)/2));
  return db;
}
function draw(bytes){
  const db=spectrum(bytes);
  trace.clearRect(0,0,1024,200);trace.strokeStyle='#253946';trace.beginPath();
  for(let x=0;x<=1024;x+=128){trace.moveTo(x,0);trace.lineTo(x,200)}
  for(let y=0;y<200;y+=50){trace.moveTo(0,y);trace.lineTo(1024,y)}
  trace.stroke();trace.beginPath();trace.strokeStyle='#65dfbf';trace.lineWidth=2;
  water.drawImage(water.canvas,0,1);
  for(let i=0;i<n;i++){
    const level=Math.min(1,Math.max(0,(db[i]+85)/85));
    trace.lineTo(i*2,198-level*196);
    water.fillStyle='hsl('+(225-level*185)+' 80% '+(6+level*65)+'%)';
    water.fillRect(i,0,1,1);
  }
  trace.stroke();
}
let mode='',last='',band='',reboot=false;
function clear(){trace.clearRect(0,0,1024,200);water.clearRect(0,0,512,110);last=''}
async function poll(){
  try{
    const reply=await fetch('/status',{signal:AbortSignal.timeout(2500)});
    if(reboot)return;
    const s=await reply.json(), direct=s.mode==='direct';
    mode=s.mode;el('state').textContent=s.state;
    el('direct').hidden=!direct;el('linux').hidden=direct;
    el('switch').textContent=direct?'Switch to Linux USB/IP':'Switch to Mac / RTL-TCP';
    el('switch').disabled=s.connected;el('tune').disabled=el('mhz').disabled=s.connected||!s.tuner;
    el('owner').textContent=s.connected?'Tuning controlled by RTL-TCP client':s.tuner?'Tune here or connect one RTL-TCP client':'Connect an R820T or R828D receiver. After an error, unplug it and reconnect.';
    if(!direct||!s.tuner){clear();el('freq').textContent='Live spectrum';el('rate').textContent='';for(const id of ['low','center','high'])el(id).textContent='';band='';return}
    if(band!==s.hz+'/'+s.rate){
      band=s.hz+'/'+s.rate;clear();
      el('freq').textContent=(s.hz/1e6).toFixed(4)+' MHz';
      el('rate').textContent=s.rate/1000+' kS/s';
      if(document.activeElement!==el('mhz'))el('mhz').value=s.hz/1e6;
      ['low','center','high'].forEach((id,i)=>el(id).textContent=((s.hz+(i-1)*s.rate/2)/1e6).toFixed(4));
    }
    const iq=await fetch('/iq',{signal:AbortSignal.timeout(2500)});
    if(iq.ok){
      const frame=iq.headers.get('X-Frame'), bytes=new Uint8Array(await iq.arrayBuffer());
      if(frame!==last&&bytes.length===1024){draw(bytes);last=frame}
    }
  }catch{if(reboot)return;el('state').textContent='Reconnecting…';clear();el('tune').disabled=el('switch').disabled=true}
  finally{if(!reboot)setTimeout(poll,document.hidden||!last?900:180)}
}
async function post(path){
  el('error').textContent='';
  try{
    const response=await fetch(path,{method:'POST',headers:{'Content-Type':'application/json'}});
    if(!response.ok)throw Error();
    if((await response.json()).restart){
      reboot=true;el('state').textContent='Restarting…';el('switch').disabled=true;
      const reconnect=async()=>{
        try{
          const reply=await fetch('/status',{signal:AbortSignal.timeout(2000)});
          if(reply.ok){location.reload();return}
        }catch{}
        setTimeout(reconnect,2000);
      };
      setTimeout(reconnect,4000);
    }
  }catch{el('error').textContent='Request failed. Check the connection and disconnect any active client.'}
}
el('controls').onsubmit=e=>{e.preventDefault();post('/tune?hz='+Math.round(el('mhz').value*1e6))};
el('switch').onclick=()=>{if(confirm('Restart the Gate and switch receiver mode?'))post('/mode?value='+(mode==='direct'?'usbip':'direct'))};
poll();
</script></html>)HTML";
}
