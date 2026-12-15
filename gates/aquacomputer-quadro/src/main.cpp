#include <Telemetry.h>
using namespace UsbGate;
uint8_t statusFrame[220];
size_t used;
void input(const uint8_t *p, size_t n) {
  if (!n || (!used && p[0] != 1) || used + n > sizeof statusFrame) {
    used = 0;
    return;
  }
  memcpy(statusFrame + used, p, n);
  used += n;
  if (n == Instrument::activePort().size && used < sizeof statusFrame)
    return;
  if (used >= 0xa1) {
    String t;
    for (int i = 0; i < 4; i++) {
      int16_t raw = be(statusFrame + 0x34 + 2 * i);
      if (i)
        t += ",";
      t += raw == 0x7fff ? String("null") : String(raw / 100.f, 2);
    }
    report(R"({"temperature_C":[%s],"rpm":[%u,%u,%u,%u]})", t.c_str(), be(statusFrame + 0x78),
           be(statusFrame + 0x85), be(statusFrame + 0x92), be(statusFrame + 0x9f));
  }
  used = 0;
}
void setup() {
  Telemetry::begin("quadro", "<p>Temperature probes and fans 1–4 · missing probes show null.</p>",
                   "og-quadro");
  start(0x0c70, 0xf00d, Kind::Hid, input, nullptr, [] { used = 0; });
}
void loop() {
  Telemetry::update();
}
