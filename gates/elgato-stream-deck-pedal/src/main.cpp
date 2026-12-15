#include <UsbGate.h>
#include <LocalHook.h>
using namespace UsbGate;
uint8_t held;
void input(const uint8_t *p, size_t n) {
  if (n < 7 || p[0] != 1 || p[1] || le(p + 2) != 3)
    return;
  for (int i = 0; i < 3; i++) {
    bool down = p[4 + i] != 0;
    if (down == bool(held & (1 << i)))
      continue;
    held ^= 1 << i;
    char data[80];
    snprintf(data, sizeof data, R"({"pedal":%d,"down":%s,"mask":%d})", i + 1, down ? "true" : "false", held);
    int status = LocalHook::deliver(data);
    report(R"({"event":%s,"delivery":%d})", data, status);
  }
}
void setup() {
  begin(LocalHook::form);
  prefs.begin("og-pedal", false);
  LocalHook::configure("url");
  start(0x0fd9, 0x0086, Kind::Hid, input, nullptr, [] { held = 0; });
}
void loop() {
  update();
}
