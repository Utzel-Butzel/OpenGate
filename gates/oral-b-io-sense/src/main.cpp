#include <Peripheral.h>
using namespace Peripheral;
Characteristic *command, *result;
uint32_t queryAt, lastSeen, activeMs;
bool running;
bool openCharger() {
  const char *uuid = "a0f03e00-5047-4d53-8208-4f72616c2d42";
  command = find(uuid, "a0f03c00-5047-4d53-8208-4f72616c2d42");
  result = find(uuid, "a0f03c01-5047-4d53-8208-4f72616c2d42");
  running = false;
  activeMs = 0;
  queryAt = millis();
  return command && subscribe(result) && subscribe(find(uuid, "a0f03c03-5047-4d53-8208-4f72616c2d42"));
}
void session(Characteristic *source, const uint8_t *p, size_t n) {
  if (source != result || n < 3 || p[0] != 0x3a || p[1] != 0xc0 || p[2] > 2)
    return;
  uint32_t now = millis();
  if (running && now - lastSeen < 4000)
    activeMs += now - lastSeen;
  running = p[2] == 1;
  lastSeen = now;
  report(R"({"session":%u,"observed_brushing_s":%lu})", p[2], activeMs / 1000);
  if (!p[2])
    activeMs = 0;
}
void setup() { start(); }
void loop() {
  if (!service(openCharger, session) || !due(queryAt))
    return;
  if (send(command, {0xc0, 0x3a}))
    send(command, {0xe0});
  queryAt = millis() + 1000;
}
