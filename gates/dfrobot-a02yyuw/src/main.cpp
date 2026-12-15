#include <Bridge.h>
#include <Frames.h>
using namespace Bridge;
Window<4> frame;
unsigned emptyMM, fullMM;
void setup() {
  Serial1.begin(9600, SERIAL_8N1, 4, -1);
  prefs.begin("water", false);
  uint32_t range = prefs.getUInt("range", 1000u << 16 | 100);
  emptyMM = range >> 16;
  fullMM = range & 65535;
  begin(R"HTML(<meter id=level min=0 max=100 style="width:100%;height:3rem"></meter>
 <form onsubmit="event.preventDefault();post('/calibrate',new URLSearchParams(new FormData(this)))">
 <label>Empty (mm) <input name=empty type=number min=31 max=4500 required></label>
 <label>Full (mm) <input name=full type=number min=30 max=4499 required></label><button>Calibrate</button></form>
 <script>window.render=s=>{$('level').value=s.last.fill_percent||0;$('level').hidden=s.state!='measuring'}</script>)HTML");
  web.on("/calibrate", HTTP_POST, [] {
    if (!allowed())
      return;
    long a = web.arg("empty").toInt(), b = web.arg("full").toInt();
    if (a <= b || b < 30 || a > 4500 || String(a) != web.arg("empty") || String(b) != web.arg("full"))
      return reply(400, "Check distances");
    if (!prefs.putUInt("range", uint32_t(a) << 16 | b))
      return reply(500, "Storage error");
    emptyMM = a;
    fullMM = b;
    reply(200, "Saved");
  });
}
void loop() {
  poll();
  while (Serial1.available()) {
    if (!frame.push(Serial1.read()))
      continue;
    auto p = frame.bytes;
    if (p[0] != 255 || uint8_t(255 + p[1] + p[2]) != p[3])
      continue;
    frame.used = 0;
    int d = be(p + 1);
    if (d < 30 || d > 4500)
      continue;
    int fill = constrain((int(emptyMM) - d) * 100 / int(emptyMM - fullMM), 0, 100);
    report(R"({"distance_mm":%d,"fill_percent":%d,"empty":%u,"full":%u})", d, fill, emptyMM, fullMM);
    state = "measuring";
  }
  if (sequence && millis() - updated > 3000)
    state = "stale";
}
