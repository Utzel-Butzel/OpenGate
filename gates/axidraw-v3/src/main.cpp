#include <UsbGate.h>
#include "Plot.h"
using namespace UsbGate;
Plot::Point points[256];
unsigned count, cursor;
int x, y;
bool down, busy, waiting, stopRequested;
uint32_t timeoutAt;
char ack[40];
unsigned used;
void show() {
  report(R"({"points":%u,"sent":%u,"busy":%s,"penDown":%s})", count, cursor, busy ? "true" : "false",
         down ? "true" : "false");
}
void failPlot() {
  busy = waiting = false;
  state = "check position and reconnect";
  step = 255;
  show();
}
void input(const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; i++) {
    if (p[i] == 10 || p[i] == 13) {
      if (!used)
        continue;
      ack[used] = 0;
      used = 0;
      if (!waiting)
        continue;
      waiting = false;
      if (strcmp(ack, "OK"))
        failPlot();
    } else if (used + 1 < sizeof ack)
      ack[used++] = p[i];
  }
}
void sendCommand(const char *command, unsigned ms) {
  waiting = true;
  timeoutAt = millis() + ms + 2000;
  next = millis() + ms;
  Instrument::write((const uint8_t *)command, strlen(command));
}
void work() {
  if (!busy)
    return;
  if (waiting) {
    if (due(timeoutAt))
      failPlot();
    return;
  }
  if (!due(next))
    return;
  if (!step) {
    step = 1;
    sendCommand("EM,1,1\r", 50);
    return;
  }
  if (step == 1) {
    step = 2;
    down = false;
    sendCommand("SP,1,300\r", 350);
    return;
  }
  bool end = cursor >= count || stopRequested;
  bool want = !end && points[cursor].draw;
  if (want != down) {
    down = want;
    sendCommand(down ? "SP,0,300\r" : "SP,1,300\r", 350);
  } else if (end) {
    busy = false;
    state = stopRequested ? "stopped - reset origin" : "finished - reset origin";
    step = 255;
  } else {
    auto pt = points[cursor++];
    int dx = pt.x - x, dy = pt.y - y;
    x = pt.x;
    y = pt.y;
    if (dx || dy) {
      unsigned ms = 30 + 5 * unsigned(abs(dx) + abs(dy));
      char cmd[48];
      snprintf(cmd, sizeof cmd, "XM,%u,%d,%d\r", ms, 8 * dx, 8 * dy);
      sendCommand(cmd, ms + 20);
    }
  }
  show();
}
void setup() {
  begin(
      R"HTML(<p>One job per USB connection. Position the pen at the upper left. Leave 80 mm clear along each axis.</p>
<input id=file type=file accept=".svg"><canvas id=preview width=360 height=360 style="border:1px solid #ccc"></canvas>
<p id=info>Choose an SVG with simple paths.</p><button id=start disabled>Hold BOOT and plot</button>
<button onclick="post('/stop')">Stop after segment</button>
<script>
let job='';
$('file').onchange=async e=>{
 $('start').disabled=true;job='';let f=e.target.files[0];if(!f)return;
 try{
 if(f.size>100000)throw Error('Use an SVG under 100 kB');
 let svg=new DOMParser().parseFromString(await f.text(),'image/svg+xml'),paths=svg.querySelectorAll('path');
 if(!paths.length||svg.querySelector('parsererror,[transform],use'))throw Error('Use untransformed paths only');
 let strokes=[],points=[];
 for(let path of paths){
 let d=path.getAttribute('d')||'';
 if((d.match(/[mM]/g)||[]).length!==1)throw Error('Split compound paths first');
 let length=path.getTotalLength(),n=Math.ceil(length/4);
 if(!Number.isFinite(length)||length<=0)continue;
 if(n+1+points.length>256)throw Error('Simplify to 256 points or fewer');
 let line=Array.from({length:n+1},(_,i)=>path.getPointAtLength(i*length/n));points.push(...line);strokes.push(line)
 }
 if(!points.length)throw Error('Empty path');
 let xs=points.map(p=>p.x),ys=points.map(p=>p.y),a=Math.min(...xs),b=Math.min(...ys);
 let scale=800/Math.max(Math.max(...xs)-a,Math.max(...ys)-b,0.001),ctx=$('preview').getContext('2d');
 ctx.clearRect(0,0,360,360);ctx.beginPath();
 for(let stroke of strokes)stroke.forEach((p,i)=>{
 let x=Math.round((p.x-a)*scale),y=Math.round((p.y-b)*scale);
 job+=(i?'L':'M')+x+','+y+';';ctx[i?'lineTo':'moveTo'](x*.45,y*.45)
 });
 ctx.stroke();$('info').textContent=points.length+' points · only paths shown here will plot';$('start').disabled=false
 }catch(err){$('info').textContent=err.message}
};
$('start').onclick=()=>post('/plot',new URLSearchParams({path:job}))
</script>)HTML");
  web.on("/plot", HTTP_POST, [] {
    if (!ready())
      return;
    if (busy || step)
      return reply(409, "Reset origin and reconnect");
    if (digitalRead(0))
      return reply(403, "Hold BOOT");
    unsigned n;
    if (!Plot::parse(web.arg("path").c_str(), points, n, 256))
      return reply(400, "Invalid path");
    count = n;
    cursor = 0;
    used = 0;
    x = y = 0;
    stopRequested = false;
    busy = true;
    state = "plotting";
    show();
    reply(202, "Started");
  });
  web.on("/stop", HTTP_POST, [] {
    if (!ready())
      return;
    stopRequested = true;
    reply(202, "Stopping after current segment");
  });
  start(0x04d8, 0xfd92, Kind::Cdc, input, work, [] {
    busy = waiting = down = false;
    used = count = cursor = 0;
  });
}
void loop() {
  update();
}
