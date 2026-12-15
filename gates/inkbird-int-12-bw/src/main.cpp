#include <Peripheral.h>
#include "inkbird_auth.h"
using namespace Peripheral;
Characteristic *control, *temperature;
uint32_t nextRead;
bool authenticated;
bool openInkbird() {
  authenticated = false;
  control = find("ff00", "ff02");
  temperature = find("ff00", "ff01");
  nextRead = millis() + 8000;
  return subscribe(temperature) && subscribe(control) && send(control, {1, 0xfb});
}
String probe(const uint8_t *p) {
  int16_t raw = le(p);
  return (raw >= 32766 || raw == -32768) ? String("null") : String(raw * .1, 1);
}
void process(Characteristic *source, const uint8_t *p, size_t n) {
  if (source == temperature) {
    if (authenticated && n >= 7)
      report(R"({"black_C":%s,"white_C":%s})", probe(p).c_str(), probe(p + 5).c_str());
    return;
  }
  while (n >= 2 && p[0] && p[0] < n) {
    if (p[1] == 0xfb && p[0] == 7) {
      auto frame = inkbird_proto::build_fc_frame(p + 2);
      send(control, frame.data(), frame.size());
    }
    if (p[1] == 0xfc && p[0] == 2 && !p[2]) {
      authenticated = true;
      auto clock = inkbird_proto::build_clock_sync();
      send(control, clock.data(), clock.size());
      nextRead = millis() + 250;
    }
    size_t used = p[0] + 1;
    p += used;
    n -= used;
  }
}
void setup() {
  start();
  configTime(0, 0, "pool.ntp.org");
}
void loop() {
  if (time(nullptr) < 1700000000) {
    poll();
    if (target.length())
      state = "waiting for NTP";
    return;
  }
  if (!service(openInkbird, process) || !due(nextRead))
    return;
  if (!authenticated) {
    client->disconnect();
    return;
  }
  send(control, {2, 0xf1, 1, 2, 0xf1, 3, 2, 0xf1, 0x19});
  if (temperature->canRead()) {
    auto bytes = temperature->readValue();
    process(temperature, (const uint8_t *)bytes.data(), bytes.size());
  }
  nextRead = millis() + 5000;
}
