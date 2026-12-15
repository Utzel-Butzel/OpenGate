#include <UsbGate.h>
#include <WiFiUdp.h>
#include "Dmx.h"
using namespace UsbGate;
Lighting::Frame frame;
WiFiUDP udp;
bool active, dirty, armed;
unsigned frames;
uint8_t packet[530];
void work() {
  if (!armed)
    return;
  switch (step) {
  case 0:
    Instrument::control(0x40, 0, 0, 0);
    break;
  case 1:
    Instrument::control(0x40, 2, 0, 0);
    break;
  case 2:
    Instrument::control(0x40, 4, 8, 0);
    break;
  case 3:
    Instrument::control(0x40, 3, 0xc034, 0);
    break;
  default:
    if (dirty && due(next)) {
      dirty = false;
      next = millis() + 25;
      Instrument::write(frame.out, sizeof frame.out);
      report(R"({"frames":%u,"firstChannel":%u})", ++frames, frame.out[5]);
    }
    return;
  }
  ++step;
}
void setup() {
  begin(R"HTML(<p>Art-Net universe 0 · UDP 6454. Use only with the DMX USB Pro.</p>
<button onclick="post('/arm')">Hold BOOT and enable output</button>
<button onclick="post('/blackout')">Blackout</button>)HTML");
  web.on("/arm", HTTP_POST, [] {
    if (!ready())
      return;
    if (digitalRead(0))
      return reply(403, "Hold BOOT");
    armed = true;
    state = "armed";
    reply(200, "Output enabled");
  });
  web.on("/blackout", HTTP_POST, [] {
    if (!ready())
      return;
    if (!armed)
      return reply(409, "Enable first");
    memset(frame.out + 5, 0, 512);
    frame.out[517] = 0xe7;
    dirty = true;
    state = "blackout";
    reply(202, "Ignoring Art-Net until rearmed");
  });
  start(
      0x0403, 0x6001, Kind::Serial, [](const uint8_t *, size_t) {}, work,
      [] {
        armed = dirty = false;
        frames = 0;
        state = "disabled";
      },
      nullptr, nullptr, 255, sizeof frame.out);
}
void loop() {
  update();
  if (!WiFi.isConnected()) {
    if (active)
      udp.stop();
    active = false;
    return;
  }
  if (!active)
    active = udp.begin(6454);
  if (!active)
    return;
  int n = udp.parsePacket();
  if (n <= 0)
    return;
  if (online && armed && !strcmp(state, "armed") && n <= sizeof packet && udp.read(packet, n) == n &&
      frame.load(packet, n))
    dirty = true;
  else
    udp.flush();
}
