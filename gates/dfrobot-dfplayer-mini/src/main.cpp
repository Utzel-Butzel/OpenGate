#include <Bridge.h>
using namespace Bridge;
unsigned track;
uint32_t untilReady;
void command(uint8_t cmd, uint16_t value) {
  uint8_t p[] = {0x7e, 0xff, 6, cmd, 0, uint8_t(value >> 8), uint8_t(value), 0, 0, 0xef};
  uint16_t checksum = 0;
  for (int i = 1; i <= 6; i++)
    checksum -= p[i];
  p[7] = checksum >> 8;
  p[8] = checksum;
  Serial1.write(p, sizeof p);
}
bool playing() { return track && (!due(untilReady) || !digitalRead(6)); }
void setup() {
  begin(
      R"HTML(<form onsubmit="event.preventDefault();post('/play',new URLSearchParams(new FormData(this)))"><input name=track type=number min=1 max=2999 value=1><button>Play MP3</button></form>
 <button onclick="post('/stop')">Stop</button>)HTML");
  Serial1.begin(9600, SERIAL_8N1, 4, 5);
  pinMode(6, INPUT_PULLUP);
  untilReady = millis() + 2500;
  web.on("/play", HTTP_POST, [] {
    if (!allowed())
      return;
    String s = web.arg("track");
    long t = s.toInt();
    if (String(t) != s || t < 1 || t > 2999)
      return reply(400, "Track must be 1 to 2999");
    if (playing() || !due(untilReady))
      return reply(409, "Player busy");
    track = t;
    command(0x12, t);
    untilReady = millis() + 900;
    state = "requested";
    report(R"({"track":%u})", track);
    reply(202, "Playback requested");
  });
  web.on("/stop", HTTP_POST, [] {
    if (!allowed())
      return;
    command(0x16, 0);
    track = 0;
    state = "idle";
    untilReady = millis() + 250;
    report(R"({"track":0})");
    reply(200, "Stop sent");
  });
}
void loop() {
  poll();
  if (due(untilReady))
    state = playing() ? "playing" : "idle";
}
