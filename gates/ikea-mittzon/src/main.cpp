#include <Bridge.h>
#include <Frames.h>
using namespace Bridge;
Window<6> packet;
void setup() {
  Serial1.begin(19200, SERIAL_8N1, 4, -1);
  begin();
}
void loop() {
  poll();
  while (Serial1.available()) {
    uint16_t ticks;
    if (packet.push(Serial1.read()) && deskPosition(packet.bytes, ticks))
      report(R"({"ticks":%u,"estimated_cm":%.1f,"status":%u})", ticks, ticks / 102.93 + 60.29,
             packet.bytes[4]);
  }
  state = sequence && millis() - updated < 3000 ? "receiving" : "waiting";
}
