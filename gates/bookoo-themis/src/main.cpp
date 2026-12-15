#include <Peripheral.h>
using namespace Peripheral;
bool connectScale() {
  return subscribe(find("00000ffe-0000-1000-8000-00805f9b34fb", "0000ff11-0000-1000-8000-00805f9b34fb"));
}
void weigh(Characteristic *, const uint8_t *p, size_t n) {
  if (n != 20 || p[0] != 3 || p[1] != 11)
    return;
  uint8_t check = 0;
  for (unsigned i = 0; i < n; ++i)
    check ^= p[i];
  if (check)
    return;
  float grams = (uint32_t(p[7]) << 16 | be(p + 8)) * (p[6] == '-' ? -.01f : .01f);
  float flow = be(p + 11) * (p[10] == '-' ? -.01f : .01f);
  float timer = (uint32_t(p[2]) << 16 | be(p + 3)) * .001f;
  report(R"({"weight_g":%.2f,"flow_g_s":%.2f,"timer_s":%.2f,"battery_percent":%u})", grams, flow, timer,
         p[13]);
}
void setup() {
  start(
      R"HTML(<p><b style="color:#096457">Weight (0–80 g)</b> · <b style="color:#b84b14">Flow (0–8 g/s)</b></p>
 <canvas id=plot width=600 height=220 style="background:#edf5f4"></canvas><p>Last 60 seconds of the shot</p>
 <script>let points=[],seq=0;window.render=s=>{if(!s.sequence||seq==s.sequence)return;seq=s.sequence;
 let v=s.last,t=v.timer_s;if(!t||t<points.at(-1)?.timer_s)points=[];points.push(v);points=points.filter(p=>t-p.timer_s<=60).slice(-90);
 let c=$('plot').getContext('2d');c.clearRect(0,0,600,220);
 for(let [key,color,scale] of [['weight_g','#096457',2.5],['flow_g_s','#b84b14',25]]){
 c.beginPath();c.strokeStyle=color;c.lineWidth=3;for(let p of points)c.lineTo(10+9.6*(p.timer_s-Math.max(0,t-60)),210-scale*p[key]);c.stroke()}}</script>)HTML");
}
void loop() { service(connectScale, weigh); }
