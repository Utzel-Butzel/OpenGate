#include <BLESecurity.h>
#include <Peripheral.h>
using namespace Peripheral;
Characteristic *cmd, *query, *response, *statusReply;
uint32_t nextQuery;
int result = -1;
bool connectHero() {
  const char *svc = "0000fea6-0000-1000-8000-00805f9b34fb";
  cmd = find(svc, "b5f90072-aa8d-11e3-9046-0002a5d5c51b");
  response = find(svc, "b5f90073-aa8d-11e3-9046-0002a5d5c51b");
  query = find(svc, "b5f90076-aa8d-11e3-9046-0002a5d5c51b");
  statusReply = find(svc, "b5f90077-aa8d-11e3-9046-0002a5d5c51b");
  result = -1;
  nextQuery = millis() + 800;
  return cmd && query && subscribe(response) &&
         subscribe(find(svc, "b5f90075-aa8d-11e3-9046-0002a5d5c51b")) && subscribe(statusReply);
}
void answered(Characteristic *c, const uint8_t *p, size_t n) {
  if (n < 3 || p[0] + 1 != n)
    return;
  if (c == response && p[1] == 1) {
    result = p[2];
    nextQuery = millis() + 300;
    return;
  }
  if (c == statusReply && p[1] == 0x13 && !p[2] && n == 6 && p[3] == 10 && p[4] == 1)
    report(R"({"recording":%s,"command_result":%d})", p[5] ? "true" : "false", result);
}
void setup() {
  start(R"HTML(<h2 id=video>Waiting for camera</h2>
 <script>window.render=s=>{$('video').textContent=s.state!='connected'||s.age_s>6||!s.sequence?'Waiting for camera':s.last.recording?'● Recording':'Idle'}</script>
 <button onclick="post('/record',new URLSearchParams({on:1}))">Record</button>
 <button onclick="post('/record',new URLSearchParams({on:0}))">Stop</button>)HTML");
  static BLESecurity security;
  security.setAuthenticationMode(ESP_LE_AUTH_BOND);
  security.setCapability(ESP_IO_CAP_NONE);
  BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT);
  web.on("/record", HTTP_POST, [] {
    if (!allowed())
      return;
    String on = web.arg("on");
    if (on != "1" && on != "0")
      return reply(400, "Expected 0 or 1");
    if (!online() || !send(cmd, {3, 1, 1, uint8_t(on == "1")}))
      return reply(503, "Camera offline");
    result = -1;
    reply(202, "Shutter requested");
  });
}
void loop() {
  if (service(connectHero, answered) && due(nextQuery)) {
    send(query, {2, 0x13, 10});
    nextQuery = millis() + 2000;
  }
}
