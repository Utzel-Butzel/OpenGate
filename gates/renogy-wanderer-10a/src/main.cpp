#include <Bridge.h>
#include <Frames.h>
using namespace Bridge;
Window<25> packet;
uint32_t nextRead;
void setup() {
  Serial1.begin(9600, SERIAL_8N1, 4, 5);
  begin();
}
void loop() {
  poll();
  if (due(nextRead)) {
    uint8_t request[] = {255, 3, 1, 0, 0, 10, 0, 0};
    uint16_t crc = modbusCrc(request, 6);
    request[6] = crc;
    request[7] = crc >> 8;
    Serial1.write(request, sizeof request);
    nextRead = millis() + 5000;
  }
  while (Serial1.available()) {
    auto p = packet.bytes;
    if (!packet.push(Serial1.read()) || p[0] != 255 || p[1] != 3 || p[2] != 20 || modbusCrc(p, 25))
      continue;
    report(R"({"battery_percent":%u,"battery_V":%.1f,"charge_A":%.2f,"panel_V":%.1f,"panel_W":%u})",
           be(p + 3), be(p + 5) * .1, be(p + 7) * .01, be(p + 17) * .1, be(p + 21));
  }
  state = sequence && millis() - updated < 15000 ? "receiving" : "waiting";
}
