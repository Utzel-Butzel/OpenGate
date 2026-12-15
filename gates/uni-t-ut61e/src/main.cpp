#include <UsbGate.h>
#include <Scope.h>
#include "Meter.h"
using namespace UsbGate;
Uni::Frame frame;
void input(const uint8_t *p, size_t n) {
  if (n != 8 || (p[0] & 0xf8) != 0xf0)
    return;
  for (int i = 1; i <= (p[0] & 7); i++)
    if (frame.push(p[i])) {
      if (frame.overload)
        report(R"({"value":null,"unit":"%s","overload":true})", frame.unit);
      else
        report(R"({"value":%.10g,"unit":"%s","range":%d,"ac":%s})", frame.value, frame.unit, frame.range,
               (frame.b[10] & 4) ? "true" : "false");
    }
}
void setup() {
  begin(Scope::page);
  start(
      0x1a86, 0xe008, Kind::Hid, input,
      [] {
        if (step)
          return;
        step = 1;
        const uint8_t serial[] = {0, 0x4b, 0, 0, 3};
        Instrument::control(0x21, 9, 0x300, Instrument::activePort().number, serial, 5);
      },
      [] { frame = {}; });
}
void loop() {
  update();
}
