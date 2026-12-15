#include <Peripheral.h>
using namespace Peripheral;
Characteristic *motor;
uint32_t readAt;
bool openCurtain() {
  const char *svc = "cba20d00-224d-11e6-9fb8-0002a5d5c51b";
  motor = find(svc, "cba20002-224d-11e6-9fb8-0002a5d5c51b");
  readAt = millis();
  return motor && subscribe(find(svc, "cba20003-224d-11e6-9fb8-0002a5d5c51b"));
}
void feedback(Characteristic *, const uint8_t *p, size_t n) {
  if (p[0] == 1 && n >= 7 && p[6] <= 100)
    report(R"({"position":%u,"response":1,"motion":%u,"calibrated":%s})", p[6], p[5] & 3,
           (p[5] & 4) ? "true" : "false");
  else
    report(R"({"response":%u})", p[0]);
}
void setup() {
  start(
      R"HTML(<p id=motion>Waiting for curtain</p>
 <script>window.render=s=>{const v=s.last;$('motion').textContent=s.state=='connected'&&s.age_s<8&&v.position!=null?v.position+'% closed · '+(['Stopped','Opening','Closing','Unknown'][v.motion]):'Waiting for position'}</script>
 <p>Open <input type=range id=slider min=0 max=100 value=50 oninput="$('percent').textContent=this.value"> Closed</p>
 <button onclick="post('/position',new URLSearchParams({closed:$('slider').value}))">Move to <span id=percent>50</span>% closed</button>
 <button onclick="post('/stop')">Stop</button>)HTML");
  web.on("/position", HTTP_POST, [] {
    if (!allowed())
      return;
    long v = web.arg("closed").toInt();
    if (String(v) != web.arg("closed") || v < 0 || v > 100)
      return reply(400, "Expected 0 to 100");
    if (!online() || !send(motor, {0x57, 0x0f, 0x45, 1, 5, 0, uint8_t(v)}))
      return reply(503, "Unavailable");
    readAt = millis() + 500;
    reply(202, "Move requested");
  });
  web.on("/stop", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!online() || !send(motor, {0x57, 0x0f, 0x45, 1, 0, 0xff}))
      return reply(503, "Unavailable");
    readAt = millis() + 300;
    reply(202, "Stop requested");
  });
}
void loop() {
  if (service(openCurtain, feedback) && due(readAt)) {
    send(motor, {0x57, 2});
    readAt = millis() + 2500;
  }
}
