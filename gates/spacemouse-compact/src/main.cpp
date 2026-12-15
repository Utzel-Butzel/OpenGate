#include <UsbGate.h>
#include <WiFiUdp.h>
using namespace UsbGate;
WiFiUDP udp;
int16_t axes[6];
int buttons;
uint32_t lastMotion;
bool changed;
void input(const uint8_t *p, size_t n) {
  if (n >= 7 && (p[0] == 1 || p[0] == 2)) {
    int first = p[0] == 1 ? 0 : 3;
    int count = p[0] == 1 && n >= 13 ? 6 : 3;
    for (int i = 0; i < count; i++)
      axes[first + i] = int16_t(le(p + 1 + i * 2));
  } else if (n >= 2 && p[0] == 3)
    buttons = p[1] & 3;
  else
    return;
  lastMotion = millis();
  changed = true;
}
void setup() {
  Options::network("<p>Send six raw axes and buttons to the CAD receiver on UDP 4242.</p>", "og-space");
  start(0x256f, 0xc635, Kind::Hid, input, nullptr, [] {
    memset(axes, 0, sizeof axes);
    buttons = 0;
    changed = false;
  });
}
void loop() {
  update();
  if (!online || !changed || !due(next))
    return;
  next = millis() + 16;
  changed = false;
  report(R"({"axes":[%d,%d,%d,%d,%d,%d],"buttons":%d})", axes[0], axes[1], axes[2], axes[3], axes[4], axes[5],
         buttons);
  if (target.length() && WiFi.isConnected() && millis() - lastMotion < 150 &&
      udp.beginPacket(Options::address, 4242)) {
    udp.write((const uint8_t *)values.c_str(), values.length());
    udp.endPacket();
  }
}
