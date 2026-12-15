#include <UsbGate.h>
#include <Trend.h>
using namespace UsbGate;
int baud = 115200;
uint8_t answer[2];
int used;
bool waiting;
void input(const uint8_t *p, size_t n) {
  if (!waiting || n > 2 - used)
    return;
  memcpy(answer + used, p, n);
  used += n;
  if (used != 2)
    return;
  waiting = false;
  unsigned cpm = be(answer);
  state = "receiving";
  report(R"({"cpm":%u,"baud":%d})", cpm, baud);
  Trend::record(cpm, 0);
}
void work() {
  if (!due(next))
    return;
  switch (step) {
  case 0:
    Instrument::control(0x40, 0xa1, 0, 0);
    break;
  case 1:
    Instrument::control(0x40, 0x9a, 0x1312, baud == 115200 ? 0xcc83 : 0x9883);
    break;
  case 2:
    Instrument::control(0x40, 0x9a, 0x2518, 0xc3);
    break;
  case 3:
    Instrument::control(0x40, 0xa4, 0xff9f, 0);
    next = millis() + 300;
    break;
  default:
    if (waiting)
      state = "no reply";
    used = 0;
    waiting = true;
    Instrument::write((const uint8_t *)"<GETCPM>>", 9);
    next = millis() + 5000;
    return;
  }
  ++step;
}
void setup() {
  static String page = String(R"HTML(<p>Counts per minute · hobby logging only</p>
<button onclick="post('/baud',new URLSearchParams({baud:57600}))">57600</button>
<button onclick="post('/baud',new URLSearchParams({baud:115200}))">115200</button>)HTML") +
                       Trend::plot;
  begin(page.c_str());
  Trend::route();
  web.on("/baud", HTTP_POST, [] {
    if (!ready())
      return;
    String b = web.arg("baud");
    if (b != "57600" && b != "115200")
      return reply(400, "Unknown baud rate");
    baud = b.toInt();
    step = 0;
    waiting = false;
    next = millis();
    reply(202, "Switching speed");
  });
  start(0x1a86, 0x7523, Kind::Serial, input, work, [] { waiting = false; });
}
void loop() {
  update();
}
