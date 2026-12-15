#include <Peripheral.h>
using namespace Peripheral;
Characteristic *command;
bool openBed() {
  const char *uuid = "00001000-bed0-0080-aa55-4265644a6574";
  command = find(uuid, "00002004-bed0-0080-aa55-4265644a6574");
  return command && subscribe(find(uuid, "00002000-bed0-0080-aa55-4265644a6574"));
}
void sample(Characteristic *, const uint8_t *p, size_t n) {
  if (n >= 11 && p[1] == 0x56 && p[3] == 1 && p[10] < 20)
    report(R"({"mode":%u,"air_C":%.1f,"fan_percent":%u})", p[9], p[7] * .5, 5 + 5 * p[10]);
}
void setup() {
  start(
      R"HTML(<input type=number min=5 max=100 step=5 id=fan value=50><button onclick="post('/fan',new URLSearchParams({percent:$('fan').value}))">Set fan %</button>)HTML");
  web.on("/fan", HTTP_POST, [] {
    if (!allowed())
      return;
    int speed = web.arg("percent").toInt();
    if (speed < 5 || speed > 100 || speed % 5 || String(speed) != web.arg("percent"))
      return reply(400, "Use 5 to 100 in steps of five");
    if (!online() || !send(command, {7, uint8_t(speed / 5 - 1)}))
      return reply(503, "Unavailable");
    reply(202, "Fan command sent");
  });
}
void loop() { service(openBed, sample); }
