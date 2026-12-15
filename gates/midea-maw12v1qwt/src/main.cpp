#include "Midea.h"
#include <DeviceOptions.h>
using namespace Bridge;
uint8_t protocol, requestId;
uint32_t queryAt, lastByte;
void transmit(int mode = -1, int temp = 24) {
  uint8_t frame[36];
  size_t n = encodeAC(frame, protocol, ++requestId, mode, temp);
  Serial1.write(frame, n);
  queryAt = millis() + (mode < 0 ? 5000 : 1200);
}
void setup() {
  Serial1.begin(9600, SERIAL_8N1, 4, 5);
  begin(
      R"HTML(<form onsubmit="event.preventDefault();post('/climate',new URLSearchParams(new FormData(this)))">
 <select name=mode><option value=0>Off</option><option value=1>Auto</option><option value=2>Cool</option><option value=3>Dry</option><option value=5>Fan</option></select>
 <input name=temp type=number min=17 max=30 value=24> °C <button>Apply</button></form>)HTML");
  web.on("/climate", HTTP_POST, [] {
    if (!allowed())
      return;
    int mode, t;
    if (!Options::number("mode", 0, 5, mode) || mode == 4 || !Options::number("temp", 17, 30, t))
      return reply(400, "Check mode and temperature");
    if (!sequence || millis() - updated > 15000)
      return reply(503, "Waiting for a valid AC report");
    transmit(mode, t);
    reply(202, "Command sent. Check next report");
  });
}
void loop() {
  poll();
  static uint8_t buf[128];
  static size_t used;
  if (due(queryAt))
    transmit();
  if (sequence && millis() - updated > 15000)
    state = "offline";
  while (Serial1.available()) {
    uint8_t b = Serial1.read();
    if (millis() - lastByte > 150)
      used = 0;
    lastByte = millis();
    if (!used && b != 0xaa)
      continue;
    buf[used++] = b;
    if (used < 2)
      continue;
    size_t size = buf[1] + 1;
    if (size < 12 || size > sizeof buf) {
      used = 0;
      continue;
    }
    if (used < size)
      continue;
    used = 0;
    if (!validAC(buf, size))
      continue;
    protocol = buf[8];
    state = "connected";
    auto d = buf + 10;
    int t = d[13] & 31;
    float targetTemp = (t ? t + 12 : 16 + (d[2] & 15)) + (d[2] & 16 ? 0.5 : 0.);
    String room = d[11] == 255 ? String("null") : String((int(d[11]) - 50) * 0.5, 1);
    report(R"({"mode":%d,"target_C":%.1f,"room_C":%s})", d[1] & 1 ? d[2] >> 5 : 0, targetTemp, room.c_str());
  }
}
