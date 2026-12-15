#include <Bridge.h>
#include <Frames.h>
using namespace Bridge;
Window<23> packet;
void setup() {
  Serial1.begin(256000, SERIAL_8N1, 4, -1);
  begin();
}
void loop() {
  poll();
  while (Serial1.available()) {
    if (!packet.push(Serial1.read()) || !radarFrame(packet.bytes))
      continue;
    auto p = packet.bytes;
    report(R"({"presence":%d,"moving_cm":%u,"stationary_cm":%u,"distance_cm":%u})", p[8], le(p + 9),
           le(p + 12), le(p + 15));
  }
  state = sequence && millis() - updated < 3000 ? "receiving" : "waiting";
}
