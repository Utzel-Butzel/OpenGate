#include <Bridge.h>
#include <Frames.h>
using namespace Bridge;
uint8_t frame[32], used, mode, power, err, sub;
float room, setpoint;
bool linked, halfSteps, settings;
uint32_t nextRequest, lastReply;
void request(uint8_t kind, int temp = 0) {
  uint8_t out[22] = {0xfc, 0x42, 1, 0x30, 16, kind};
  if (temp) {
    out[1] = 0x41;
    out[6] = 4;
    if (halfSteps)
      out[19] = 128 + 2 * temp;
    else
      out[10] = 31 - temp;
  }
  out[21] = cnSum(out, 21);
  Serial1.write(out, 22);
  nextRequest = millis() + 1500;
}
void receive(uint8_t b) {
  if (!used && b != 0xfc)
    return;
  frame[used++] = b;
  if (used < 5)
    return;
  if (frame[4] > 26) {
    used = 0;
    return;
  }
  if (used < frame[4] + 6)
    return;
  used = 0;
  if (frame[2] != 1 || frame[3] != 0x30 || cnSum(frame, 6 + frame[4]))
    return;
  if (frame[1] == 0x7a) {
    linked = true;
    lastReply = millis();
    return;
  }
  if (!linked || frame[1] != 0x62 || frame[4] != 16)
    return;
  lastReply = millis();
  auto d = frame + 5;
  if (d[0] == 2) {
    power = d[3];
    mode = d[4] > 8 ? d[4] - 8 : d[4];
    halfSteps = d[11] > 128;
    if (!halfSteps && d[5] > 15)
      return;
    setpoint = halfSteps ? (d[11] - 128) * .5 : 31 - d[5];
    settings = true;
  } else if (d[0] == 3) {
    room = d[6] ? (d[6] - 128) * .5 : 10 + d[3];
    if (settings)
      report(R"({"power":%u,"mode":%u,"room_C":%.1f,"target_C":%.1f,"error":%u,"subcode":%u})", power, mode,
             room, setpoint, err, sub);
  } else if (d[0] == 4) {
    err = d[4] & 127;
    sub = d[5];
  }
}
void setup() {
  Serial1.begin(2400, SERIAL_8E1, 4, 5);
  begin(
      R"HTML(<input id=t type=number min=16 max=30 value=21><button onclick="post('/target-temperature',new URLSearchParams({c:$('t').value}))">Set °C</button>)HTML");
  web.on("/target-temperature", HTTP_POST, [] {
    if (!allowed())
      return;
    int c = web.arg("c").toInt();
    if (c < 16 || c > 30 || String(c) != web.arg("c"))
      return reply(400, "Use whole degrees from 16 to 30");
    if (!settings || !linked || millis() - lastReply > 5000)
      return reply(503, "Waiting for unit");
    request(1, c);
    reply(202, "Requested");
  });
}
void loop() {
  static uint8_t kind = 2;
  poll();
  while (Serial1.available())
    receive(Serial1.read());
  if (millis() - lastReply > 10000)
    linked = settings = false;
  state = linked ? "connected" : "waiting";
  if (!due(nextRequest))
    return;
  if (!linked) {
    const uint8_t hello[] = {0xfc, 0x5a, 1, 0x30, 2, 0xca, 1, 0xa8};
    Serial1.write(hello, 8);
    nextRequest = millis() + 2500;
  } else {
    request(kind);
    kind = kind == 4 ? 2 : kind + 1;
  }
}
