#include <UsbGate.h>
#include <Scope.h>
#include "Meter.h"
using namespace UsbGate;
void input(const uint8_t *p, size_t n) {
  float v, a;
  if (Fnb::sample(p, n, v, a))
    report(R"({"watts":%.5f,"volts":%.5f,"amps":%.5f})", v * a, v, a);
}
void request() {
  if (!due(next))
    return;
  uint8_t msg[64] = {0xaa, 0x83};
  if (step < 3)
    msg[1] = step++ ? 0x82 : 0x81;
  next = millis() + (msg[1] == 0x83 ? 1000 : 10);
  msg[63] = Fnb::checksum(msg);
  hid(msg, 64);
}
void setup() {
  begin(Scope::page);
  start(0x2e3c, 0x5558, Kind::Hid, input, request);
}
void loop() {
  update();
}
