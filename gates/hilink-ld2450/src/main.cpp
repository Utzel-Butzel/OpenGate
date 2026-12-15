#include <DeviceOptions.h>
#include <Frames.h>
using namespace Bridge;
Window<30> dataWindow;
struct Zone {
  int x1, y1, x2, y2;
} zones[2] = {{-2000, 0, 0, 3000}, {0, 0, 2000, 3000}};
int coordinate(const uint8_t *p) { return (le(p) & 0x7fff) * (p[1] & 128 ? 1 : -1); }
void setup() {
  begin(R"HTML(<p>Drag on the plan to assign a zone. The radar is at the top center.</p>
 <select id=which><option value=0>Desk</option><option value=1>Door</option></select>
 <canvas width=600 height=300 style="width:100%;background:#edf5f4;touch-action:none" id=plan></canvas>
 <script>
 const plan=$('plan'),ctx=plan.getContext('2d'),point=e=>[Math.round(e.offsetX/plan.clientWidth*12000-6000),Math.round(e.offsetY/plan.clientHeight*6000)];let origin;
 plan.onpointerdown=e=>{origin=point(e);plan.setPointerCapture(e.pointerId)};
 plan.onpointerup=e=>{if(!origin)return;let [a,b]=origin,[c,d]=point(e);origin=null;post('/zone',new URLSearchParams({id:$('which').value,x1:Math.min(a,c),x2:Math.max(a,c),y1:Math.min(b,d),y2:Math.max(b,d)}))};
 window.render=s=>{ctx.clearRect(0,0,600,300);if(!s.sequence||s.age_s>1)return;
 s.last.zones.forEach(([a,b,c,d],i)=>{ctx.fillStyle=i?'#92acfe66':'#25aa8666';ctx.fillRect(300+a/20,b/20,(c-a)/20,(d-b)/20);ctx.fillStyle='#132';ctx.fillText(['Desk','Door'][i]+' '+s.last.counts[i],304+a/20,14+b/20)});
 for(let [x,y] of s.last.targets){ctx.beginPath();ctx.arc(300+x/20,y/20,6,0,7);ctx.fillStyle='#e16130';ctx.fill()}}
 </script>)HTML");
  prefs.begin("og-zones", false);
  if (prefs.getBytesLength("zones") == sizeof zones)
    prefs.getBytes("zones", zones, sizeof zones);
  web.on("/zone", HTTP_POST, [] {
    if (!allowed())
      return;
    Zone z;
    int id;
    using Options::number;
    if (!number("id", 0, 1, id) || !number("x1", -6000, 6000, z.x1) || !number("x2", -6000, 6000, z.x2) ||
        !number("y1", 0, 6000, z.y1) || !number("y2", 0, 6000, z.y2) || z.x1 >= z.x2 || z.y1 >= z.y2)
      return reply(400, "Invalid rectangle");
    zones[id] = z;
    prefs.putBytes("zones", zones, sizeof zones);
    reply(200, "Zone saved");
  });
  Serial1.begin(256000, SERIAL_8N1, 4, -1);
}
void loop() {
  poll();
  if (sequence && millis() - updated > 1500)
    state = "no data";
  while (Serial1.available()) {
    if (!dataWindow.push(Serial1.read()))
      continue;
    auto p = dataWindow.bytes;
    if (memcmp(p, "\xaa\xff\x03\x00", 4) || p[28] != 0x55 || p[29] != 0xcc)
      continue;
    String points;
    int count[2] = {};
    for (int i = 4; i < 28; i += 8) {
      int x = coordinate(p + i), y = coordinate(p + i + 2);
      if ((!x && !y) || abs(x) > 6000 || abs(y) > 6000)
        continue;
      if (points.length())
        points += ',';
      points += String("[") + x + "," + y + "," + coordinate(p + i + 4) + "]";
      for (int j = 0; j < 2; j++) {
        auto z = zones[j];
        if (x >= z.x1 && x < z.x2 && y >= z.y1 && y < z.y2)
          count[j]++;
      }
    }
    auto a = zones[0], b = zones[1];
    state = "tracking";
    report(R"({"targets":[%s],"counts":[%d,%d],"zones":[[%d,%d,%d,%d],[%d,%d,%d,%d]]})", points.c_str(),
           count[0], count[1], a.x1, a.y1, a.x2, a.y2, b.x1, b.y1, b.x2, b.y2);
  }
}
