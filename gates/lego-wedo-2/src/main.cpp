#include <Peripheral.h>
using namespace Peripheral;
Characteristic *out;
uint8_t running;
uint32_t stopAt;
bool connectHub() {
  const char *c = "00001565-1212-efde-1523-785feabcd123";
  out = find("00004f0e-1212-efde-1523-785feabcd123", c);
  if (!out)
    out = find("23d1bcea-5f78-2315-deef-1212000e4f00", c);
  return out;
}
bool motor(uint8_t port, int speed) {
  if (!online() || !send(out, {port, 1, 1, uint8_t(speed)}))
    return false;
  running = speed ? port : 0;
  stopAt = millis() + 500;
  report(R"({"port":%u,"speed":%d})", port, speed);
  return true;
}
void setup() {
  start(R"HTML(<p>Hub color <input id=color type=number min=0 max=10 value=3>
 <button onclick="post('/led',new URLSearchParams({color:$('color').value}))">Set</button></p>
 <select id=port><option value=1>Port 1</option><option value=2>Port 2</option></select>
 <button onclick="run(-35)">Reverse ½ s</button><button onclick="run(35)">Forward ½ s</button>
 <button onclick="run(0)">Stop</button>
 <script>function run(speed){post('/motor',new URLSearchParams({port:$('port').value,speed}))}</script>)HTML");
  web.on("/led", HTTP_POST, [] {
    if (!allowed())
      return;
    long color = web.arg("color").toInt();
    if (color < 0 || color > 10 || String(color) != web.arg("color"))
      return reply(400, "Invalid color");
    if (!online() || !send(out, {6, 4, 1, uint8_t(color)}))
      return reply(503, "Offline");
    report(R"({"color":%ld})", color);
    reply(202, "Color sent");
  });
  web.on("/motor", HTTP_POST, [] {
    if (!allowed())
      return;
    long port = web.arg("port").toInt(), speed = web.arg("speed").toInt();
    if (port < 1 || port > 2 || speed < -60 || speed > 60 || String(port) != web.arg("port") ||
        String(speed) != web.arg("speed"))
      return reply(400, "Invalid motor setting");
    if (running && (speed || port != running))
      return reply(409, "Wait for pulse to finish");
    if (!motor(port, speed))
      return reply(503, "Unavailable");
    reply(202, "Motor command sent");
  });
}
void loop() {
  if (running && online()) {
    if (due(stopAt))
      motor(running, 0);
    else
      delay(1);
    return;
  }
  if (service(connectHub) && running)
    motor(running, 0);
}
