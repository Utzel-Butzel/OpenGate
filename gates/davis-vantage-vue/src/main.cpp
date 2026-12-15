#include <Telemetry.h>
#include "LoopPacket.h"
using namespace UsbGate;
Davis::Packet packet;
void input(const uint8_t *p, size_t n) {
  for (size_t i = 0; i < n; i++)
    if (packet.push(p[i])) {
      auto b = packet.bytes;
      int16_t temp = le(b + 12);
      String t = temp == 32767 ? "null" : String((temp - 320) / 18.f, 2);
      String wind = b[14] == 255 ? "null" : String(b[14] * 0.44704f, 2);
      String humidity = b[33] > 100 ? "null" : String(b[33]);
      report(R"({"outside_C":%s,"wind_mps":%s,"humidity":%s,"rain_clicks_today":%u})", t.c_str(),
             wind.c_str(), humidity.c_str(), le(b + 50));
    }
}
void work() {
  if (!due(next))
    return;
  const uint8_t baud[] = {0, 75, 0, 0};
  switch (step) {
  case 0:
    Instrument::control(0x41, 0, 1, 0);
    break;
  case 1:
    Instrument::control(0x41, 0x1e, 0, 0, baud, 4);
    break;
  case 2:
    Instrument::control(0x41, 3, 0x0800, 0);
    break;
  case 3:
    packet.used = 0;
    Instrument::write((const uint8_t *)"\n", 1);
    next = millis() + 500;
    break;
  default:
    Instrument::write((const uint8_t *)"LOOP 1\n", 7);
    next = millis() + 5000;
    step = 3;
    return;
  }
  ++step;
}
void setup() {
  Telemetry::begin("vantage", "<p>Daily rain is in bucket clicks. Apply your collector calibration.</p>",
                   "og-vue");
  start(0x10c4, 0xea60, Kind::Serial, input, work, [] { packet.used = 0; });
}
void loop() {
  Telemetry::update();
}
