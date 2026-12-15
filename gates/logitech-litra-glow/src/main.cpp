#include <UsbGate.h>
using namespace UsbGate;
int power, lumens, kelvin;
void sendScene() {
  if (!step || !due(next))
    return;
  if (step == 4) {
    state = "sent";
    report(R"({"on":%d,"lumens":%d,"kelvin":%d})", power, lumens, kelvin);
    step = 0;
    return;
  }
  uint8_t message[20] = {0x11, 0xff, 4};
  int v = step == 1 ? lumens : step == 2 ? kelvin : power << 8;
  message[3] = step == 1 ? 0x4c : step == 2 ? 0x9c : 0x1c;
  message[4] = v >> 8;
  message[5] = v;
  ++step;
  next = millis() + 50;
  hid(message, sizeof message, 0x11);
}
void setup() {
  begin(R"HTML(<form onsubmit="event.preventDefault();post('/scene',new URLSearchParams(new FormData(this)))">
<label>Power <select name=on><option value=1>On</option><option value=0>Off</option></select></label>
<p>Lumens <input type=number name=lumens min=20 max=250 value=100 required></p>
<p>Kelvin <input type=number name=kelvin min=2700 max=6500 step=100 value=4500 required></p>
<button>Apply scene</button></form>)HTML");
  web.on("/scene", HTTP_POST, [] {
    if (!ready())
      return;
    if (step)
      return reply(409, "Busy");
    if (!Options::number("on", 0, 1, power) || !Options::number("lumens", 20, 250, lumens) ||
        !Options::number("kelvin", 2700, 6500, kelvin) || kelvin % 100)
      return reply(400, "Invalid scene");
    step = 1;
    state = "sending";
    reply(202, "Queued");
  });
  start(0x046d, 0xc900, Kind::Hid, [](const uint8_t *, size_t) {}, sendScene);
}
void loop() {
  update();
}
