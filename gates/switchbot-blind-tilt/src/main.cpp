#include <Peripheral.h>
using namespace Peripheral;
Characteristic *motor;
uint32_t readAt;
bool joinTilt() {
  const char *svc = "cba20d00-224d-11e6-9fb8-0002a5d5c51b";
  motor = find(svc, "cba20002-224d-11e6-9fb8-0002a5d5c51b");
  readAt = millis();
  return motor && subscribe(find(svc, "cba20003-224d-11e6-9fb8-0002a5d5c51b"));
}
void feedback(Characteristic *, const uint8_t *p, size_t n) {
  if (p[0] == 1 && n >= 7 && p[6] <= 100)
    report(R"({"tilt":%u,"battery":%u,"moving":%s,"calibrated":%s})", p[6], p[1] & 127,
           p[5] & 3 ? "true" : "false", p[5] & 4 ? "true" : "false");
}
void setup() {
  start(
      R"HTML(<p>Down 0 · Open 50 · Up 100</p><input type=range id=angle min=0 max=100 value=50 oninput="$('v').textContent=this.value">
 <button onclick="post('/tilt',new URLSearchParams({value:$('angle').value}))">Set <span id=v>50</span></button>
 <button onclick="post('/stop')">Stop</button>
 <button onclick="localStorage.tilt=$('angle').value">Remember</button>
 <button onclick="$('angle').value=localStorage.tilt||50;$('angle').oninput()">Recall</button>)HTML");
  web.on("/tilt", HTTP_POST, [] {
    if (!allowed())
      return;
    String a = web.arg("value");
    long v = a.toInt();
    if (String(v) != a || v < 0 || v > 100)
      return reply(400, "Expected 0 to 100");
    if (!online() || !send(motor, {0x57, 15, 0x45, 1, 5, 0xff, uint8_t(v)}))
      return reply(503, "Unavailable");
    readAt = millis() + 700;
    reply(202, "Tilt requested");
  });
  web.on("/stop", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!online() || !send(motor, {0x57, 15, 0x45, 1, 0, 0xff}))
      return reply(503, "Unavailable");
    reply(202, "Stop requested");
  });
}
void loop() {
  if (service(joinTilt, feedback) && due(readAt)) {
    send(motor, {0x57, 2});
    readAt = millis() + 2500;
  }
}
