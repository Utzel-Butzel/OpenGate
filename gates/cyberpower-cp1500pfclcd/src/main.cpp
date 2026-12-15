#include <Telemetry.h>
#include "Monitor.h"
using namespace UsbGate;
Power::Layout layout;
unsigned cursor, kind;
void sample(const uint8_t *p, size_t n, unsigned source) {
  if (!layout.decode(p, n, source))
    return;
  auto d = layout.data;
  int ac = d[Power::AC];
  if (ac < 0 && d[Power::Discharging] == 1)
    ac = 0;
  report(R"({"battery_pct":%d,"load_pct":%d,"ac":%d,"discharging":%d,"runtime_s":%d})", d[Power::Charge],
         d[Power::Load], ac, d[Power::Discharging], d[Power::Runtime]);
}
void controlData(const uint8_t *p, size_t n) {
  if (step == 1) {
    step = layout.parse(p, n) ? 2 : 3;
    state = step == 2 ? "monitoring" : "unsupported power descriptor";
  } else if (step == 2)
    sample(p, n, kind);
}
void work() {
  const auto &port = Instrument::activePort();
  if (!step) {
    if (!port.reportBytes || port.reportBytes > 2048) {
      state = "invalid HID descriptor size";
      step = 3;
      return;
    }
    step = 1;
    Instrument::control(0x81, 6, 0x2200, port.number, nullptr, port.reportBytes);
    return;
  }
  if (step != 2 || !due(next))
    return;
  next = millis() + 1000;
  for (int i = 0; i < Power::Total; i++) {
    auto field = layout.fields[cursor++ % Power::Total];
    if (!field.width)
      continue;
    kind = field.kind;
    unsigned bytes = (layout.bits[kind][field.id] + 7) / 8 + !!field.id;
    Instrument::control(0xa1, 1, (kind ? 0x300 : 0x100) | field.id, port.number, nullptr, bytes);
    break;
  }
}
void setup() {
  Telemetry::begin("cyberpower", "<p>AC 1 = utility, 0 = battery. A value of −1 means unknown.</p>",
                   "og-ups");
  start(
      0x0764, 0x0501, Kind::Hid, [](const uint8_t *p, size_t n) { sample(p, n, 0); }, work,
      [] {
        layout = {};
        cursor = 0;
      },
      nullptr, controlData);
}
void loop() {
  Telemetry::update();
  Monitor::poll(layout);
}
