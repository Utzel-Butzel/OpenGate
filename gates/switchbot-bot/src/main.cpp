#include <Peripheral.h>
using namespace Peripheral;
Characteristic *command;
uint32_t nextPress;
bool openBot() {
  const char *uuid = "cba20d00-224d-11e6-9fb8-0002a5d5c51b";
  command = find(uuid, "cba20002-224d-11e6-9fb8-0002a5d5c51b");
  return command && subscribe(find(uuid, "cba20003-224d-11e6-9fb8-0002a5d5c51b"));
}
void response(Characteristic *, const uint8_t *p, size_t n) {
  if (n)
    report(R"({"response":%u})", p[0]);
}
void setup() {
  start(R"HTML(<button onclick="post('/press')">Press once</button>)HTML");
  web.on("/press", HTTP_POST, [] {
    if (!allowed())
      return;
    if (!due(nextPress))
      return reply(429, "Wait for the previous press");
    nextPress = millis() + 3000;
    if (!online() || !send(command, {0x57, 0x01, 0x00}))
      return reply(503, "Unavailable");
    reply(202, "Press sent");
  });
}
void loop() { service(openBot, response); }
