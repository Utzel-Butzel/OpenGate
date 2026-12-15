#include <Bridge.h>
#include <Frames.h>
using namespace Bridge;
Window<13> frame;
uint32_t requestAt;
void setup() {
  Serial1.begin(9600, SERIAL_8N1, 4, 5);
  begin(R"HTML(<h1 id=level></h1><script>window.render=s=>{let v=s.last.co2_ppm,e=$('level');
 e.textContent=s.state=="measuring"?v+" ppm":"No fresh reading";
 e.style.color=s.state!="measuring"?"gray":v<800?"green":v<1200?"#ae6400":"#bc2020"}</script>)HTML");
}
void loop() {
  poll();
  if (due(requestAt)) {
    const uint8_t query[] = {0xfe, 4, 0, 0, 0, 4, 0xe5, 0xc6};
    Serial1.write(query, sizeof query);
    requestAt = millis() + 5000;
  }
  while (Serial1.available()) {
    if (!frame.push(Serial1.read()))
      continue;
    auto p = frame.bytes;
    if (p[0] != 254 || p[1] != 4 || p[2] != 8 || modbusCrc(p, 11) != le(p + 11))
      continue;
    report(R"({"co2_ppm":%u,"sensor_status":%u})", be(p + 9), be(p + 3));
    state = be(p + 3) ? "sensor warning" : "measuring";
    frame.used = 0;
  }
  if (sequence && millis() - updated > 15000)
    state = "no response";
}
