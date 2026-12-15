#pragma once
#include "Bridge.h"
// Fixed-capacity time series. Stream CSV to avoid a second copy in heap.
namespace Trend {
using namespace Bridge;
struct Entry {
  uint32_t at;
  float value;
  bool marker;
};
inline Entry entries[512];
inline unsigned head, count;
inline uint32_t next;
inline void record(float value, uint32_t period, bool marker = false) {
  if (!marker && !due(next))
    return;
  entries[head] = {millis(), value, marker};
  head = (head + 1) % 512;
  if (count < 512)
    count++;
  next = millis() + period;
}
inline void route() {
  web.on("/history.csv", HTTP_GET, [] {
    web.setContentLength(CONTENT_LENGTH_UNKNOWN);
    web.send(200, "text/csv", "");
    web.sendContent("uptime_s,value,marker\n");
    char buf[64];
    String chunk;
    chunk.reserve(1024);
    for (unsigned i = 0; i < count; i++) {
      auto e = entries[(head + 512 - count + i) % 512];
      snprintf(buf, sizeof buf, "%lu,%.3f,%d\n", e.at / 1000, e.value, e.marker);
      chunk += buf;
      if (chunk.length() > 950) {
        web.sendContent(chunk);
        chunk = "";
      }
    }
    if (chunk.length())
      web.sendContent(chunk);
    web.sendContent("");
  });
}
inline const char *plot = R"HTML(<p><a href="/history.csv">Download samples since boot (CSV)</a></p>
 <canvas width=560 height=130 id=chart></canvas><p id=limits></p>
 <script>
 async function plot(){
 try{
 let rows=(await(await fetch('/history.csv',{cache:'no-store'})).text()).trim().split('\n').slice(1).map(l=>l.split(',').map(Number));
 if(!rows.length)return;
 let v=rows.map(r=>r[1]),a=Math.min(...v),b=Math.max(...v),c=$('chart').getContext('2d');
 c.clearRect(0,0,560,130);c.lineWidth=2;c.strokeStyle='#087364';c.beginPath();
 rows.forEach(([t,y,m],i)=>{let x=6+548*(t-rows[0][0])/(rows.at(-1)[0]-rows[0][0]||1),h=120-110*(y-a)/(b-a||1);c.lineTo(x,h);c.fillStyle=m?'#d45128':'#087364';c.fillRect(x-1,h-1,3,3);if(m)c.fillRect(x,0,2,130)});
 c.stroke();$('limits').textContent='Range '+a+' – '+b+' · '+v.length+' samples'
 }finally{setTimeout(plot,30000)}
 }plot()
 </script>)HTML";
} // namespace Trend
