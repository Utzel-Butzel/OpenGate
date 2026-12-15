#include <Bridge.h>
using namespace Bridge;
uint8_t answer[5];
unsigned received;
bool pending, passive;
uint32_t queryAt, timeoutAt;
void setup() {
  Serial1.begin(115200, SERIAL_8N1, 4, 5);
  begin(R"HTML(<p id=battery></p>
 <script>window.render=s=>{$('battery').textContent=s.sequence&&s.age_s<12?'Battery '+s.last.battery_percent+'% · '+s.last.charge_mAh+' mAh':'Waiting for robot'}</script>
 <button onclick="post('/dock')">Return to dock</button>)HTML");
  web.on("/dock", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!sequence || millis() - updated > 12000)
      return reply(503, "Wake the robot and wait for a reading");
    if (!passive || pending)
      return reply(409, "Wait for next reading");
    Serial1.write(143);
    state = "dock requested";
    queryAt = millis() + 5000;
    reply(202, "Dock requested");
  });
}
void loop() {
  poll();
  if (!pending && due(queryAt)) {
    while (Serial1.available())
      Serial1.read();
    if (!passive) {
      Serial1.write(128);
      passive = true;
      queryAt = millis() + 100;
      return;
    }
    const uint8_t q[] = {149, 3, 21, 25, 26};
    Serial1.write(q, sizeof q);
    received = 0;
    pending = true;
    timeoutAt = millis() + 500;
    queryAt = millis() + 4000;
  }
  if (!pending)
    return;
  while (Serial1.available() && received < 5)
    answer[received++] = Serial1.read();
  if (received == 5) {
    pending = false;
    unsigned charge = be(answer + 1), capacity = be(answer + 3);
    if (answer[0] > 5 || !capacity || charge > capacity) {
      state = "invalid response";
      return;
    }
    report(R"({"charging_state":%u,"charge_mAh":%u,"capacity_mAh":%u,"battery_percent":%u})", answer[0],
           charge, capacity, charge * 100 / capacity);
    state = "connected";
  } else if (due(timeoutAt)) {
    pending = false;
    passive = false;
    state = "wake robot";
  }
}
